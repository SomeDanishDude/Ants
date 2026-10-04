#pragma once
// Plain-text log at %APPDATA%\AntColony\logs\last.log (overwritten each run, flushed per line).
#include <format>
#include <string>

namespace ant::log {

void open();
void write(const std::string& line);

template <class... Args>
void info(std::format_string<Args...> fmt, Args&&... args) { write(std::format(fmt, std::forward<Args>(args)...)); }

} // namespace ant::log
