#pragma once
// Director camera (port of story.js Director): follows the most interesting thing going on.
// An active fight beats everything; big or bad story events grab the camera; otherwise it picks
// the queen, a forager bringing food, a digger, a nurse carrying brood, a scout or the nest.
// Presentation-only: it has its own RNG and never touches the simulation's randomness.
#include <optional>
#include <string>

#include "core/Rng.h"

namespace ant {

class Sim;
struct ChronicleEntry;

struct FollowRef {
    enum class Kind { Ant, Creature, Point } kind = Kind::Point;
    int id = 0;
    double x = 0, y = 0;
};

class Director {
public:
    Director() : rng_(cryptoState()) {}
    bool on = false;
    std::string reason;

    bool toggle(std::optional<bool> v = std::nullopt);
    void onStory(const ChronicleEntry& e, double nowMs);
    // Returns where the camera should follow this frame (nothing when off).
    std::optional<FollowRef> frame(Sim& sim, double nowMs);

private:
    void pick(Sim& sim, double nowMs);
    bool alive(Sim& sim, const FollowRef& f) const;
    std::optional<FollowRef> target_;
    double until_ = 0;
    FastRng rng_;
};

} // namespace ant
