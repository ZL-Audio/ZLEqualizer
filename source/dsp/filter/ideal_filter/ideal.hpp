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
#include <type_traits>
#include "ideal_base.hpp"
#include "coeff/ideal_coeff.hpp"
#include "../filter_design/filter_design.hpp"
#if ZL_ENABLE_FILTER_SCALED_PASS
#include "../scaled_pass/design.hpp"
#endif
#include "../../chore/decibels.hpp"

namespace zldsp::filter {
    namespace detail {
        template <bool kEnableScaledPass>
        struct IdealScaledPassStorage {};

#if ZL_ENABLE_FILTER_SCALED_PASS
        template <>
        struct IdealScaledPassStorage<true> {
            scaled_pass::Designer<IdealCoeff> scaled_design_{};
            double c_scale_{1.0};
        };
#endif
    }

    /**
     * an ideal prototype filter which holds coeffs for calculating responses
     * @tparam FloatType the float type of input audio buffer
     * @tparam kFilterSize the number of cascading filters
     * @tparam kEnableScaledPass whether scaled low/high-pass design storage is included
     */
    template <typename FloatType, size_t kFilterSize, bool kEnableScaledPass = true>
    class Ideal : private detail::IdealScaledPassStorage<
#if ZL_ENABLE_FILTER_SCALED_PASS
                      kEnableScaledPass
#else
                      false
#endif
                  > {
        static constexpr bool kUseScaledPass =
#if ZL_ENABLE_FILTER_SCALED_PASS
            kEnableScaledPass;
#else
            false;
#endif

    public:
        Ideal() = default;

        /**
         * set the sample rate used to calculate the prototype response
         * @param sample_rate a finite, positive sample rate in Hz
         */
        void prepare(const double sample_rate) {
            sample_rate_ = sample_rate;
        }

        void forceUpdate(const FilterParameters& paras) {
            c_filter_type_ = paras.filter_type;
            c_order_ = paras.order;
            c_freq_ = paras.freq;
            c_gain_ = paras.gain;
            c_q_ = paras.q;
            updateCoeffs();
        }

#if ZL_ENABLE_FILTER_SCALED_PASS
        /**
         * set the magnitude scale of a scaled low/high-pass filter
         * @param scale a finite magnitude scale in [0, 1]
         */
        void setScale(const double scale) requires (kUseScaledPass) {
            this->c_scale_ = scale;
        }

        [[nodiscard]] double getScale() const requires (kUseScaledPass) { return this->c_scale_; }

        [[nodiscard]] const scaled_pass::Coefficients& getScaledCoefficients() const requires (kUseScaledPass) {
            return this->scaled_design_.getCoefficients();
        }
#endif
        void setFreq(const double freq) {
            c_freq_ = freq;
        }

        [[nodiscard]] double getFreq() const {
            return c_freq_;
        }

        void setGain(const double gain) {
            c_gain_ = gain;
        }

        [[nodiscard]] double getGain() const {
            return c_gain_;
        }

        void setQ(const double q) {
            c_q_ = q;
        }

        [[nodiscard]] double getQ() const {
            return c_q_;
        }

        void setFilterType(const FilterType filter_type) {
            c_filter_type_ = filter_type;
        }

        [[nodiscard]] FilterType getFilterType() const {
            return c_filter_type_;
        }

        void setOrder(const size_t order) {
            c_order_ = order;
        }

        [[nodiscard]] size_t getOrder() const {
            return c_order_;
        }

        void updateCoeffs() {
#if ZL_ENABLE_FILTER_SCALED_PASS
            if constexpr (kUseScaledPass) {
                if (isScaledPass(c_filter_type_)) {
                    this->scaled_design_.update(c_filter_type_, c_order_, c_freq_, sample_rate_, c_q_, this->c_scale_);
                    current_filter_num_ = this->scaled_design_.getCoefficients().size();
                    return;
                }
            }
#endif
            current_filter_num_ = FilterDesign::updateCoeffs<IdealCoeff>(
                c_filter_type_, c_order_, c_freq_, sample_rate_, c_gain_, c_q_, coeffs_);
        }

        bool usesFirstOrderSections() const {
            return c_filter_type_ == kFlatTilt || (c_order_ == 1 && c_filter_type_ != kFlatGain);
        }

        FloatType getCenterMagnitudeSquare(FloatType w) const {
            std::array<FloatType, 1> ws = {w};
            std::array<FloatType, 1> gains;
            updateMagnitudeSquare(ws, gains);
            return gains[0];
        }

        void updateMagnitudeSquare(std::span<FloatType> ws, std::span<FloatType> gains) const {
#if ZL_ENABLE_FILTER_SCALED_PASS
            if constexpr (kUseScaledPass) {
                if (isScaledPass(c_filter_type_)) {
                    for (size_t i = 0; i < ws.size(); ++i) {
                        gains[i] = static_cast<FloatType>(scaled_pass::getIdealMagnitudeSquare(
                            this->scaled_design_.getCoefficients(), static_cast<double>(ws[i])));
                    }
                    std::ranges::fill(gains.subspan(ws.size()), FloatType{1});
                    return;
                }
            }
#endif
            if (current_filter_num_ == 0 || usesFirstOrderSections()) {
                std::ranges::fill(gains, FloatType{1});
                for (size_t i = 0; i < current_filter_num_; ++i) {
                    const auto& c = coeffs_[i];
                    IdealBase<FloatType>::template updateMagnitudeSquare<false>(
                        std::array<double, 3>{c[0], c[2], c[3]}, ws, gains);
                }
                return;
            }
            std::ranges::fill(gains.subspan(ws.size()), FloatType{1});
            IdealBase<FloatType>::updateMagnitudeSquare(coeffs_.front(), ws, gains);
            for (size_t i = 1; i < current_filter_num_; ++i) {
                IdealBase<FloatType>::template updateMagnitudeSquare<false>(coeffs_[i], ws, gains);
            }
        }

        [[nodiscard]] size_t getFilterNum() const {
            return current_filter_num_;
        }

        std::array<std::array<double, 5>, kFilterSize>& getCoeff() {
            return coeffs_;
        }

        [[nodiscard]] FilterParameters getParas() const {
            return FilterParameters{getFilterType(), getOrder(), getFreq(), getGain(), getQ()};
        }

    protected:
        std::array<std::array<double, 5>, kFilterSize> coeffs_{};
        size_t current_filter_num_{1};
        double c_gain_{0.0}, c_q_{0.707}, c_freq_{1000.0};
        size_t c_order_{2};
        FilterType c_filter_type_{FilterType::kPeak};

        double sample_rate_{48000.0};

    };
}
