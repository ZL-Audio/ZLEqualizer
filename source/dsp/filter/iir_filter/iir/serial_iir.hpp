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
#include <span>
#include <vector>

#include "iir.hpp"
#include "iir_processor.hpp"
#if ZL_ENABLE_FILTER_SCALED_PASS
#include "../../scaled_pass/state.hpp"
#endif

namespace zldsp::filter {
    /**
     * shared serial cascade realization for TDF (IvantsovCoeff) and SVF (IvantsovSVFCoeff),
     * maintaining double-precision section states for both float and double audio buffers
     */
    template <typename FloatType, size_t kFilterSize, class Coeff>
    class SerialIIR : public IIR<kFilterSize, Coeff> {
        using Processor = IIRProcessor<kFilterSize, Coeff>;

    public:
        SerialIIR() = default;

        void reset() override {
#if ZL_ENABLE_FILTER_SCALED_PASS
            scaled_state_.reset();
#endif
            std::ranges::fill(s1s_, 0.0);
            std::ranges::fill(s2s_, 0.0);
        }

        void prepare(const double sample_rate, const size_t num_channels, const size_t) override {
            IIR<kFilterSize, Coeff>::prepareSampleRate(sample_rate);
#if ZL_ENABLE_FILTER_SCALED_PASS
            scaled_state_.prepare(num_channels);
#endif
            s1s_.assign(num_channels * kFilterSize, 0.0);
            s2s_.assign(num_channels * kFilterSize, 0.0);
        }

        template <bool bypass = false>
        void process(std::span<FloatType*> buffer, const size_t num_samples) {
            if (this->current_filter_num_ == 0) {
                return;
            }
            const auto order = this->getProcessingOrder();
            if (this->isSmoothing()) {
                if (order == 2) {
                    processSerial<2, bypass, true>(buffer, num_samples);
                } else if (order == 1) {
                    processSerial<1, bypass, true>(buffer, num_samples);
                } else {
                    processSerial<0, bypass, true>(buffer, num_samples);
                }
            } else {
                if (order == 2) {
                    processSerial<2, bypass, false>(buffer, num_samples);
                } else if (order == 1) {
                    processSerial<1, bypass, false>(buffer, num_samples);
                } else {
                    processSerial<0, bypass, false>(buffer, num_samples);
                }
            }
        }

        template <int order, bool bypass = false, bool smooth = false>
        void processSerial(std::span<FloatType*> buffer, const size_t num_samples) {
#if ZL_ENABLE_FILTER_SCALED_PASS
            if constexpr (order == 0 && !smooth) {
                if (isScaledPass(this->c_filter_type_)) {
                    if (num_samples > 0 && !buffer.empty()) {
                        scaled_state_.template processBlock<bypass>(
                            this->getScaledProcessingCoefficients(), buffer, num_samples);
                    }
                    return;
                }
            }
#endif
            if constexpr (order == 2 && !smooth) {
                if (this->getProcessingOrder() == 2 && this->current_filter_num_ == 1
                    && Processor::template processSingle<bypass>(
                        this->coeffs_[0], s1s_.data(), s2s_.data(), buffer, num_samples)) { return; }
            }
            for (size_t i = 0; i < num_samples; ++i) {
                if constexpr (smooth) {
                    this->advanceSmoothing();
                    updateCoeffs();
                }
                for (size_t channel = 0; channel < buffer.size(); ++channel) {
                    if constexpr (bypass) {
                        processSample<order>(channel, buffer[channel][i]);
                    } else {
                        buffer[channel][i] = processSample<order>(channel, buffer[channel][i]);
                    }
                }
            }
        }

        template <int order>
        FloatType processSample(const size_t channel, const FloatType input_sample) {
            double sample = static_cast<double>(input_sample);
#if ZL_ENABLE_FILTER_SCALED_PASS
            if (isScaledPass(this->c_filter_type_)) {
                return static_cast<FloatType>(scaled_state_.process(this->getScaledProcessingCoefficients(),
                                                                    channel, sample));
            }
#endif
            const size_t channel_offset = channel * kFilterSize;
            if constexpr (order == 1) {
                return static_cast<FloatType>(Processor::processFirstOrder(
                    sample, s1s_[channel_offset], this->coeffs_[0]));
            }
            if constexpr (order == 2) {
                return static_cast<FloatType>(Processor::processSecondOrder(
                    sample, s1s_[channel_offset], s2s_[channel_offset], this->coeffs_[0]));
            }
            if (this->c_filter_type_ == kFlatTilt) {
                for (size_t idx = 0; idx < this->current_filter_num_; ++idx) {
                    sample = Processor::processFirstOrder(sample, s1s_[channel_offset + idx], this->coeffs_[idx]);
                }
                return static_cast<FloatType>(sample);
            }
            for (size_t idx = 0; idx < this->current_filter_num_; ++idx) {
                sample = Processor::processSecondOrder(
                    sample, s1s_[channel_offset + idx], s2s_[channel_offset + idx], this->coeffs_[idx]);
            }
            return static_cast<FloatType>(sample);
        }

        void updateCoeffs() override {
            this->designCoeffs();
        }

        void cacheDynPara() override {
            cacheDyn(this->c_filter_type_, this->c_order_, this->c_freq_.getTarget(),
                     this->sample_rate_, this->c_q_.getTarget());
        }

        void cacheDyn(const FilterType filterType, const size_t n,
                      const double f, const double fs, const double q0) {
            FilterDesign::updateCache<Coeff>(filterType, n, f, fs, q0, this->cache_.data());
            this->dyn_cache_dirty_ = false;
        }

        void updateGainLinear(const FloatType g_linear_sqrt) {
            FilterDesign::updateGainLinear<Coeff>(this->c_filter_type_, this->c_order_,
                                                  static_cast<double>(g_linear_sqrt),
                                                  this->cache_.data(), this->coeffs_);
        }

        size_t processGainLinearChunks(std::span<FloatType*> buffer, const FloatType* gains, const size_t num_samples) {
            return Processor::processGainLinearChunks(
                this->c_filter_type_, this->c_order_, this->current_filter_num_, this->cache_.data(), this->coeffs_,
                s1s_.data(), s2s_.data(), buffer, gains, num_samples);
        }

    protected:
#if ZL_ENABLE_FILTER_SCALED_PASS
        scaled_pass::State scaled_state_{};
#endif
        std::vector<double> s1s_{};
        std::vector<double> s2s_{};
    };
}
