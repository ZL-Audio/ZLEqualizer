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
#include <cmath>
#include <cstddef>
#include <numbers>
#include "ivantsov_profiles.hpp"

namespace zldsp::filter::ivantsov {
    inline constexpr double kPi = std::numbers::pi;
    inline constexpr double kPiSq = kPi * kPi;
    inline constexpr double kInvPiSq = 1.0 / kPiSq;
    inline constexpr double kSigma = 2.00143;
    inline constexpr double kSigmaSq = kSigma * kSigma;
    inline constexpr double kS0 = kSigmaSq * kInvPiSq;
    inline constexpr double kS0HpInf = 4.0 * kInvPiSq;

    // C1-monotone Hermite bridge for Eq. (2.10): [0.4996419767, 0.515]
    inline constexpr double kBridgeStart = 0.4996419767299294, kBridgeEnd = 0.515;
    // C1-monotone Hermite bridge for Eq. (2.11) S0(x): [0.495, 0.505]
    inline constexpr double kHpBridgeStart = 0.495, kHpBridgeEnd = 0.505;

    struct BaseMap {
        double r0, s0;
    };

    // fit t*cot(pi*t/2)/(1 - t^2) in t^2 for t = 2*f0/fs in (0, 1]
    // factor out the pole at DC and the zero at Nyquist
    inline double cotSquared(const double t) {
        const double z = t * t;
        const double p = 0.6366197723675814 + z * (-0.1002190373987742 + z * (0.003453818980786812
                       + z * (-1.930007112695314e-5 - 4.976543227203295e-8 * z)));
        const double q = 1.0 + z * (-0.33495666239680266 + z * (0.0226485337561221
                       - 0.00035234184242549947 * z));
        const double cot = (1.0 - t) * (1.0 + t) * p / (t * q);
        return cot * cot;
    }

    // fit 4/(pi*t)^2 - cot^2(pi*t/2) directly to avoid cancellation at DC
    inline double highPassS(const double t) {
        const double z = t * t;
        const double p = 2.0 / 3.0 + z * (-0.5899951634304239 + z * (0.1316087457738801
                       + z * (-0.011007203190926138 + z * (0.0003080496268656112
                       - 1.4819948715436831e-8 * z))));
        const double q = 1.0 + z * (-0.6382526351184019 + z * (0.13656659625645318
                       + z * (-0.011110962147011696 + 0.0003087767388308614 * z)));
        return p / q;
    }

    constexpr double getWrappingR0(const double w0) {
        if (w0 <= kBridgeStart) {
            return kS0 + cotSquared(2.0 * w0);
        }
        if (w0 >= kBridgeEnd) {
            const auto px = kPi * w0;
            return 1.0 / (px * px);
        }
        const auto t = (w0 - kBridgeStart) * 65.112546218677593;
        return 0.4058657640249656 + t * (-0.00010853680918800215
            + t * (-0.048536290048622796 + t * 0.024798795672275109));
    }

    // eq. (2.11): exact DC slope R0 = 1/(pi*x)^2, smooth across Nyquist
    constexpr BaseMap getHighPassBaseMap(const double w0) {
        const auto px = kPi * w0;
        const auto r0 = 1.0 / (px * px);
        if (w0 <= kHpBridgeStart) {
            return {r0, highPassS(2.0 * w0)};
        }
        if (w0 >= kHpBridgeEnd) {
            return {r0, kS0HpInf};
        }
        const auto t = (w0 - kHpBridgeStart) * 100.0;
        const auto s0 = 0.41326687562750047 + t * (-0.015720337272803801
            + t * (0.0074942513711594855 + t * 0.00024394484349494344));
        return {r0, s0};
    }

    inline BaseMap baseMapAt(const double x, const bool hp_map = false) {
        return hp_map ? getHighPassBaseMap(x) : BaseMap{getWrappingR0(x), kS0};
    }

    inline double frequencyCoord(const double x) {
        const auto z = 4.0 * x * x;
        return z / (1.0 + z);
    }

    inline double localizedTermFromU(const double u) {
        const auto t = u * (1.0 - u);
        return 4.0 * t * t;
    }

    inline double frequencyTerm(const double x) {
        return localizedTermFromU(frequencyCoord(x));
    }

    constexpr double evalField(const Field f, const double t2, const double asym, const double v = 0.0) noexcept {
        double inner = f.k;
        if (f.b != 0.0) { inner += f.b * asym; }
        if (f.c != 0.0) { inner += f.c * v; }
        return t2 * inner;
    }

    inline constexpr double kPeakJoinWidth = 0.2;  // half-width relative to N

    struct WarpContext {
        double r, s, t2, asym;
    };

    struct ShelfContext {
        double r0, gain_sqrt, u{}, v_ord{};
    };

    struct PassBankContext {
        WarpContext warp;
        double y, y2, rs, lp_mid;
    };

    struct ShelfBankContext {
        WarpContext warp;
        double rs, gain_sqrt, inv_gain_sqrt, out_gain;
        double yh, yh2, yl, yl2;
    };

    struct Shape {
        double r, s, l, n;
    };

    struct NotchShape {
        double y, l, n, middle;
    };

    // squared detuning = (cot^2(pi*f/fs) + y)^2 / (L*cot^2(pi*f/fs) + N)
    // store y directly to preserve the null when R and S nearly coincide
    inline NotchShape notchShape(const double x) {
        // limit the slow pole's time constant to about 24 ms at 48 kHz for Qs = 1 at Nyquist
        constexpr double floor = 1.0e-7;
        constexpr auto p = kNotchProfile;
        const double t = 2.0 * x;
        if (t < 1.0) {
            const double a = cotSquared(t), v = 1.0 - t;
            const double l = a + kS0 + t * t * (kNotchL0 - kS0 + v * (kNotchL1 + v * (p.l2 + v * p.l3)));
            // N - floor scales with cot^2(pi*f0/fs) to restore the upper skirt near Nyquist
            const double n = floor + a * (kS0 + t * t * (p.n0 + v * (p.n1 + v * p.n2)));
            return {-a, l, n, 0.0};
        }
        // match L and its slope at t = 1, with L ~ C/t^2 as t grows
        constexpr double c = kS0HpInf, d = 4.0 * kNotchL0 - 2.0 * kS0 - kNotchL1;
        constexpr double e = 12.0, f = c - kNotchL0 - d - e;
        const double u = 1.0 / t, v = 1.0 - u;
        // fade sqrt(y) so the middle numerator term has zero slope at the join
        const double w = std::min(1.0, v * 0x1p18);
        const double b = (2.0 / kPi + 0.875 * u) * v * (w * (2.0 - w));
        const double g = u * (3.0 - 2.0 * u);
        const double l = u * u * (kNotchL0 + v * (d + v * (e + v * f)));
        const double n = u * u * (v * v * (c * c + 0.75 * u) + floor * g * g);
        return {b * b, l, n, 2.0 * b};
    }

    // bounded order coordinate in [-1/3, 1): -1/3 at n=1, 0 at n=2, 1/3 at n=4
    constexpr double orderCoord(const std::size_t order) noexcept {
        const double n = static_cast<double>(order);
        return order == 0 ? 0.0 : (n - 2.0) / (n + 2.0);
    }

    // shelf bank cache stores shared (R, S) followed by (L/Q^2, N/Q^2) per section
    constexpr std::size_t shelfBankCacheSize(const std::size_t sections) { return 2 + 2 * sections; }

    // use a smooth minimum of R0 and S0 as the weight of sw in R
    inline double splitWeight(const BaseMap base) {
        const double d = base.r0 - base.s0;
        return 0.5 * (base.r0 + base.s0 - std::sqrt(d * d + 1e-6 * base.r0 * base.s0));
    }

    inline WarpContext makeWarp(const BaseMap base, const double u, const Field warp_field, const double v_ord = 0.0) {
        const auto t2 = localizedTermFromU(u);
        const auto asym = 2.0 * u - 1.0;
        if (warp_field.empty()) {
            return {base.r0, base.s0, t2, asym};
        }
        const auto sw = evalField(warp_field, t2, asym, v_ord);
        return {base.r0 + splitWeight(base) * sw, base.s0 + base.s0 * sw, t2, asym};
    }

    inline Shape shapeFromWarp(const WarpContext& w, const Profile weights, const double q = 1.0) {
        const double v = weights.hasQ() ? (q - 1.0) / (q + 1.0) : 0.0;
        const auto pl = 1.0 + (weights.interior.empty() ? 0.0 : evalField(weights.interior, w.t2, w.asym, v));
        const auto pn = 1.0 + (weights.nyquist.empty() ? 0.0 : evalField(weights.nyquist, w.t2, w.asym, v));
        return {w.r, w.s, w.r * pl, w.r * w.s * pn};
    }

    inline Shape makeShapeFromBase(const BaseMap base, const double u, const double q,
                                   const Profile weights, const double v_ord = 0.0) {
        return shapeFromWarp(makeWarp(base, u, weights.warp, v_ord), weights, q);
    }

    inline Shape shapeAt(const double x, const Profile weights, const bool hp_map = false,
                         const double q = 1.0, const double v_ord = 0.0) {
        return makeShapeFromBase(baseMapAt(x, hp_map), frequencyCoord(x), q, weights, v_ord);
    }

    // minimum-phase taps: [dc + nyquist + middle, 2(dc - nyquist), dc + nyquist - middle]
    struct Factor {
        double dc, nyquist, middle;
        double leading() const { return dc + nyquist + middle; }
    };

    inline Factor dampedFactor(const double y, const double y2, const double l, const double n) {
        const auto v = std::sqrt(y2 + n);
        // l bounds cancellation in v + y when y < 0
        return {1.0, v, std::sqrt(std::max(0.0, 2.0 * (v + y) + l))};
    }

    // scale the reciprocal-gain factor by g before taking either root
    // y is scaled by g, and l and n are scaled by g^2
    inline Factor reciprocalFactor(const double g, const double y, const double l, const double n) {
        const auto v = std::sqrt(y * y + n);
        return {g, v, std::sqrt(2.0 * g * (v + y) + l)};
    }

    inline Factor shelfFactor(const double gain, const double r, const double s, const double l, const double n) {
        const auto y = s - r * gain;
        return dampedFactor(y, y * y, l * gain, n * gain);
    }
}
