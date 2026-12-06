#pragma once
#include <utility>
#include <vector>

namespace eclipse::hacks::Player::NoclipStats {
    /// Level percent of every noclip "death" in the current attempt.
    inline std::vector<float>& deathPercents() {
        static std::vector<float> s_percents;
        return s_percents;
    }

    /// Start/end percent of every stretch spent "dead" under noclip.
    inline std::vector<std::pair<float, float>>& ranges() {
        static std::vector<std::pair<float, float>> s_ranges;
        return s_ranges;
    }
}
