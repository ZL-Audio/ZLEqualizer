// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#ifndef ZL_ENABLE_FILTER_SCALED_PASS
#define ZL_ENABLE_FILTER_SCALED_PASS 1
#endif

namespace zldsp::filter {
    inline constexpr double kDbToExp2 = 0.16609640474436813;
    inline constexpr double kDbToExp2Sqrt = kDbToExp2 * 0.5;

    enum FilterType {
        kPeak, kLowShelf, kLowPass, kHighShelf, kHighPass,
        kNotch, kBandPass, kTiltShelf, kFlatTilt, kAllPass, kFlatGain,
#if ZL_ENABLE_FILTER_SCALED_PASS
        kScaledLowPass, kScaledHighPass
#endif
    };
}
