// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <span>

#include "design.hpp"
#include "normalized.hpp"
#include "state.hpp"
#include "../../chore/smoothed_value.hpp"

#if ZL_ENABLE_FILTER_SCALED_PASS
namespace zldsp::filter {
    /**
     * a standalone scaled low/high-pass filter processing audio via normalized lattice sections
     * @tparam FloatType the float type of input audio buffer
     */
    template <typename FloatType>
    class ScaledPass final {
    public:
        ScaledPass() = default;

        void reset() {
            state_.reset();
        }

        void prepare(const double sample_rate, const size_t num_channels) {
            sample_rate_ = sample_rate;
            c_freq_.prepare(sample_rate, 0.01);
            c_q_.prepare(sample_rate, 0.001);
            c_scale_.prepare(sample_rate, 0.01);
            c_freq_.setCurrentAndTarget(c_freq_.getTarget());
            c_scale_.setCurrentAndTarget(c_scale_.getTarget());
            state_.prepare(num_channels);
            updateCoeffs();
        }

        /**
         * apply scaled-pass parameters immediately
         */
        void forceUpdate(const FilterParameters& paras) {
            const bool layout_changed = (paras.filter_type != c_filter_type_ || paras.order != c_order_);
            c_filter_type_ = paras.filter_type;
            c_order_ = paras.order;
            c_freq_.setCurrentAndTarget(paras.freq);
            c_q_.setCurrentAndTarget(paras.q);
            c_scale_.setCurrentAndTarget(c_scale_.getTarget());
            updateCoeffs();
            if (layout_changed) {
                reset();
            }
        }

        /**
         * update scaled-pass parameter targets
         */
        void updateParas(const FilterParameters& paras) {
            const bool layout_changed = (paras.filter_type != c_filter_type_ || paras.order != c_order_);
            if (layout_changed) {
                c_filter_type_ = paras.filter_type;
                c_order_ = paras.order;
                updateCoeffs();
                reset();
            }
            c_freq_.setTarget(paras.freq);
            c_q_.setTarget(paras.q);
        }

        /**
         * set the magnitude scale of the scaled low/high-pass filter
         * @param scale a finite magnitude scale in [0, 1]
         */
        template <bool force = false>
        void setScale(const double scale) {
            if constexpr (force) {
                c_scale_.setCurrentAndTarget(scale);
            } else {
                c_scale_.setTarget(scale);
                if (!c_scale_.isSmoothing()) {
                    c_scale_.setCurrentAndTarget(scale);
                    updateCoeffs();
                }
            }
        }

        [[nodiscard]] double getScale() const {
            return c_scale_.getTarget();
        }

        [[nodiscard]] bool isSmoothing() const {
            return c_freq_.isSmoothing() || c_q_.isSmoothing() || c_scale_.isSmoothing();
        }

        template <bool bypass = false>
        void process(std::span<FloatType*> buffer, const size_t num_samples) {
            if (current_filter_num_ == 0 || num_samples == 0 || buffer.empty()) {
                return;
            }
            if (!isSmoothing()) {
                state_.template processBlock<bypass>(getProcessingCoefficients(), buffer, num_samples);
                return;
            }
            for (size_t i = 0; i < num_samples; ++i) {
                advanceSmoothing();
                updateCoeffs();
                const auto& coeffs = getProcessingCoefficients();
                for (size_t channel = 0; channel < buffer.size(); ++channel) {
                    const auto output = state_.process(coeffs, channel, static_cast<double>(buffer[channel][i]));
                    if constexpr (!bypass) {
                        buffer[channel][i] = static_cast<FloatType>(output);
                    }
                }
            }
        }

        [[nodiscard]] const scaled_pass::Coefficients& getCoefficients() const {
            return design_.getCoefficients();
        }

    private:
        void advanceSmoothing() {
            c_freq_.getNext();
            c_q_.getNext();
            c_scale_.getNext();
            if (!c_scale_.isSmoothing()) {
                c_scale_.setCurrentAndTarget(c_scale_.getTarget());
            }
        }

        void updateCoeffs() {
            if (design_.update(c_filter_type_, c_order_, c_freq_.getCurrent(), sample_rate_,
                               c_q_.getCurrent(), c_scale_.getCurrent())) {
                processing_dirty_ = true;
            }
            current_filter_num_ = design_.getCoefficients().size();
        }

        const scaled_pass::NormalizedCoefficients& getProcessingCoefficients() {
            if (processing_dirty_) {
                processing_.update<false>(design_.getCoefficients());
                processing_dirty_ = false;
            }
            return processing_;
        }

        scaled_pass::Designer<IvantsovCoeff> design_{};
        scaled_pass::NormalizedCoefficients processing_{};
        bool processing_dirty_{true};
        scaled_pass::State state_{};

        size_t current_filter_num_{0};
        zldsp::chore::SmoothedValue<double, zldsp::chore::kMul> c_q_{0.707};
        zldsp::chore::SmoothedValue<double, zldsp::chore::kFixMul> c_freq_{1000.0};
        zldsp::chore::SmoothedValue<double, zldsp::chore::kLin> c_scale_{1.0};
        size_t c_order_{2};
        FilterType c_filter_type_{FilterType::kScaledLowPass};
        double sample_rate_{48000.0};
    };
}
#endif
