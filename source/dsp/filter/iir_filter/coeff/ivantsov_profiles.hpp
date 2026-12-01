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
        constexpr bool hasAsym() const noexcept { return b != 0.0; }
        constexpr bool hasAux() const noexcept { return c != 0.0; }
        constexpr bool hasQ() const noexcept { return c != 0.0; }
    };

    struct Profile {
        Field warp{}, interior{}, nyquist{};

        constexpr bool hasAsym() const noexcept {
            return warp.hasAsym() || interior.hasAsym() || nyquist.hasAsym();
        }
        constexpr bool hasQ() const noexcept {
            return interior.hasQ() || nyquist.hasQ();
        }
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
        case kPeak: case kBandPass: case kNotch:
            return p.warp.empty();
        case kAllPass:
            return !p.warp.hasAux();  // only first-order section uses this warp
        case kLowPass: case kHighPass: case kLowShelf: case kHighShelf: case kTiltShelf:
            return conformal;
        case kFlatTilt:
#if ZL_ENABLE_FILTER_SCALED_PASS
        case kScaledLowPass: case kScaledHighPass:
#endif
            return conformal && !p.warp.hasAux();
        case kFlatGain:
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

    // paste generated profile() switch from optimize_filter_coefficients.ipynb below
    // BEGIN GENERATED PROFILES
    constexpr Profile profile(const FilterType type) noexcept {
        switch (type) {
        case kPeak:         return {{0.0, 0.0, 0.0}, {0.35222028587845144, -4.0945397609909717, 0.37711861454120416}, {-2.5601873129220634, 0.96506870078098472, -0.96904337229599669}};
        case kLowShelf:     return {{-1.2348622131830158, -3.8334755333475905, -2.1842797546915991}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
        case kLowPass:      return {{-1.3160859702529255, -3.3048735404210543, -1.345887084769587}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
        case kHighShelf:    return {{-1.2109693169536664, -3.9009347467148987, -2.1935487472050719}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
        case kHighPass:     return {{-0.34103189458612104, -1.97141807330609, -1.7075313078359344}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
        case kNotch:        return {{0.0, 0.0, 0.0}, {1.4470278465425306, -5.2688469226840988, 2.5729596998957187}, {-3.7241727710936297, 0.63066410757836089, -0.12306096993351977}};
        case kBandPass:     return {{0.0, 0.0, 0.0}, {0.021614631308408044, -0.56225950165336169, 0.044047623114128312}, {-2.8200508257947017, 2.3575014619828321, -0.024073844081369002}};
        case kTiltShelf:    return {{-1.2202729446990572, -3.869075377652178, -2.1911761681635284}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
        case kFlatTilt:     return {{-0.66914409581089651, -4.3660575340794434, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
        case kAllPass:      return {{0.73951860941183856, 0.2326741623797984, 0.0}, {4.4244353188314305, 0.15815398329722807, 0.71475632276779988}, {-3.8192329704192165, -0.36445502353510711, 0.023387163731898752}};
#if ZL_ENABLE_FILTER_SCALED_PASS
        case kScaledLowPass: return {{-1.6733625738539037, -2.3900289882533365, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
        case kScaledHighPass: return {{-0.4482215637027071, -0.32555313832875837, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
#endif
        case kFlatGain:       return {};
        }
        return {};
    }
    // END GENERATED PROFILES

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
