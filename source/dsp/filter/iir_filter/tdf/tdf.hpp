// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include "tdf_base.hpp"
#include "../iir/serial_iir.hpp"
#include "../coeff/ivantsov_coeff.hpp"

namespace zldsp::filter {
    /**
     * a transposed direct-form II IIR filter processing audio on the real-time thread
     * @tparam FloatType the float type of input audio buffer
     * @tparam kFilterSize the number of cascading filters
     */
    template <typename FloatType, size_t kFilterSize>
    class TDF final : public SerialIIR<FloatType, kFilterSize, IvantsovCoeff> {
    public:
        TDF() = default;

        template <int order, bool bypass = false, bool smooth = false>
        void processTDF(std::span<FloatType*> buffer, const size_t num_samples) {
            this->template processSerial<order, bypass, smooth>(buffer, num_samples);
        }
    };
}
