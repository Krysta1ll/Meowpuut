#pragma once

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

namespace meowpuut::ui {

// What a signed update list turned off from afar. The companion app checks the list and writes `feature:min:max`
// (docs/SETTINGS.md, RemoteOff); this build compares its own number, so the update that mends a feature has it back at once.
inline std::vector<std::string> turnedOff(const std::vector<std::string> &rules, unsigned long build) {
    std::vector<std::string> features;
    for (const auto &rule : rules) {
        const auto first = rule.find(':'), second = rule.find(':', first + 1);
        if (first == std::string::npos || second == std::string::npos) continue;
        if (std::strtoul(rule.c_str() + first + 1, nullptr, 10) <= build && build <= std::strtoul(rule.c_str() + second + 1, nullptr, 10))
            features.push_back(rule.substr(0, first));
    }
    return features;
}

inline bool isOff(const std::vector<std::string> &off, const std::string &feature) {
    return std::find(off.begin(), off.end(), feature) != off.end();
}

} // namespace meowpuut::ui
