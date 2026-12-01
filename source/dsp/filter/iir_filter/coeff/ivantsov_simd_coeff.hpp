// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <array>
#include <type_traits>

#include "ivantsov_coeff.hpp"
#include "ivantsov_svf_coeff.hpp"
#include "ivantsov_common.hpp"
#include "../../helpers.hpp"
#include "../../../vector/highway_import.hpp"

namespace zldsp::filter {
    namespace hn = hwy::HWY_NAMESPACE;

    /**
     * design Ivantsov coefficients for consecutive samples in SIMD lanes
     * @tparam Coeff the coefficient type (IvantsovCoeff or IvantsovSVFCoeff)
     */
    template <class Coeff>
    class IvantsovSIMDCoeff {
        static_assert(std::is_same_v<Coeff, IvantsovCoeff> || std::is_same_v<Coeff, IvantsovSVFCoeff>);

    public:
        static constexpr hn::ScalableTag<double> kTag{};
        static constexpr size_t kLanes = hn::MaxLanes(kTag);
        using Vec = hn::VFromD<decltype(kTag)>;

        struct GainTerms {
            Vec alpha, beta, multiplier;
        };

        template <FilterType type>
        static GainTerms getGainTerms(const Vec gain_sqrt) {
            Vec alpha_gain, beta_gain, multiplier;
            if constexpr (type == kPeak) {
                alpha_gain = gain_sqrt * gain_sqrt;
                beta_gain = broadcast(1.0) / alpha_gain;
                multiplier = broadcast(1.0);
            } else if constexpr (type == kLowShelf) {
                alpha_gain = broadcast(1.0) / gain_sqrt;
                beta_gain = gain_sqrt;
                multiplier = gain_sqrt * gain_sqrt;
            } else {
                alpha_gain = gain_sqrt;
                beta_gain = broadcast(1.0) / gain_sqrt;
                if constexpr (type == kTiltShelf) {
                    multiplier = beta_gain;
                } else {
                    multiplier = broadcast(1.0);
                }
            }
            return {alpha_gain, beta_gain, multiplier};
        }

        template <FilterType type>
        static std::array<Vec, 5> getCoefficients(const GainTerms& gain, const double* cache) {
            if constexpr (type == kPeak) {
                return getPreparedCoefficients<type>(gain, cache, cache + 2);
            } else {
                const auto a = Coeff::template getCachedShelfShape<type>(cache);
                const double warp[]{a.r, a.s}, damping[]{a.l, a.n};
                return getPreparedCoefficients<type>(gain, warp, damping);
            }
        }

        template <FilterType type>
        static std::array<Vec, 5> getPreparedCoefficients(const GainTerms& gain, const double* warp,
                                                          const double* damping) {
            const auto num = factor<type>(gain.alpha, warp, damping);
            const auto den = factor<type>(gain.beta, warp, damping);
            const auto one = broadcast(1.0), two = broadcast(2.0);
            const auto den_lead = one + den.v + den.middle;
            const auto leading = one + num.v + num.middle;
            if constexpr (std::is_same_v<Coeff, IvantsovSVFCoeff>) {
                const auto root = hn::Sqrt(den.v);
                const auto common_inv = one / (den_lead * root);
                return {broadcast(0.5) * gain.multiplier * leading, (two * root) * common_inv, root,
                        (gain.multiplier * num.v * den_lead) * common_inv, gain.multiplier};
            } else {
                const auto inv = one / den_lead;
                const auto scale = gain.multiplier * inv;
                return {two * (one - den.v) * inv, (one + den.v - den.middle) * inv, leading * scale,
                        two * (one - num.v) * scale, (one + num.v - num.middle) * scale};
            }
        }

    private:
        struct Factor { Vec v, middle; };

        static auto broadcast(const double value) { return hn::Set(kTag, value); }

        template <FilterType type>
        static Factor factor(const Vec gain, const double* warp, const double* damping) {
            const auto n = broadcast(damping[1]) * gain;
            const auto l = broadcast(damping[0]) * gain;
            Vec y, v;
            if constexpr (type == kPeak) {
                y = broadcast(warp[0]);
                v = hn::Sqrt(broadcast(warp[1]) + n);
            } else {
                y = broadcast(warp[1]) - broadcast(warp[0]) * gain;
                v = hn::Sqrt(y * y + n);
            }
            const auto sum = hn::Max(hn::Zero(kTag), broadcast(2.0) * (v + y) + l);
            return {v, hn::Sqrt(sum)};
        }
    };
}
