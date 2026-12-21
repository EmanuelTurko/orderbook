#pragma once

#include <string_view>
#include <string>
#include <optional>
class LineBuffer {
public:
    auto append(std::string_view sv) -> void {
        _pending += sv;
    }
    auto nextLine() -> std::optional<std::string> {
        auto steps = _pending.find('\n');
        if (steps == std::string::npos) return std::nullopt;

        auto line = _pending.substr(0,steps);
        _pending.erase(0,steps+1);

        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        return line;

    }
private:
    std::string _pending;
};