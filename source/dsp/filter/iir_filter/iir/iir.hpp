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
#include <functional>
#include <type_traits>

#include "../../filter_design/filter_design.hpp"
#include "../../../chore/smoothed_value.hpp"

namespace zldsp::filter {
    /**
     * an IIR filter which processes audio on the real-time thread
     * @tparam kFilterSize the number of cascading filters
     */
    template <size_t kFilterSize, class Coeff>
    class IIR {
        static_assert(kFilterSize >= 1, "kFilterSize must hold at least one section.");

    public:
        // a two-bank peak uses one section per order; flat tilt sizes its cache by sample rate.
        static constexpr size_t kCacheCapacity = std::max(FilterDesign::maxRequiredCacheSize(kPeak, kFilterSize),
                                                          FilterDesign::kMaxFlatShelfCacheSize);

        IIR() = default;

        virtual ~IIR() = default;

        IIR(const IIR&) = default;

        IIR& operator=(const IIR&) = default;

        virtual void reset() = 0;

        virtual void prepare(double sample_rate, size_t num_channels, size_t max_num_samples) = 0;

        /**
         * prepare the filter and parameter smoothing
         * @param sample_rate a finite, positive sample rate in Hz
         */
        void prepareSampleRate(const double sample_rate) {
            dyn_cache_dirty_ = dyn_cache_dirty_ || std::not_equal_to<double>{}(sample_rate_, sample_rate);
            sample_rate_ = sample_rate;
            c_freq_.prepare(sample_rate, 0.01);
            c_gain_.prepare(sample_rate, 0.001);
            c_q_.prepare(sample_rate, 0.001);
            c_freq_.setCurrentAndTarget(c_freq_.getTarget());
            updateCoeffs();
        }

        /**
         * apply filter parameters immediately
         */
        void forceUpdate(const FilterParameters& paras) {
            const bool layout_changed = paras.filter_type != c_filter_type_ || paras.order != c_order_;
            dyn_cache_dirty_ = dyn_cache_dirty_ || layout_changed;
            c_filter_type_ = paras.filter_type;
            c_order_ = paras.order;
            setFreq<true>(paras.freq);
            setGain<true>(paras.gain);
            setQ<true>(paras.q);
            updateCoeffs();
        }

        /**
         * update filter parameter targets
         */
        void updateParas(const FilterParameters& paras) {
            const bool layout_changed = (paras.filter_type != c_filter_type_ || paras.order != c_order_);
            if (layout_changed) {
                dyn_cache_dirty_ = true;
                c_filter_type_ = paras.filter_type;
                c_order_ = paras.order;
                updateCoeffs();
                reset();
            }
            setFreq(paras.freq);
            setGain(paras.gain);
            setQ(paras.q);
        }

        /**
         * set the frequency of the filter
         * @param freq
         */
        template <bool force = false>
        void setFreq(const double freq) {
            dyn_cache_dirty_ = dyn_cache_dirty_ || std::not_equal_to<double>{}(freq, c_freq_.getTarget());
            if constexpr (force) {
                c_freq_.setCurrentAndTarget(freq);
            } else {
                c_freq_.setTarget(freq);
            }
        }

        [[nodiscard]] double getFreq() const {
            return c_freq_.getTarget();
        }

        /**
         * set the gain of the filter
         * @param gain
         */
        template <bool force = false>
        void setGain(const double gain) {
            if constexpr (force) {
                c_gain_.setCurrentAndTarget(gain);
            } else {
                c_gain_.setTarget(gain);
            }
        }

        [[nodiscard]] double getGain() const {
            return c_gain_.getTarget();
        }

        /**
         * set the Q value of the filter
         * @param q
         */
        template <bool force = false>
        void setQ(const double q) {
            dyn_cache_dirty_ = dyn_cache_dirty_ || std::not_equal_to<double>{}(q, c_q_.getTarget());
            if constexpr (force) {
                c_q_.setCurrentAndTarget(q);
            } else {
                c_q_.setTarget(q);
            }
        }

        [[nodiscard]] double getQ() const {
            return c_q_.getTarget();
        }

        [[nodiscard]] bool isSmoothing() const {
            return c_freq_.isSmoothing() || c_gain_.isSmoothing() || c_q_.isSmoothing();
        }

        void advanceSmoothing() {
            c_freq_.getNext();
            c_gain_.getNext();
            c_q_.getNext();
        }

        [[nodiscard]] bool isFreqQSmoothing() const {
            return this->c_freq_.isSmoothing() || this->c_q_.isSmoothing();
        }

        void skipSmooth() {
            c_freq_.setCurrentAndTarget(c_freq_.getTarget());
            c_gain_.setCurrentAndTarget(c_gain_.getTarget());
            c_q_.setCurrentAndTarget(c_q_.getTarget());
        }

        /**
         * set the filter type
         * @param filter_type
         */
        void setFilterType(const FilterType filter_type) {
            if (c_filter_type_ == filter_type) { return; }
            c_filter_type_ = filter_type;
            dyn_cache_dirty_ = true;
        }

        [[nodiscard]] FilterType getFilterType() const {
            return c_filter_type_;
        }

        /**
         * set the filter order
         * @param order
         */
        void setOrder(const size_t order) {
            if (c_order_ == order) { return; }
            c_order_ = order;
            dyn_cache_dirty_ = true;
        }

        [[nodiscard]] size_t getOrder() const {
            return c_order_;
        }

        /**
         * update filter coefficients
         */
        virtual void updateCoeffs() = 0;

        /**
         * call once before using cached coefficients in updateGainLinear or processGainLinearChunks
         */
        void ensureDynCache() {
            if (dyn_cache_dirty_) {
                FilterDesign::updateCache<Coeff>(c_filter_type_, c_order_, getFreq(), sample_rate_,
                                                 getQ(), cache_.data());
                dyn_cache_dirty_ = false;
            }
        }

        [[nodiscard]] size_t getFilterNum() const {
            return current_filter_num_;
        }

        std::array<std::array<double, 5>, kFilterSize>& getCoeff() {
            return coeffs_;
        }

    protected:
        size_t getProcessingOrder() const {
            return c_filter_type_ == kFlatTilt || c_filter_type_ == kFlatGain ? 0 : c_order_;
        }

        void designCoeffs() {
            current_filter_num_ = FilterDesign::updateCoeffs<Coeff>(
                c_filter_type_, c_order_, c_freq_.getCurrent(), sample_rate_,
                c_gain_.getCurrent(), c_q_.getCurrent(), coeffs_);
        }

        std::array<std::array<double, 5>, kFilterSize> coeffs_{};
        size_t current_filter_num_{1};
        zldsp::chore::SmoothedValue<double, zldsp::chore::kLin> c_gain_{0.0};
        zldsp::chore::SmoothedValue<double, zldsp::chore::kMul> c_q_{0.707};
        zldsp::chore::SmoothedValue<double, zldsp::chore::kFixMul> c_freq_{1000.0};
        size_t c_order_{2};
        FilterType c_filter_type_{FilterType::kPeak};
        std::array<double, kCacheCapacity> cache_{};
        bool dyn_cache_dirty_{true};

        double sample_rate_{48000.0};
    };
}
