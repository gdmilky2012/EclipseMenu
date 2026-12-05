#pragma once
#include <vector>

namespace eclipse::hacks::Player::NoclipStats {
    /// Level percent of every noclip "death" in the current attempt.
    inline std::vector<float>& deathPercents() {
        static std::vector<float> s_percents;
        return s_percents;
    }
}
