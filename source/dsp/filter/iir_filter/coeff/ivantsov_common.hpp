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

    inline double getWrappingR0(const double w0) {
        if (w0 <= kBridgeStart) {
            const auto t = std::tan(kPi * w0);
            return kS0 + 1.0 / (t * t);
        }
        if (w0 >= kBridgeEnd) {
            const auto px = kPi * w0;
            return 1.0 / (px * px);
        }
        const auto t = (w0 - kBridgeStart) * 65.112546218677593;
        return 0.4058657640249656 + t * (-0.00010853680918800215
            + t * (-0.048536290048622796 + t * 0.024798795672275109));
    }

    inline double getWrappingW2(const double w0) {
        return kPiSq * getWrappingR0(w0);
    }

    // eq. (2.11): exact DC slope R0 = 1/(pi*x)^2, smooth across Nyquist
    inline BaseMap getHighPassBaseMap(const double w0) {
        const auto px = kPi * w0;
        const auto z = px * px;
        const auto r0 = 1.0 / z;
        if (w0 < 1e-3) {
            return {r0, (2.0 / 3.0) - z * ((1.0 / 15.0) + z * (2.0 / 189.0))};
        }
        if (w0 <= kHpBridgeStart) {
            const auto t = std::tan(px);
            return {r0, r0 - 1.0 / (t * t)};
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

    // bounded order coordinate in [-1/3, 1): -1/3 at n=1, 0 at n=2, 1/3 at n=4
    constexpr double orderCoord(const std::size_t order) noexcept {
        const double n = static_cast<double>(order);
        return order == 0 ? 0.0 : (n - 2.0) / (n + 2.0);
    }

    // shelf bank cache stores shared (R, S) followed by (L/Q^2, N/Q^2) per section
    constexpr std::size_t shelfBankCacheSize(const std::size_t sections) { return 2 + 2 * sections; }

    // smooth split preserves R0 - S0 for d > 0 and R0 / S0 for d < 0
    inline WarpContext makeWarpFromSw(const BaseMap base, const double sw,
                                      const double t2 = 0.0, const double asym = 0.0) {
        if (sw == 0.0) {
            return {base.r0, base.s0, t2, asym};
        }
        const auto pw = 1.0 + sw;
        const auto d = base.r0 - base.s0;
        const auto eps_sq = 1e-6 * base.r0 * base.s0;
        const auto rad = std::sqrt(d * d + eps_sq);
        const auto d_pos = d >= 0.0 ? 0.5 * (d + rad) : (0.5 * eps_sq) / (rad - d);
        const auto r_rem = d >= 0.0 ? (base.r0 * base.s0 - 0.25 * eps_sq) / (0.5 * (base.r0 + base.s0 + rad))
                                    : base.r0 - d_pos;
        return {d_pos + r_rem * pw, base.s0 * pw, t2, asym};
    }

    inline WarpContext makeWarp(const BaseMap base, const double u, const Field warp_field, const double v_ord = 0.0) {
        const auto t2 = localizedTermFromU(u);
        const auto asym = 2.0 * u - 1.0;
        if (warp_field.empty()) {
            return {base.r0, base.s0, t2, asym};
        }
        return makeWarpFromSw(base, evalField(warp_field, t2, asym, v_ord), t2, asym);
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

    // legacy zero-weight helper from w2 = pi^2 * R0
    inline Shape shapeFromW2(const double w2) {
        const auto r0 = w2 * kInvPiSq;
        return {r0, kS0, r0, r0 * kS0};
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

    inline Factor shelfFactor(const double gain, const double r, const double s, const double l, const double n) {
        const auto y = s - r * gain;
        return dampedFactor(y, y * y, l * gain, n * gain);
    }

    struct Core {
        double v, d, pi_sq_term;
    };

    inline Core getCore(const double w2, const double zeta2) {
        const auto z_term = 2.0 * zeta2 - 1.0;
        const auto kappa = w2 * z_term + kSigmaSq;
        const auto v = std::sqrt(std::abs(w2 * w2 + 2.0 * kSigmaSq * w2 * z_term + kSigmaSq * kSigmaSq));
        const auto term = kPi * std::sqrt(std::abs(2.0 * (v + kappa)));
        return {v, kPiSq + term + v, term};
    }
}
