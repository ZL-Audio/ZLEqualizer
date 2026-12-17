// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include "filter_types.hpp"

#include <cmath>
#include <array>
#include <numbers>

#include "../chore/decibels.hpp"

namespace zldsp::filter {
    inline constexpr double pi = std::numbers::pi;
    inline constexpr double ppi = 2 * std::numbers::pi;

#if ZL_ENABLE_FILTER_SCALED_PASS
    inline constexpr bool isScaledPass(const FilterType type) {
        return type == kScaledLowPass || type == kScaledHighPass;
    }
#endif

    inline constexpr bool isLowPass(const FilterType type) {
#if ZL_ENABLE_FILTER_SCALED_PASS
        if (type == kScaledLowPass) { return true; }
#endif
        return type == kLowPass;
    }

    inline constexpr bool isHighPass(const FilterType type) {
#if ZL_ENABLE_FILTER_SCALED_PASS
        if (type == kScaledHighPass) { return true; }
#endif
        return type == kHighPass;
    }

    inline constexpr bool isPass(const FilterType type) {
        return isLowPass(type) || isHighPass(type);
    }

    inline constexpr bool isGainFilter(const FilterType type) {
        return type == kPeak || type == kLowShelf || type == kHighShelf
            || type == kTiltShelf || type == kFlatTilt || type == kFlatGain;
    }

    enum FilterStructure {
        kIIR, kSVF, kParallel
    };

    struct FilterParameters {
        FilterType filter_type;
        size_t order;
        double freq, gain, q;
    };

    inline double dotProduct(const std::array<double, 3>& x, const std::array<double, 3>& y) {
        return x[0] * y[0] + x[1] * y[1] + x[2] * y[2];
    }

    inline double gainToDB(const double gain) {
        return chore::gainToDecibels(gain);
    }

    inline double dbToGain(const double db) {
        return chore::decibelsToGain(db);
    }

    inline std::array<double, 2> getBandwidth(const double w0, const double q) {
        const auto h = 0.5 / q;
        const auto scale = h + std::sqrt(h * h + 1.0);
        return {w0 / scale, w0 * scale};
    }

    namespace detail {
        constexpr double constexprCos(const double x) noexcept {
            const double x2 = x * x;
            double term = 1.0, sum = 1.0;
            for (int k = 1; k <= 12; ++k) {
                term *= -x2 / static_cast<double>((2 * k - 1) * (2 * k));
                sum += term;
            }
            return sum;
        }

        inline constexpr auto kButterworthQ = [] {
            std::array<std::array<double, 8>, 9> table{};
            for (size_t m = 1; m <= 8; ++m) {
                const double theta = pi / (4.0 * static_cast<double>(m));
                for (size_t i = 0; i < m; ++i) {
                    table[m][i] = 0.5 / constexprCos(theta * static_cast<double>(2 * i + 1));
                }
            }
            return table;
        }();

        constexpr double constexprExp(const double x) noexcept {
            double term = 1.0, sum = 1.0;
            for (int k = 1; k <= 24; ++k) {
                term *= x / static_cast<double>(k);
                sum += term;
            }
            return sum;
        }

        constexpr double constexprSqrtPos(const double x) noexcept {
            if (x <= 0.0) { return 0.0; }
            double g = x >= 1.0 ? x : 1.0;
            for (int i = 0; i < 16; ++i) { g = 0.5 * (g + x / g); }
            return g;
        }

        // precomputed sqrt(1 - g^2) / g for g = 10^(-6 / (20 * n)), even n in 2..16
        inline constexpr auto kBandwidthQScale = [] {
            std::array<double, 9> table{};
            for (size_t m = 1; m <= 8; ++m) {
                const double inv_g2 = constexprExp(0.3 * std::numbers::ln10 / static_cast<double>(m));
                table[m] = constexprSqrtPos(inv_g2 - 1.0);
            }
            return table;
        }();
    }

    class PassQDistribution {
    public:
        PassQDistribution(const size_t order, const double q) :
            count_(order / 2) {
            if (count_ <= 1) {
                qs_[0] = q;
                return;
            }
            const double rq = std::numbers::sqrt2 * q;
            if (count_ <= qs_.size()) {
                const auto& base = detail::kButterworthQ[count_];
                if (std::abs(rq - 1.0) <= 4e-16) {
                    qs_ = base;
                    return;
                }
                const double m = static_cast<double>(count_);
                const double n = static_cast<double>(order);
                const double log2_rq = std::log2(rq);
                const double rescale = log2_rq * (12.0 * std::numbers::ln2 / std::numbers::ln10) / (n * std::sqrt(n));
                double cur = std::exp2(log2_rq / m + (0.5 - 0.5 * m) * rescale);
                const double step = std::exp2(rescale);
                for (size_t i = 0; i < count_; ++i) {
                    qs_[i] = base[i] * cur;
                    cur *= step;
                }
            } else {
                const double m = static_cast<double>(count_);
                theta_ = pi / m / 4.0;
                scale_ = std::pow(rq, 1.0 / m);
                rescale_ = std::log10(rq) / std::pow(static_cast<double>(order), 1.5) * 12.0;
            }
        }

        [[nodiscard]] double get(const size_t i) const {
            if (count_ <= qs_.size()) { return qs_[i]; }
            const auto centered = static_cast<double>(i) - static_cast<double>(count_) * 0.5 + 0.5;
            return 0.5 / std::cos(theta_ * static_cast<double>(2 * i + 1))
                   * scale_ * std::pow(2.0, centered * rescale_);
        }

    private:
        size_t count_{};
        double theta_{}, scale_{}, rescale_{};
        std::array<double, 8> qs_{};
    };
}
