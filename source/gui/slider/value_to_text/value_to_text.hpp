// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace zlgui {
    /**
     * convert a double value to a display string
     * - the range is selected by the absolute rounded value BEFORE the "K" conversion:
     *   [0, 10), [10, 100), [100, 1K), [1K, 10K), [10K, 100K), [100K, inf)
     * - the number of decimals of the selected range is applied AFTER the "K" conversion
     * - if rounding pushes the value into the next range (e.g., 9.996 -> 10.00), the next range is used instead
     */
    class ValueToText {
    public:
        enum class KiloMode {
            kNone = 0, // never use "K"
            k1K = 1, // use "K" for rounded value >= 1K
            k10K = 2, // use "K" for rounded value >= 10K
            k100K = 3 // use "K" for rounded value >= 100K
        };

        static constexpr size_t kNumRanges = 6;

        KiloMode use_kilo_{KiloMode::k10K};
        std::array<int, kNumRanges> decimals_{3, 2, 1, 0, 1, 0};
        bool trim_zeros_{true};

        ValueToText() = default;

        ValueToText(const KiloMode use_kilo, const std::array<int, kNumRanges>& decimals,
                    const bool trim_zeros = true) :
            use_kilo_(use_kilo), decimals_(decimals), trim_zeros_(trim_zeros) {
        }

        std::string operator()(const double value) const {
            if (!std::isfinite(value)) {
                return std::isnan(value) ? std::string{"nan"} : std::string{value > 0.0 ? "inf" : "-inf"};
            }
            const auto abs_value = std::abs(value);
            size_t idx = getRangeIdx(abs_value);
            std::string str;
            bool use_k = false;
            while (true) {
                use_k = useKilo(idx);
                const auto display_value = use_k ? abs_value * 0.001 : abs_value;
                str = format(display_value, std::clamp(decimals_[idx], 0, 15));
                if (idx + 1 >= kNumRanges) {
                    break;
                }
                // check whether the rounded value has reached the next range
                const auto rounded_value = std::strtod(str.c_str(), nullptr) * (use_k ? 1000.0 : 1.0);
                if (rounded_value < kUpperBounds[idx]) {
                    break;
                }
                idx += 1;
            }
            if (trim_zeros_) {
                trimZeros(str);
            }
            // avoid "-0"
            if (value < 0.0 && std::strtod(str.c_str(), nullptr) != 0.0) {
                str.insert(str.begin(), '-');
            }
            if (use_k) {
                str.push_back('K');
            }
            return str;
        }

    private:
        static constexpr std::array<double, kNumRanges - 1> kUpperBounds{10.0, 100.0, 1e3, 1e4, 1e5};

        static size_t getRangeIdx(const double abs_value) {
            size_t idx = 0;
            while (idx < kUpperBounds.size() && abs_value >= kUpperBounds[idx]) {
                idx += 1;
            }
            return idx;
        }

        bool useKilo(const size_t idx) const {
            // k1K -> range 3, k10K -> range 4, k100K -> range 5
            return use_kilo_ != KiloMode::kNone && idx >= static_cast<size_t>(use_kilo_) + 2;
        }

        static std::string format(const double x, const int decimals) {
            char buffer[64];
            std::snprintf(buffer, sizeof(buffer), "%.*f", decimals, x);
            return std::string{buffer};
        }

        static void trimZeros(std::string& str) {
            if (str.find('.') == std::string::npos) {
                return;
            }
            const auto last_not_zero = str.find_last_not_of('0');
            if (last_not_zero != std::string::npos) {
                str.erase(last_not_zero + 1);
            }
            if (!str.empty() && str.back() == '.') {
                str.pop_back();
            }
        }
    };
}
