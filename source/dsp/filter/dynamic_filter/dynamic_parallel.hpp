// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <cassert>

#include "../../vector/vector.hpp"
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

        /**
         * process a non-parallel band in series on main_buffer
         * @param main_buffer
         * @param side_buffer
         * @param num_samples
         */
        template <bool bypass = false, bool dynamic_on = false, bool dynamic_bypass = false>
        void processDynamic(std::span<FloatType*> main_buffer, std::span<FloatType*> side_buffer,
                            const size_t num_samples) {
            assert(!this->filter_.getShouldBeParallel());
            DynamicBase<Parallel<FloatType, kFilterSize>, FloatType>::template process<
                bypass, dynamic_on, dynamic_bypass>(main_buffer, side_buffer, num_samples);
        }

        /**
         * process a parallel wet band reading from dry_buffer, filtering in wet_scratch,
         * and accumulating the wet output into accum_buffer
         * @param dry_buffer read-only dry input channels
         * @param accum_buffer output channels accumulated with dry + wet bands
         * @param wet_scratch shared scratch channels (at least dry_buffer.size() channels)
         * @param side_buffer sidechain input channels
         * @param num_samples number of samples to process
         */
        template <bool bypass = false, bool dynamic_on = false, bool dynamic_bypass = false>
        void processParallel(std::span<FloatType*> dry_buffer,
                             std::span<FloatType*> accum_buffer,
                             std::span<FloatType*> wet_scratch,
                             std::span<FloatType*> side_buffer,
                             const size_t num_samples) {
            assert(this->filter_.getShouldBeParallel());
            assert(accum_buffer.size() == dry_buffer.size());
            assert(wet_scratch.size() >= dry_buffer.size());
            const auto wet_channels = wet_scratch.first(dry_buffer.size());
            if constexpr (dynamic_on) {
                this->template prepareDynamicCoeffs<dynamic_bypass>();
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
                        // advance state over dry_buffer while bypassed
                        if constexpr (!dynamic_bypass) {
                            this->filter_.updateGainLinear(side_p[num_samples - 1]);
                        }
                        this->filter_.template process<true>(dry_buffer, num_samples);
                    } else if constexpr (dynamic_bypass) {
                        for (size_t chan = 0; chan < dry_buffer.size(); ++chan) {
                            zldsp::vector::copy(wet_channels[chan], dry_buffer[chan], num_samples);
                        }
                        this->filter_.template process<false>(wet_channels, num_samples);
                        for (size_t chan = 0; chan < accum_buffer.size(); ++chan) {
                            zldsp::vector::add(accum_buffer[chan], wet_channels[chan], num_samples);
                        }
                    } else {
                        // wet filter is gain-independent: run fixed block once, then scale by (g[i] - 1) and accumulate
                        for (size_t chan = 0; chan < dry_buffer.size(); ++chan) {
                            zldsp::vector::copy(wet_channels[chan], dry_buffer[chan], num_samples);
                        }
                        this->filter_.processWetUnscaled(wet_channels, num_samples);
                        for (size_t chan = 0; chan < accum_buffer.size(); ++chan) {
                            auto* const accum = accum_buffer[chan];
                            const auto* const wet = wet_channels[chan];
                            for (size_t i = 0; i < num_samples; ++i) {
                                const double g_sqrt = static_cast<double>(side_p[i]);
                                accum[i] += static_cast<FloatType>(static_cast<double>(wet[i]) * (g_sqrt * g_sqrt - 1.0));
                            }
                        }
                        this->filter_.updateGainLinear(side_p[num_samples - 1]);
                    }
                }
            } else if (this->filter_.getFilterNum() > 0 && num_samples > 0) {
                if constexpr (bypass) {
                    this->filter_.template process<true>(dry_buffer, num_samples);
                } else {
                    for (size_t chan = 0; chan < dry_buffer.size(); ++chan) {
                        zldsp::vector::copy(wet_channels[chan], dry_buffer[chan], num_samples);
                    }
                    this->filter_.template process<false>(wet_channels, num_samples);
                    for (size_t chan = 0; chan < accum_buffer.size(); ++chan) {
                        zldsp::vector::add(accum_buffer[chan], wet_channels[chan], num_samples);
                    }
                }
            }
        }

        [[nodiscard]] bool getShouldBeParallel() const {
            return this->filter_.getShouldBeParallel();
        }
    };
}
