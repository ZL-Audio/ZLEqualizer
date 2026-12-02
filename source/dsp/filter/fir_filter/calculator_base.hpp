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
#include <cassert>

#include "../../vector/vector.hpp"
#include "../iir_filter/tdf/tdf.hpp"
#include "../ideal_filter/ideal.hpp"

namespace zldsp::filter {
    template <size_t kFilterNum, size_t kFilterSize>
    class CorrectionCalculator {
    public:
        static constexpr size_t kBandAlign = std::max<size_t>(
            hwy::HWY_NAMESPACE::MaxLanes(hwy::HWY_NAMESPACE::ScalableTag<float>{}),
            size_t{HWY_ALIGNMENT} / sizeof(float));

        CorrectionCalculator() = default;

        virtual ~CorrectionCalculator() = default;

        void prepare(const size_t num_bin) {
            num_bin_ = num_bin;
            band_stride_ = ((num_bin + kBandAlign - 1) / kBandAlign) * kBandAlign;

            w_prototype_.resize(num_bin);
            zldsp::filter::IdealBase<double>::calculateWs(w_prototype_);

            w_biquad_real_.resize(num_bin);
            w_biquad_imag_.resize(num_bin);
            zldsp::filter::TDFBase<double>::calculateWs(w_biquad_real_, w_biquad_imag_);

            proto_real_.resize(num_bin);
            proto_imag_.resize(num_bin);
            biquad_real_.resize(num_bin);
            biquad_imag_.resize(num_bin);

            correction_real_.resize(num_bin);
            if (num_bin > 0) {
                correction_real_[0] = 1.0;
            }
            correction_imag_.resize(num_bin);

            const size_t plane_size = kFilterNum * band_stride_;
            output_storage_.resize(2 * plane_size);
            std::fill_n(output_storage_.data(), plane_size, 1.f);
            std::fill_n(output_storage_.data() + plane_size, plane_size, 0.f);
        }

        /**
         * update the cached correction for a single band from a matching digital and prototype filter
         * call prepare before updating; the filter pair must have current coefficients for the same
         * parameters and sample rate.
         * @param band_idx filter index in [0, kFilterNum)
         * @param tdf the digital filter
         * @param ideal the matching prototype filter
         */
        void update(const size_t band_idx,
                    TDF<float, kFilterSize>& tdf,
                    Ideal<float, kFilterSize>& ideal) {
            assert(band_idx < kFilterNum);
            assert(num_bin_ > 0);
            std::ranges::fill(correction_real_, 1.0);
            std::ranges::fill(correction_imag_, 0.0);
            const auto filter_num = ideal.getFilterNum();
            for (size_t idx = 0; idx < filter_num; ++idx) {
                if (ideal.usesFirstOrderSections()) {
                    const auto& c = ideal.getCoeff()[idx];
                    IdealBase<double>::updateResponse(std::array<double, 3>{c[0], c[2], c[3]},
                                                      w_prototype_, proto_real_, proto_imag_);
                } else {
                    IdealBase<double>::updateResponse(ideal.getCoeff()[idx], w_prototype_,
                                                      proto_real_, proto_imag_);
                }
                TDFBase<double>::updateResponse(tdf.getCoeff()[idx], w_biquad_real_, w_biquad_imag_,
                                                biquad_real_, biquad_imag_);
                updateCorrection();
            }
            storeOutput(band_idx);
        }

#if ZL_ENABLE_FILTER_SCALED_PASS
        /**
         * update the cached correction for a single scaled low/high-pass band from matching
         * digital and prototype scaled-pass coefficients
         * @param band_idx filter index in [0, kFilterNum)
         * @param digital the digital scaled-pass coefficients
         * @param proto the matching prototype scaled-pass coefficients
         */
        void updateScaledPass(const size_t band_idx,
                              const scaled_pass::Coefficients& digital,
                              const scaled_pass::Coefficients& proto) {
            assert(band_idx < kFilterNum);
            assert(num_bin_ > 0);
            std::ranges::fill(correction_real_, 1.0);
            std::ranges::fill(correction_imag_, 0.0);
            const auto group_count = std::max(proto.group_count, digital.group_count);
            for (size_t group = 0; group < group_count; ++group) {
                std::ranges::fill(proto_real_, 1.0);
                std::ranges::fill(proto_imag_, 0.0);
                std::ranges::fill(biquad_real_, 1.0);
                std::ranges::fill(biquad_imag_, 0.0);
                for (size_t idx = 0; idx < proto.first_count; ++idx) {
                    if (proto.first_groups[idx] != group) { continue; }
                    IdealBase<double>::template updateResponse<false>(proto.first[idx], w_prototype_,
                                                                      proto_real_, proto_imag_);
                }
                for (size_t idx = 0; idx < digital.first_count; ++idx) {
                    if (digital.first_groups[idx] != group) { continue; }
                    TDFBase<double>::template updateResponse<false>(digital.first[idx], w_biquad_real_,
                                                                    w_biquad_imag_, biquad_real_, biquad_imag_);
                }
                for (size_t idx = 0; idx < proto.second_count; ++idx) {
                    if (proto.second_groups[idx] != group) { continue; }
                    IdealBase<double>::template updateResponse<false>(proto.second[idx], w_prototype_,
                                                                      proto_real_, proto_imag_);
                }
                for (size_t idx = 0; idx < digital.second_count; ++idx) {
                    if (digital.second_groups[idx] != group) { continue; }
                    TDFBase<double>::template updateResponse<false>(digital.second[idx], w_biquad_real_,
                                                                    w_biquad_imag_, biquad_real_, biquad_imag_);
                }
                updateCorrection();
            }
            storeOutput(band_idx);
        }
#endif

        [[nodiscard]] std::span<const float> getCorrectionsReal() const {
            return {output_storage_.data(), kFilterNum * band_stride_};
        }

        [[nodiscard]] std::span<const float> getCorrectionsImag() const {
            const size_t plane_size = kFilterNum * band_stride_;
            return {output_storage_.data() + plane_size, plane_size};
        }

        [[nodiscard]] size_t getBandStride() const {
            return band_stride_;
        }

        [[nodiscard]] size_t getNumBin() const {
            return num_bin_;
        }

    protected:
        static constexpr double kMinMagnitude = 1e-8, kMaxMagnitude = 1e8;
        static constexpr double kMinMagSqr = 1e-16, kMaxMagSqr = 1e16;
        size_t num_bin_{0};
        size_t band_stride_{0};

        vector::aligned_vector<double> w_prototype_;
        vector::aligned_vector<double> w_biquad_real_, w_biquad_imag_;

        vector::aligned_vector<double> proto_real_, proto_imag_;
        vector::aligned_vector<double> biquad_real_, biquad_imag_;

        vector::aligned_vector<double> correction_real_{};
        vector::aligned_vector<double> correction_imag_{};

        vector::aligned_vector<float> output_storage_{};

        float* getBandReal(const size_t band_idx) {
            return output_storage_.data() + band_idx * band_stride_;
        }

        float* getBandImag(const size_t band_idx) {
            return output_storage_.data() + (kFilterNum + band_idx) * band_stride_;
        }

        void storeOutput(const size_t band_idx) {
            float* const out_real = getBandReal(band_idx);
            float* const out_imag = getBandImag(band_idx);
            for (size_t bin = 0; bin < num_bin_; ++bin) {
                out_real[bin] = static_cast<float>(correction_real_[bin]);
                out_imag[bin] = static_cast<float>(correction_imag_[bin]);
            }
        }

        virtual void updateCorrection() = 0;
    };
}
