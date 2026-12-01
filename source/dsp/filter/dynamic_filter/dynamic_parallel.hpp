// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include "../iir_filter/parallel/parallel.hpp"
#include "dynamic_base.hpp"

namespace zldsp::filter {
    /**
     * a dynamic parallel IIR filter which processes audio on the real-time thread
     * @tparam FloatType the float type of input audio buffer
     * @tparam kFilterSize the number of cascading filters
     */
    template <typename FloatType, size_t kFilterSize>
    class DynamicParallel final : public DynamicBase<Parallel<FloatType, kFilterSize>, FloatType> {
    public:
        explicit DynamicParallel(DynamicSideHandler<FloatType>& handler) :
            DynamicBase<Parallel<FloatType, kFilterSize>, FloatType>(handler) {
        }

        template <bool bypass = false>
        void processPre(std::span<FloatType*> main_buffer, const size_t num_samples) {
            if constexpr (!bypass) {
                if (this->filter_.getShouldBeParallel()) {
                    const auto parallel_buffer = this->filter_.getParallelBuffer();
                    for (size_t chan = 0; chan < main_buffer.size(); chan++) {
                        zldsp::vector::copy(parallel_buffer[chan], main_buffer[chan], num_samples);
                    }
                }
            }
        }

        /**
         * process the incoming audio buffer
         * @param main_buffer
         * @param side_buffer
         * @param num_samples
         */
        template <bool bypass = false, bool dynamic_on = false, bool dynamic_bypass = false>
        void processDynamic(std::span<FloatType*> main_buffer, std::span<FloatType*> side_buffer,
                            const size_t num_samples) {
            if (this->filter_.getShouldBeParallel()) {
                if constexpr (dynamic_on) {
                    if constexpr (dynamic_bypass) {
                        this->filter_.template setGain<true>(this->handler_.getBaseGain());
                        this->filter_.updateCoeffs();
                    }
                    // make sure that freq, q, and dynamic cache are up to date
                    if (this->filter_.isFreqQSmoothing()) {
                        this->filter_.skipSmooth();
                        this->filter_.updateCoeffs();
                        this->filter_.cacheDynPara();
                    } else {
                        this->filter_.ensureDynCache();
                    }
                    // calculate sidechain envelope portion
                    this->handler_.process(side_buffer, num_samples);
                    switch (this->handler_.getFollower().getSState()) {
                    case zldsp::compressor::SState::kOff: {
                        this->handler_.template processToGainLinear<zldsp::compressor::SState::kOff>(
                            side_buffer[0], num_samples, 1);
                        break;
                    }
                    case zldsp::compressor::SState::kFull: {
                        this->handler_.template processToGainLinear<zldsp::compressor::SState::kFull>(
                            side_buffer[0], num_samples, 1);
                        break;
                    }
                    case zldsp::compressor::SState::kMix: {
                        this->handler_.template processToGainLinear<zldsp::compressor::SState::kMix>(
                            side_buffer[0], num_samples, 1);
                        break;
                    }
                    default: {
                        break;
                    }
                    }
                    if (this->filter_.getFilterNum() > 0 && num_samples > 0) {
                        const auto* side_p = side_buffer[0];
                        if constexpr (bypass) {
                            // advance state over live main_buffer while bypassed
                            if constexpr (!dynamic_bypass) {
                                this->filter_.updateGainLinear(side_p[num_samples - 1]);
                            }
                            this->filter_.template process<true>(main_buffer, num_samples);
                        } else if constexpr (dynamic_bypass) {
                            this->filter_.template process<false>(this->filter_.getParallelBuffer(), num_samples);
                        } else {
                            // wet filter is gain-independent: run fixed block once, then scale by (g[i] - 1)
                            const auto parallel_buffer = this->filter_.getParallelBuffer();
                            this->filter_.processWetUnscaled(parallel_buffer, num_samples);
                            for (size_t chan = 0; chan < parallel_buffer.size(); ++chan) {
                                auto* wet = parallel_buffer[chan];
                                for (size_t i = 0; i < num_samples; ++i) {
                                    const double g_sqrt = static_cast<double>(side_p[i]);
                                    wet[i] = static_cast<FloatType>(static_cast<double>(wet[i]) * (g_sqrt * g_sqrt - 1.0));
                                }
                            }
                            this->filter_.updateGainLinear(side_p[num_samples - 1]);
                        }
                    }
                } else {
                    if constexpr (bypass) {
                        this->filter_.template process<true>(main_buffer, num_samples);
                    } else {
                        this->filter_.template process<false>(this->filter_.getParallelBuffer(), num_samples);
                    }
                }
            } else {
                DynamicBase<Parallel<FloatType, kFilterSize>, FloatType>::template process<
                    bypass, dynamic_on, dynamic_bypass>(main_buffer, side_buffer, num_samples);
            }
        }

        /**
         * add the parallel buffer to the incoming audio buffer
         * @param main_buffer
         * @param num_samples
         */
        template <bool bypass = false>
        void processPost(std::span<FloatType*> main_buffer, const size_t num_samples) {
            this->filter_.template processPost<bypass>(main_buffer, num_samples);
        }

        [[nodiscard]] bool getShouldBeParallel() const {
            return this->filter_.getShouldBeParallel();
        }
    };
}
