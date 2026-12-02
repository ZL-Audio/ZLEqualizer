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
#if ZL_ENABLE_FILTER_SCALED_PASS
        case kScaledLowPass: case kScaledHighPass:
#endif
            return conformal;
        case kFlatTilt:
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
        case kPeak:         return {{0.0, 0.0, 0.0}, {0.42084632482564699, -3.6656481887253043, 0.4099568802031619}, {-2.5768580057066388, 0.91458444102867453, -0.890211201607087}};
        case kLowShelf:     return {{-1.2336189944103646, -3.8406064617434184, -2.1800759624266473}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
        case kLowPass:      return {{-1.3171470838027075, -3.3009439772975457, -1.3409014577331468}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
        case kHighShelf:    return {{-1.2097683083700317, -3.9087205187138165, -2.1883396755422884}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
        case kHighPass:     return {{-0.3410727531034341, -1.9710199405560804, -1.7072940978278546}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
        case kNotch:        return {{0.0, 0.0, 0.0}, {1.2024558100401408, -2.432173357049336, 0.9889747524679563}, {-3.3756027050047668, 0.76466321103198376, -0.076259233241550761}};
        case kBandPass:     return {{0.0, 0.0, 0.0}, {0.024300802234945677, -0.53937439794513853, 0.046446039165659196}, {-2.8273909696263715, 2.3474733298238082, 0.0045529523571075023}};
        case kTiltShelf:    return {{-1.2193788539055106, -3.8750499904904205, -2.1891331867257997}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
        case kFlatTilt:     return {{-0.66914403503742892, -4.36605729157922, 0.0}, {0.0, 0.0, 0.0}, {0.0, 0.0, 0.0}};
        case kAllPass:      return {{1.1713013999838389, 0.060800690653538547, 0.0}, {4.737888576062832, 0.4274332515823735, -0.018528560426061443}, {-3.4136709781572372, -0.11465693941434971, 0.043918953963152596}};
#if ZL_ENABLE_FILTER_SCALED_PASS
        case kScaledLowPass:  return profile(kLowPass);
        case kScaledHighPass: return profile(kHighPass);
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
