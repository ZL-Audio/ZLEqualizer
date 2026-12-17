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
#include "../../filter_types.hpp"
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
            if constexpr (type == kPeak) {
                return {gain_sqrt * gain_sqrt, gain_sqrt, gain_sqrt};
            } else if constexpr (type == kLowShelf) {
                return {broadcast(1.0) / gain_sqrt, gain_sqrt, gain_sqrt * gain_sqrt};
            } else {
                const auto inv = broadcast(1.0) / gain_sqrt;
                return {gain_sqrt, inv, type == kTiltShelf ? inv : broadcast(1.0)};
            }
        }

        template <FilterType type>
        static std::array<Vec, 5> getPreparedCoefficients(const GainTerms& gain, const double* warp,
                                                          const double* damping) {
            const auto one = broadcast(1.0), two = broadcast(2.0);
            const auto [num, den] = factors<type>(gain, warp, damping);
            const auto den_dc = type == kPeak ? gain.beta : one;
            const auto den_lead = den_dc + den.v + den.middle;
            const auto leading = one + num.v + num.middle;
            if constexpr (std::is_same_v<Coeff, IvantsovSVFCoeff> && type == kPeak) {
                const auto root = hn::Sqrt(den_dc * den.v);
                const auto inv = one / (den_lead * root), inv_root = den_lead * inv;
                return {broadcast(0.5) * leading, (two * den_dc * root) * inv,
                        den.v * inv_root, den_dc * num.v * inv_root, one};
            } else if constexpr (std::is_same_v<Coeff, IvantsovSVFCoeff>) {
                const auto root = hn::Sqrt(den.v);
                const auto common_inv = one / (den_lead * root);
                return {broadcast(0.5) * gain.multiplier * leading, (two * root) * common_inv, root,
                        (gain.multiplier * num.v * den_lead) * common_inv, gain.multiplier};
            } else {
                const auto inv = one / den_lead;
                const auto scale = gain.multiplier * inv;
                return {two * (den_dc - den.v) * inv, (den_dc + den.v - den.middle) * inv, leading * scale,
                        two * (one - num.v) * scale, (one + num.v - num.middle) * scale};
            }
        }

    private:
        struct Factor { Vec v, middle; };

        static auto broadcast(const double value) { return hn::Set(kTag, value); }

        template <FilterType type>
        static std::array<Factor, 2> factors(const GainTerms& gain, const double* warp, const double* damping) {
            const auto l = broadcast(damping[0]), n = broadcast(damping[1]), two = broadcast(2.0);
            if constexpr (type == kPeak) {
                const auto y = broadcast(warp[0]), gy = gain.beta * y;
                const auto vn = hn::Sqrt(hn::MulAdd(n, gain.alpha, broadcast(warp[1])));
                const auto vd = hn::Sqrt(hn::MulAdd(gy, gy, n));
                const auto mn = hn::Sqrt(hn::MulAdd(l, gain.alpha, two * (vn + y)));
                const auto md = hn::Sqrt(hn::MulAdd(two * gain.beta, vd + gy, l));
                return {Factor{vn, mn}, Factor{vd, md}};
            } else {
                const auto r = broadcast(warp[0]), s = broadcast(warp[1]);
                const auto shelf = [&](const Vec a) -> Factor {
                    const auto y = hn::NegMulAdd(r, a, s);
                    const auto v = hn::Sqrt(hn::MulAdd(n, a, y * y));
                    const auto sum = hn::MulAdd(l, a, two * (v + y));
                    return {v, hn::Sqrt(sum)};
                };
                return {shelf(gain.alpha), shelf(gain.beta)};
            }
        }
    };
}
