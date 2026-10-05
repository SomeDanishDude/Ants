#include "app/Director.h"

#include <vector>

#include "sim/Colony.h"
#include "sim/Creatures.h"
#include "sim/Nest.h"
#include "sim/Sim.h"
#include "sim/World.h"

namespace ant {

bool Director::toggle(std::optional<bool> v) {
    on = v ? *v : !on;
    if (!on) target_.reset();
    else until_ = 0;
    return on;
}

void Director::onStory(const ChronicleEntry& e, double now) {
    if (!on || !e.x || !e.y) return;
    if (e.major || e.kind == StoryKind::Bad || now > until_) {
        target_ = FollowRef{FollowRef::Kind::Point, 0, double(*e.x), double(*e.y)};
        reason = e.text;
        until_ = now + (e.major ? 14000 : 8000);
    }
}

bool Director::alive(Sim& sim, const FollowRef& f) const {
    if (f.kind == FollowRef::Kind::Ant) { const Ant* a = sim.colony ? sim.colony->antById(f.id) : nullptr; return a && a->alive; }
    if (f.kind == FollowRef::Kind::Creature) { const Creature* c = sim.creatures ? sim.creatures->byId(f.id) : nullptr; return c && c->alive; }
    return true;
}

std::optional<FollowRef> Director::frame(Sim& sim, double now) {
    if (!on) return std::nullopt;
    // an active fight beats everything
    if (sim.creatures) {
        for (const Creature& c : sim.creatures->list) {
            if (!c.alive || !c.threat || c.type == CreatureType::Bird || c.type == CreatureType::Worm) continue;
            const bool same = target_ && target_->kind == FollowRef::Kind::Creature && target_->id == c.id;
            if (!same && now > until_ - 4000) {
                target_ = FollowRef{FollowRef::Kind::Creature, c.id, 0, 0};
                reason = std::string(creatureDef(c.type).name) + " attack";
                until_ = now + 9000;
            }
            break;
        }
    }
    if (!target_ || now > until_ || !alive(sim, *target_)) pick(sim, now);
    return target_;
}

void Director::pick(Sim& sim, double now) {
    if (!sim.colony) return;
    const Colony& col = *sim.colony;
    const World& w = *sim.world;
    struct Option { FollowRef ref; const char* why; double weight; };
    std::vector<Option> options;
    auto randomOf = [&](const std::vector<const Ant*>& list) { return list[size_t(rng_.next() * list.size())]; };
    auto onSurface = [&](const Ant& a) { return w.bg[a.y * w.W + a.x] == 0; };
    if (col.queen && col.queen->alive) options.push_back({{FollowRef::Kind::Ant, col.queen->id, 0, 0}, "The queen", 2});
    std::vector<const Ant*> carrying, diggers, nurses, scouts;
    for (const auto& ap : col.ants) {
        const Ant& a = *ap;
        if (!a.alive) continue;
        if (a.carry == Carry::FOOD && onSurface(a)) carrying.push_back(&a);
        if (a.task == Task::Dig && a.digT > 0) diggers.push_back(&a);
        if (a.carry == Carry::BROOD) nurses.push_back(&a);
        if (a.task == Task::Scout && onSurface(a)) scouts.push_back(&a);
    }
    if (!carrying.empty()) options.push_back({{FollowRef::Kind::Ant, randomOf(carrying)->id, 0, 0}, "A forager bringing food home", 3});
    if (!diggers.empty()) options.push_back({{FollowRef::Kind::Ant, randomOf(diggers)->id, 0, 0}, "A digger at work", 2});
    if (!nurses.empty()) options.push_back({{FollowRef::Kind::Ant, randomOf(nurses)->id, 0, 0}, "A nurse carrying brood", 3});
    if (!scouts.empty()) options.push_back({{FollowRef::Kind::Ant, randomOf(scouts)->id, 0, 0}, "A scout exploring", 2});
    if (sim.nest && !sim.nest->entrances.empty()) {
        const Entrance& e = sim.nest->entrances[0];
        options.push_back({{FollowRef::Kind::Point, 0, double(e.x), double(w.surf[size_t(e.x)] + 25)}, "The nest", 1});
    }
    if (options.empty()) return;
    double tot = 0;
    for (const Option& o : options) tot += o.weight;
    double r = rng_.next() * tot;
    for (const Option& o : options) {
        r -= o.weight;
        if (r <= 0) { target_ = o.ref; reason = o.why; break; }
    }
    until_ = now + 9000 + rng_.next() * 6000;
}

} // namespace ant
