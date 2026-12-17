// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <limits>
#include "../../filter_types.hpp"

namespace zldsp::filter::ivantsov {
    struct Field {
        double k{}, b{}, c{};

        constexpr bool empty() const noexcept { return k == 0.0 && b == 0.0 && c == 0.0; }
        constexpr bool hasAux() const noexcept { return c != 0.0; }
        constexpr bool hasQ() const noexcept { return c != 0.0; }
    };

    struct Profile {
        Field warp{}, interior{}, nyquist{};

        constexpr bool hasQ() const noexcept {
            return interior.hasQ() || nyquist.hasQ();
        }
    };

    // fit notch detuning directly with fixed L and slope at Nyquist
    inline constexpr double kNotchL0 = 0.53, kNotchL1 = 5.2;
    struct NotchProfile {
        double l2, l3, n0, n1, n2;
    };

    constexpr double constexprSqrt(const double x) noexcept {
        if (x <= 0.0) { return 0.0; }
        double g = x >= 1.0 ? x : 1.0;
        for (int i = 0; i < 16; ++i) {
            g = 0.5 * (g + x / g);
        }
        return g;
    }

    constexpr bool isFinite(const double x) noexcept {
        return x >= -std::numeric_limits<double>::max() && x <= std::numeric_limits<double>::max();
    }

    constexpr bool isValidNotchProfile(const NotchProfile p) noexcept {
        // both quadratics in v = 1 - 2*f0/fs must stay positive
        return isFinite(p.l2) && isFinite(p.l3) && isFinite(p.n0) && isFinite(p.n1) && isFinite(p.n2)
            && p.l3 > 0.0 && p.n0 > 0.0 && p.n2 > 0.0
            && p.l2 * p.l2 < 4.0 * kNotchL1 * p.l3 && p.n1 * p.n1 < 4.0 * p.n0 * p.n2;
    }

    // analytical min of 1 + 0.25*(1 - m^2)^2*(k + b*m + c*v) over m, v in [-1, 1]
    // stationary point solves 5*beta*m^2 - 4*alpha*m - beta = 0 (alpha = k - |c|, beta = |b|)
    constexpr double minFieldMultiplier(const Field f) noexcept {
        if (!isFinite(f.k) || !isFinite(f.b) || !isFinite(f.c)) { return 0.0; }
        const double abs_b = f.b < 0.0 ? -f.b : f.b;
        const double abs_c = f.c < 0.0 ? -f.c : f.c;
        const double alpha = f.k - abs_c;
        if (abs_b == 0.0) {
            return 1.0 + 0.25 * (alpha < 0.0 ? alpha : 0.0);
        }
        if (alpha >= abs_b) { return 1.0; }
        // scale quadratic before sqrt; use conjugate when alpha < 0 to avoid cancellation
        const double scale = -alpha > abs_b ? -alpha : abs_b;
        const double a = alpha / scale, b = abs_b / scale;
        const double root = constexprSqrt(4.0 * a * a + 5.0 * b * b);
        const double m_star = a < 0.0 ? b / (root - 2.0 * a) : (2.0 * a + root) / (5.0 * b);
        const double om2 = 1.0 - m_star * m_star;
        const double val = 1.0 + 0.25 * (om2 * om2) * (alpha - abs_b * m_star);
        return val < 1.0 ? val : 1.0;
    }

    constexpr bool isPositiveField(const Field f) noexcept {
        return minFieldMultiplier(f) > 1e-3;
    }

    constexpr bool isValidProfile(const Profile p) noexcept {
        return isPositiveField(p.warp) && isPositiveField(p.interior) && isPositiveField(p.nyquist);
    }

    constexpr bool isValidProfile(const FilterType type, const Profile p) noexcept {
        if (!isValidProfile(p)) { return false; }
        const bool conformal = p.interior.empty() && p.nyquist.empty();
        switch (type) {
        case kPeak: case kBandPass:
            return p.warp.empty();
        case kAllPass:
            return !p.warp.hasAux();  // only first-order section uses this warp
        case kLowPass: case kHighPass: case kLowShelf: case kHighShelf: case kTiltShelf:
#if ZL_ENABLE_FILTER_SCALED_PASS
        case kScaledLowPass: case kScaledHighPass:
#endif
            return conformal;
        case kFlatTilt:
            return conformal && !p.warp.hasAux();
        case kFlatGain: case kNotch:  // kNotch uses kNotchProfile
            return conformal && p.warp.empty();
        }
        return false;
    }

    // filters with a DC zero use Ivantsov Eq. (2.11)
    constexpr bool usesHighPassMap(const FilterType type) noexcept {
#if ZL_ENABLE_FILTER_SCALED_PASS
        if (type == kScaledHighPass) { return true; }
#endif
        return type == kHighPass || type == kBandPass;
    }

    // paste the generated block from ivantsov_profiles_generated.hpp below
    // BEGIN GENERATED PROFILES
    inline constexpr NotchProfile kNotchProfile{-17.886596237286017, 26.560935381892378, 0.6184638531441029, 0.1597910616408911, 1.825320260201514};

    constexpr Profile profile(const FilterType type) noexcept {
        switch (type) {
        case kPeak:         return {{0.0, 0.0, 0.0}, {0.84755985543093415, -3.7018456021553767, 1.2416921313057789}, {-3.4531281567939778, -3.5828523276558308, -0.015879117418596388}};
        case kLowShelf:     return {{-1.4866294108110838, -4.8858974070593657, -1.6789073725787573}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
        case kLowPass:      return {{-1.2440544952049786, -4.1641776075177024, -1.5849875715162771}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
        case kHighShelf:    return {{-1.5016581327867062, -4.9609043331481679, -1.6336236593254145}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
        case kHighPass:     return {{-0.52005893190015917, -2.3802269384420738, -1.4672755132236017}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
        case kNotch:        return {};
        case kBandPass:     return {{0.0, 0.0, 0.0}, {0.16195669563851325, -0.068642938778814555, 0.20555013283775697}, {-3.1870684650253769, 0.10154481811297178, -0.071141606081821088}};
        case kTiltShelf:    return {{-1.5513108405194251, -5.0222564847197892, -1.5789430488808871}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
        case kFlatTilt:     return {{-0.62590931398955951, -4.9410939140049122, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
        case kAllPass:      return {{3.9765452855309955, 0.11071448628822762, 0.0}, {3.787612631063253, 2.2121530097172752, 3.3742243726535945}, {-3.484231314482324, 1.5774370844085515, 0.25490451718327289}};
#if ZL_ENABLE_FILTER_SCALED_PASS
        case kScaledLowPass:  return profile(kLowPass);
        case kScaledHighPass: return profile(kHighPass);
#endif
        case kFlatGain:       return {};
        }
        return {};
    }
    // END GENERATED PROFILES

    static_assert(isValidNotchProfile(kNotchProfile), "Notch damping must stay positive.");

    static_assert([] {
        constexpr FilterType types[]{kPeak, kLowShelf, kLowPass, kHighShelf, kHighPass,
                                     kNotch, kBandPass, kTiltShelf, kFlatTilt, kAllPass, kFlatGain,
#if ZL_ENABLE_FILTER_SCALED_PASS
                                     kScaledLowPass, kScaledHighPass,
#endif
        };
        for (const auto type : types) {
            if (!isValidProfile(type, profile(type))) { return false; }
        }
        return true;
    }(), "Profile multipliers must stay positive and fields must match the filter type.");
}
