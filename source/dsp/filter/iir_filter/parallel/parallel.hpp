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

#include "../../../vector/vector.hpp"
#include "../iir/iir.hpp"
#include "../iir/iir_processor.hpp"
#if ZL_ENABLE_FILTER_SCALED_PASS
#include "../../scaled_pass/state.hpp"
#endif
#include "../tdf/tdf_base.hpp"
#include "../coeff/ivantsov_coeff.hpp"

namespace zldsp::filter {
    /**
     * a parallel wet/dry IIR filter processing audio on the real-time thread
     * @tparam FloatType the float type of input audio buffer
     * @tparam kFilterSize the number of cascading filters
     */
    template <typename FloatType, size_t kFilterSize>
    class Parallel final : public IIR<kFilterSize, IvantsovCoeff> {
        using Processor = IIRProcessor<kFilterSize, IvantsovCoeff>;

    public:
        Parallel() = default;

        void reset() override {
#if ZL_ENABLE_FILTER_SCALED_PASS
            scaled_state_.reset();
#endif
            std::ranges::fill(s1s_, 0.0);
            std::ranges::fill(s2s_, 0.0);
        }

        void prepare(const double sample_rate, const size_t num_channels, const size_t max_num_samples) override {
            IIR<kFilterSize, IvantsovCoeff>::prepareSampleRate(sample_rate);
#if ZL_ENABLE_FILTER_SCALED_PASS
            scaled_state_.prepare(num_channels);
#endif
            s1s_.assign(num_channels * kFilterSize, 0.0);
            s2s_.assign(num_channels * kFilterSize, 0.0);
            parallel_buffers_.resize(num_channels);
            parallel_buffers_pointers_.resize(num_channels);
            for (size_t i = 0; i < num_channels; ++i) {
                parallel_buffers_[i].resize(max_num_samples);
                parallel_buffers_pointers_[i] = parallel_buffers_[i].data();
            }
        }

        template <bool bypass = false>
        void process(std::span<FloatType*> buffer, const size_t num_samples) {
            if (this->current_filter_num_ == 0) {
                return;
            }
            const auto order = this->getProcessingOrder();
            if (this->isSmoothing()) {
                if (should_be_parallel_) {
                    dispatchOrder<bypass, true, true>(order, buffer, num_samples);
                } else {
                    dispatchOrder<bypass, true, false>(order, buffer, num_samples);
                }
            } else {
                if (should_be_parallel_) {
                    dispatchOrder<bypass, false, true>(order, buffer, num_samples);
                } else {
                    dispatchOrder<bypass, false, false>(order, buffer, num_samples);
                }
            }
        }

        /**
         * process the fixed-coefficient parallel wet path without applying static parallel_multiplier_,
         * allowing DynamicParallel to apply per-sample wet gains in a separate contiguous pass
         */
        void processWetUnscaled(std::span<FloatType*> buffer, const size_t num_samples) {
            if (this->current_filter_num_ == 0) { return; }
            dispatchOrder<false, false, false>(this->getProcessingOrder(), buffer, num_samples);
        }

        template <int order, bool bypass = false, bool smooth = false, bool is_parallel = false>
        void processParallel(std::span<FloatType*> buffer, const size_t num_samples) {
#if ZL_ENABLE_FILTER_SCALED_PASS
            if constexpr (order == 0 && !smooth && !is_parallel) {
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
                    && Processor::template processSingle<bypass, is_parallel>(
                        this->coeffs_[0], s1s_.data(), s2s_.data(), buffer, num_samples, parallel_multiplier_)) {
                    return;
                }
            }
            for (size_t i = 0; i < num_samples; ++i) {
                if constexpr (smooth) {
                    this->advanceSmoothing();
                    updateCoeffs();
                }
                for (size_t channel = 0; channel < buffer.size(); ++channel) {
                    const auto out = processSampleDouble<order>(channel, static_cast<double>(buffer[channel][i]));
                    if constexpr (!bypass) {
                        if constexpr (is_parallel) {
                            buffer[channel][i] = static_cast<FloatType>(out * parallel_multiplier_);
                        } else {
                            buffer[channel][i] = static_cast<FloatType>(out);
                        }
                    }
                }
            }
        }

        template <int order>
        FloatType processSample(const size_t channel, const FloatType sample) {
            return static_cast<FloatType>(processSampleDouble<order>(channel, static_cast<double>(sample)));
        }

        template <bool bypass = false>
        void processPost(std::span<FloatType*> buffer, const size_t num_samples) {
            if constexpr (!bypass) {
                if (should_be_parallel_) {
                    for (size_t i = 0; i < buffer.size(); ++i) {
                        vector::add(buffer[i], parallel_buffers_pointers_[i], num_samples);
                    }
                }
            }
        }

        void updateCoeffs() override {
            const auto next_freq = this->c_freq_.getCurrent();
            const auto next_gain = this->c_gain_.getCurrent();
            const auto next_q = this->c_q_.getCurrent();
            if (this->c_filter_type_ == kPeak && this->c_order_ >= 2 && this->c_order_ <= 4) {
                should_be_parallel_ = true;
                // use complementary notch W(z) = 1 - H_Notch(z) so W(e^{jw0}) = 1
                this->current_filter_num_ = FilterDesign::updateParallelPeakCoeffs<IvantsovCoeff>(
                    this->c_order_, next_freq / this->sample_rate_, next_q, this->coeffs_);
                parallel_multiplier_ = std::exp2(next_gain * kDbToExp2) - 1.0;
            } else if (this->c_filter_type_ == kLowShelf && this->c_order_ >= 1 && this->c_order_ <= 2) {
                should_be_parallel_ = true;
                this->current_filter_num_ = FilterDesign::updateCoeffs<IvantsovCoeff>(
                    FilterType::kLowPass, this->c_order_,
                    next_freq, this->sample_rate_,
                    next_gain, next_q, this->coeffs_);
                parallel_multiplier_ = std::exp2(next_gain * kDbToExp2) - 1.0;
            } else if (this->c_filter_type_ == kHighShelf && this->c_order_ >= 1 && this->c_order_ <= 2) {
                should_be_parallel_ = true;
                this->current_filter_num_ = FilterDesign::updateCoeffs<IvantsovCoeff>(
                    FilterType::kHighPass, this->c_order_,
                    next_freq, this->sample_rate_,
                    next_gain, next_q, this->coeffs_);
                parallel_multiplier_ = std::exp2(next_gain * kDbToExp2) - 1.0;
            } else {
                should_be_parallel_ = false;
                this->designCoeffs();
            }
        }

        void cacheDynPara() override {
            cacheDyn(this->c_filter_type_, this->c_order_, this->c_freq_.getTarget(),
                     this->sample_rate_, this->c_q_.getTarget());
        }

        void cacheDyn(const FilterType filterType, const size_t n,
                      const double f, const double fs, const double q0) {
            FilterDesign::updateCache<IvantsovCoeff>(filterType, n, f, fs, q0, this->cache_.data());
            this->dyn_cache_dirty_ = false;
        }

        void updateGainLinear(const FloatType g_linear_sqrt) {
            const double g = static_cast<double>(g_linear_sqrt);
            if (should_be_parallel_) {
                parallel_multiplier_ = g * g - 1.0;
            } else {
                FilterDesign::updateGainLinear<IvantsovCoeff>(this->c_filter_type_, this->c_order_,
                                                              g, this->cache_.data(), this->coeffs_);
            }
        }

        [[nodiscard]] bool getShouldBeParallel() const {
            return should_be_parallel_;
        }

        HWY_NOINLINE size_t processGainLinearChunks(std::span<FloatType*> buffer, const FloatType* gains,
                                                    const size_t num_samples) {
            if (should_be_parallel_) { return 0; }
            return Processor::processGainLinearChunks(
                this->c_filter_type_, this->c_order_, this->current_filter_num_, this->cache_.data(), this->coeffs_,
                s1s_.data(), s2s_.data(), buffer, gains, num_samples);
        }

        std::span<FloatType*> getParallelBuffer() {
            return parallel_buffers_pointers_;
        }

        FloatType getMultiplier() const {
            return static_cast<FloatType>(parallel_multiplier_);
        }

    private:
        template <bool bypass, bool smooth, bool is_parallel>
        void dispatchOrder(const size_t order, std::span<FloatType*> buffer, const size_t num_samples) {
            if (order == 2) {
                processParallel<2, bypass, smooth, is_parallel>(buffer, num_samples);
            } else if (order == 1) {
                processParallel<1, bypass, smooth, is_parallel>(buffer, num_samples);
            } else {
                processParallel<0, bypass, smooth, is_parallel>(buffer, num_samples);
            }
        }

        template <int order>
        double processSampleDouble(const size_t channel, double sample) {
#if ZL_ENABLE_FILTER_SCALED_PASS
            if (isScaledPass(this->c_filter_type_)) {
                return scaled_state_.process(this->getScaledProcessingCoefficients(), channel, sample);
            }
#endif
            const size_t channel_offset = channel * kFilterSize;
            if constexpr (order == 1) {
                return Processor::processFirstOrder(sample, s1s_[channel_offset], this->coeffs_[0]);
            }
            if constexpr (order == 2) {
                return Processor::processSecondOrder(
                    sample, s1s_[channel_offset], s2s_[channel_offset], this->coeffs_[0]);
            }
            if (this->c_filter_type_ == kFlatTilt) {
                for (size_t idx = 0; idx < this->current_filter_num_; ++idx) {
                    sample = Processor::processFirstOrder(sample, s1s_[channel_offset + idx], this->coeffs_[idx]);
                }
                return sample;
            }
            for (size_t idx = 0; idx < this->current_filter_num_; ++idx) {
                sample = Processor::processSecondOrder(
                    sample, s1s_[channel_offset + idx], s2s_[channel_offset + idx], this->coeffs_[idx]);
            }
            return sample;
        }

#if ZL_ENABLE_FILTER_SCALED_PASS
        scaled_pass::State scaled_state_{};
#endif
        std::vector<double> s1s_{};
        std::vector<double> s2s_{};
        std::vector<std::vector<FloatType>> parallel_buffers_;
        std::vector<FloatType*> parallel_buffers_pointers_;
        bool should_be_parallel_ = false;
        double parallel_multiplier_{};
    };
}
