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
#include <span>
#include <type_traits>
#include "../iir_filter/coeff/ivantsov_common.hpp"
#include "../helpers.hpp"

namespace zldsp::filter::FilterDesign {
    // reference backends use the same analog primitive for every owning filter
    template <class Coeff, FilterType owner, class = void>
    struct Profiled { using Type = Coeff; };

    template <class Coeff, FilterType owner>
    struct Profiled<Coeff, owner, std::void_t<typename Coeff::template WithProfile<owner>>> {
        using Type = typename Coeff::template WithProfile<owner>;
    };

    static constexpr std::array<double, 11> flat_freq = {
        2.5, 10.0, 40.0, 160.0, 640.0, 2560.0, 10240.0, 40960.0, 163840.0, 655360.0, 2621440.0
    };

    static constexpr std::array<double, flat_freq.size()> inv_flat_freq_sqr = []() {
        std::array<double, flat_freq.size()> arr{};
        for (size_t i = 0; i < flat_freq.size(); ++i) {
            arr[i] = 1.0 / (flat_freq[i] * flat_freq[i]);
        }
        return arr;
    }();

    inline constexpr size_t kMaxFlatShelfSections = flat_freq.size();
    inline constexpr size_t kMaxFlatShelfCacheSize = 1 + 3 * kMaxFlatShelfSections;

    inline size_t getFlatShelfFilterCount(const double fs) {
        if (fs < 12500.0) { return 7; }
        if (fs < 50000.0) { return 8; }
        if (fs < 200000.0) { return 9; }
        if (fs < 800000.0) { return 10; }
        return flat_freq.size();
    }

    template <class RatioSquared>
    double flatShelfMakeup(const size_t count, const double gain, RatioSquared pivot_ratio_sq) {
        const double gain_sq = gain * gain;
        // divide once for the whole cascade, folding the reciprocal into the ratio
        double num = 1.0, den = 1.0;
        for (size_t i = 0; i < count; ++i) {
            const double ratio = pivot_ratio_sq(i);
            num *= gain_sq * ratio + gain;
            den *= ratio + gain;
        }
        if (std::isnormal(num) && std::isnormal(den)) { return std::sqrt(den / num); }

        // fall back to per-section ratios if an extreme pivot overflows or underflows either product
        double total_mag_sq = 1.0;
        for (size_t i = 0; i < count; ++i) {
            const double ratio = pivot_ratio_sq(i);
            total_mag_sq *= (gain_sq * ratio + gain) / (ratio + gain);
        }
        return 1.0 / std::sqrt(total_mag_sq);
    }

    // apply cascade pivot normalization to the last shelf
    template <class Coeff, class MakeShelf>
    size_t writeFlatShelves(const size_t count, const double makeup, MakeShelf make_shelf,
                            std::span<std::array<double, 5>> coeffs) {
        assert(count > 0 && coeffs.size() >= count);
        const size_t last = count - 1;
        for (size_t i = 0; i < last; ++i) {
            coeffs[i] = Coeff::pack1stOrder(make_shelf(i));
        }
        coeffs[last] = Coeff::pack1stOrder(make_shelf(last), makeup);
        return count;
    }

    template <class Coeff>
    size_t updateFlatShelfCoeffs(const double freq, const double fs, const double g_dB,
                                 std::span<std::array<double, 5>> coeffs) {
        using Shelf = typename Profiled<Coeff, kFlatTilt>::Type;
        const auto count = getFlatShelfFilterCount(fs);
        const double pivot_sq = freq * freq, inv_fs = 1.0 / fs;
        const double shelf_db = g_dB * 0.5;
        if constexpr (requires { Shelf::get1HighShelfWithGain(0.1, 1.0); }) {
            // hoist gain conversion once across makeup and all shelves
            const double shelf_gain_sqrt = std::exp2(shelf_db * kDbToExp2Sqrt);
            const double shelf_gain_linear = shelf_gain_sqrt * shelf_gain_sqrt;
            const double makeup = flatShelfMakeup(count, shelf_gain_linear,
                [=](size_t i) { return pivot_sq * inv_flat_freq_sqr[i]; });
            return writeFlatShelves<Coeff>(count, makeup,
                [=](size_t i) { return Shelf::get1HighShelfWithGain(flat_freq[i] * inv_fs, shelf_gain_sqrt); }, coeffs);
        } else {
            const double makeup = flatShelfMakeup(count, dbToGain(shelf_db),
                [=](size_t i) { return pivot_sq * inv_flat_freq_sqr[i]; });
            return writeFlatShelves<Coeff>(count, makeup,
                [=](size_t i) { return Shelf::get1HighShelf(flat_freq[i] * inv_fs, shelf_db); }, coeffs);
        }
    }

    template <class Coeff>
    inline void updateFlatShelfDynamicCache(const double f, const double fs, double* cache) {
        const size_t count = getFlatShelfFilterCount(fs);
        cache[0] = static_cast<double>(count);
        double* ratios = cache + 1;
        double* warps = ratios + count;
        const double pivot_sq = f * f, inv_fs = 1.0 / fs;
        constexpr auto flat_profile = ivantsov::profile(kFlatTilt);
        for (size_t i = 0; i < count; ++i) {
            ratios[i] = pivot_sq * inv_flat_freq_sqr[i];
        }
        for (size_t i = 0; i < count; ++i) {
            const auto w = flat_freq[i] * inv_fs;
            const auto warp = ivantsov::makeWarp(ivantsov::baseMapAt(w, false),
                                                 ivantsov::frequencyCoord(w), flat_profile.warp);
            warps[2 * i] = warp.r;
            warps[2 * i + 1] = warp.s;
        }
    }

    // single biquad uses supplied Q directly; higher orders distribute it across the bank
    template <class MakeSection>
    size_t writeBiquads(const size_t order, const double q, std::span<std::array<double, 5>> coeffs,
                        MakeSection make_section) {
        const size_t count = order / 2;
        assert(count > 0 && coeffs.size() >= count);
        if (order == 2) {
            coeffs[0] = make_section(q);
            return 1;
        }
        const PassQDistribution distribution(order, q);
        for (size_t i = 0; i < count; ++i) {
            coeffs[i] = make_section(distribution.get(i));
        }
        return count;
    }

    template <class Coeff, FilterType type>
    auto firstOrderSection(const double w0, const double db = 0.0) {
        if constexpr (type == kLowPass) { return Coeff::get1LowPass(w0); }
        else if constexpr (type == kHighPass) { return Coeff::get1HighPass(w0); }
        else if constexpr (type == kAllPass) { return Coeff::get1AllPass(w0); }
        else if constexpr (type == kLowShelf) { return Coeff::get1LowShelf(w0, db); }
        else if constexpr (type == kHighShelf) { return Coeff::get1HighShelf(w0, db); }
        else {
            static_assert(type == kTiltShelf);
            return Coeff::get1TiltShelf(w0, db);
        }
    }

    template <class Coeff, FilterType type>
    size_t updatePassCoeffs(const size_t n, const size_t start_idx,
                            const double w0, const double q0,
                            std::span<std::array<double, 5>> coeffs) {
        static_assert(type == kLowPass || type == kHighPass || type == kAllPass);
        if (n == 0) { return 0; }
        assert(start_idx < coeffs.size());
        if (n == 1) {
            coeffs[start_idx] = Coeff::pack1stOrder(firstOrderSection<Coeff, type>(w0));
            return 1;
        }
        if (n == 2) {
            if constexpr (type == kLowPass) { coeffs[start_idx] = Coeff::get2LowPass(w0, q0); }
            else if constexpr (type == kHighPass) { coeffs[start_idx] = Coeff::get2HighPass(w0, q0); }
            else { coeffs[start_idx] = Coeff::get2AllPass(w0, q0); }
            return 1;
        }
        const auto bank = coeffs.subspan(start_idx);
        if constexpr (requires { Coeff::template getPassBankContext<type>(w0, n); }) {
            const auto context = Coeff::template getPassBankContext<type>(w0, n);
            return writeBiquads(n, q0, bank, [&](double q) {
                return Coeff::template get2PassFromBank<type>(context, q);
            });
        } else {
            return writeBiquads(n, q0, bank, [w0](double q) {
                if constexpr (type == kLowPass) { return Coeff::get2LowPass(w0, q); }
                else if constexpr (type == kHighPass) { return Coeff::get2HighPass(w0, q); }
                else { return Coeff::get2AllPass(w0, q); }
            });
        }
    }

    template <class Coeff, FilterType type>
    size_t updateShelfCoeffs(const size_t n, const size_t start_idx,
                             const double w0, const double g_dB, const double q0,
                             std::span<std::array<double, 5>> coeffs) {
        static_assert(type == kLowShelf || type == kHighShelf || type == kTiltShelf);
        if (n == 0) { return 0; }
        assert(start_idx < coeffs.size());
        if (n == 1) {
            coeffs[start_idx] = Coeff::pack1stOrder(firstOrderSection<Coeff, type>(w0, g_dB));
            return 1;
        }
        const auto make_shelf = [](const auto&... args) {
            if constexpr (type == kLowShelf) { return Coeff::get2LowShelf(args...); }
            else if constexpr (type == kHighShelf) { return Coeff::get2HighShelf(args...); }
            else { return Coeff::get2TiltShelf(args...); }
        };
        if (n == 2) {
            coeffs[start_idx] = make_shelf(w0, g_dB, q0);
            return 1;
        }
        const double sec_db = g_dB / static_cast<double>(n / 2);
        if constexpr (requires { Coeff::template get2ShelfBankContext<type>(w0, sec_db, n); }) {
            const auto bank_ctx = Coeff::template get2ShelfBankContext<type>(w0, sec_db, n);
            return writeBiquads(n, q0, coeffs.subspan(start_idx), [&](double q) {
                return Coeff::template get2ShelfFromBank<type>(bank_ctx, q);
            });
        } else {
            const auto context = Coeff::get2ShelfContext(w0, sec_db);
            return writeBiquads(n, q0, coeffs.subspan(start_idx), [&](double q) { return make_shelf(context, q); });
        }
    }

    template <class Coeff, FilterType owner>
    inline void updateShelfDynamicCache(const size_t n, const double w0, const double q0, double* cache) {
        const size_t sections = n / 2;
        constexpr auto p = ivantsov::profile(owner);
        const auto warp = ivantsov::makeWarp(ivantsov::baseMapAt(w0, ivantsov::usesHighPassMap(owner)),
                                             ivantsov::frequencyCoord(w0), p.warp, ivantsov::orderCoord(n));
        cache[0] = warp.r;
        cache[1] = warp.s;
        if (sections == 0) { return; }
        const PassQDistribution distribution(n, q0);
        if constexpr (p.interior.empty() && p.nyquist.empty()) {
            const double rs = warp.r * warp.s;
            for (size_t i = 0; i < sections; ++i) {
                const auto q = distribution.get(i);
                const auto inv_q2 = 1.0 / (q * q);
                cache[2 + 2 * i] = warp.r * inv_q2;
                cache[3 + 2 * i] = rs * inv_q2;
            }
        } else {
            for (size_t i = 0; i < sections; ++i) {
                const auto q = distribution.get(i);
                const auto shape = ivantsov::shapeFromWarp(warp, p, q);
                const auto inv_q2 = 1.0 / (q * q);
                cache[2 + 2 * i] = shape.l * inv_q2;
                cache[3 + 2 * i] = shape.n * inv_q2;
            }
        }
    }

    inline double bandwidthQScale(const size_t n) {
        const size_t m = n / 2;
        if (m >= 1 && m < detail::kBandwidthQScale.size()) { return detail::kBandwidthQScale[m]; }
        const auto g = std::exp2((-6.0 * kDbToExp2) / static_cast<double>(n));
        return std::sqrt(1.0 - g * g) / g;
    }

    template <class Coeff>
    size_t updateBandPassCoeffs(const size_t n, const size_t start_idx,
                                const double w0, const double q0,
                                std::span<std::array<double, 5>> coeffs) {
        if (n < 2) { return 0; }
        const size_t count = n / 2;
        assert(start_idx + count <= coeffs.size());
        const auto q = q0 * bandwidthQScale(n);
        std::fill_n(coeffs.subspan(start_idx).begin(), count, Coeff::get2BandPass(w0, q));
        return count;
    }

    template <class Coeff>
    size_t updateParallelPeakCoeffs(const size_t n, const double w0, const double q0,
                                    std::span<std::array<double, 5>> coeffs) {
        if (n < 2) { return 0; }
        const size_t count = n / 2;
        assert(count <= coeffs.size());
        const auto q = q0 * bandwidthQScale(n);
        std::fill_n(coeffs.begin(), count, Coeff::get2ParallelPeakWet(w0, q));
        return count;
    }

    template <class Coeff>
    size_t updateNotchCoeffs(const size_t n, const size_t start_idx,
                             const double w0, const double q0,
                             std::span<std::array<double, 5>> coeffs) {
        if (n < 2) { return 0; }
        const size_t count = n / 2;
        assert(start_idx + count <= coeffs.size());
        const auto q = q0 / bandwidthQScale(n);
        std::fill_n(coeffs.subspan(start_idx).begin(), count, Coeff::get2Notch(w0, q));
        return count;
    }

    struct PeakBanks {
        // layout tags stored in the gain-automation cache
        enum Layout { gainOnly = 0, highShelf = 1, lowShelf = 2, twoLowShelves = 3 };
        Layout layout;
        double first{}, second{};
    };

    inline constexpr double kMinBandShelfHz = 0.05;
    // keep upper bank active through Nyquist across Q in [0.3, 8]
    inline constexpr double kMaxBandShelfNormalized = 16.0;

    inline PeakBanks getPeakBanks(const double f, const double fs, const double q) {
        const auto [low, high] = getBandwidth(f / fs, q);
        const bool has_low = (low * fs) > kMinBandShelfHz;
        const bool has_high = high < kMaxBandShelfNormalized;
        if (has_low) {
            if (has_high) { return {PeakBanks::twoLowShelves, low, high}; }
            return {PeakBanks::highShelf, low};
        }
        if (has_high) { return {PeakBanks::lowShelf, high}; }
        return {PeakBanks::gainOnly};
    }

    inline constexpr double kPeakShelfQ = std::numbers::sqrt2 / 2.0;

    // higher-order peaks use each shelf bank's own profile (kLowShelf / kHighShelf)
    template <class Coeff>
    size_t updateBandShelfCoeffs(const size_t n, const size_t start_idx,
                                 const double f, const double fs, const double g_dB, const double q0,
                                 std::span<std::array<double, 5>> coeffs) {
        if (n < 2) { return 0; }
        const auto banks = getPeakBanks(f, fs, q0);
        switch (banks.layout) {
        case PeakBanks::twoLowShelves: {
            assert(start_idx + n <= coeffs.size());
            const auto count = updateShelfCoeffs<Coeff, kLowShelf>(n, start_idx, banks.first, -g_dB, kPeakShelfQ, coeffs);
            return count + updateShelfCoeffs<Coeff, kLowShelf>(n, start_idx + count, banks.second, g_dB, kPeakShelfQ, coeffs);
        }
        case PeakBanks::highShelf:
            return updateShelfCoeffs<Coeff, kHighShelf>(n, start_idx, banks.first, g_dB, kPeakShelfQ, coeffs);
        case PeakBanks::lowShelf:
            return updateShelfCoeffs<Coeff, kLowShelf>(n, start_idx, banks.first, g_dB, kPeakShelfQ, coeffs);
        case PeakBanks::gainOnly:
            assert(start_idx < coeffs.size());
            coeffs[start_idx] = Coeff::getIdentity(std::exp2(g_dB * kDbToExp2));
            return 1;
        }
        return 0;
    }

    template <class Coeff>
    inline void updateBandShelfDynamicCache(const size_t n, const double f, const double fs,
                                            const double q0, double* cache) {
        if (n < 2) { return; }
        const auto banks = getPeakBanks(f, fs, q0);
        cache[0] = static_cast<double>(banks.layout);
        if (banks.layout == PeakBanks::highShelf) {
            updateShelfDynamicCache<Coeff, kHighShelf>(n, banks.first, kPeakShelfQ, cache + 1);
        } else if (banks.layout == PeakBanks::lowShelf) {
            updateShelfDynamicCache<Coeff, kLowShelf>(n, banks.first, kPeakShelfQ, cache + 1);
        } else if (banks.layout == PeakBanks::twoLowShelves) {
            const size_t bank_size = ivantsov::shelfBankCacheSize(n / 2);
            updateShelfDynamicCache<Coeff, kLowShelf>(n, banks.first, kPeakShelfQ, cache + 1);
            updateShelfDynamicCache<Coeff, kLowShelf>(n, banks.second, kPeakShelfQ, cache + 1 + bank_size);
        }
    }

    inline double shelfQ(const double q) { return std::sqrt(q * (0.5 * std::numbers::sqrt2)); }

    constexpr size_t maxRequiredCacheSize(const FilterType filterType, const size_t n) noexcept {
        switch (filterType) {
        case kPeak:
            return n == 2 ? 4 : (n > 2 ? 1 + 2 * ivantsov::shelfBankCacheSize(n / 2) : 1);
        case kLowShelf:
        case kHighShelf:
        case kTiltShelf:
            return ivantsov::shelfBankCacheSize(n / 2);
        case kFlatTilt:
            return kMaxFlatShelfCacheSize;
        case kFlatGain:
        case kLowPass:
        case kHighPass:
#if ZL_ENABLE_FILTER_SCALED_PASS
        case kScaledLowPass:
        case kScaledHighPass:
#endif
        case kNotch:
        case kBandPass:
        case kAllPass:
        default:
            return 1;
        }
    }

    template <class Coeff>
    size_t updateCoeffs(const FilterType filterType, const size_t n,
                        const double f, const double fs, const double g_dB, const double q0,
                        std::span<std::array<double, 5>> coeffs) {
        const auto w0 = f / fs;
        switch (filterType) {
        case kPeak:
            if (n < 2) { return 0; }
            if (n == 2) {
                assert(!coeffs.empty());
                coeffs[0] = Coeff::get2Peak(w0, g_dB, q0);
                return 1;
            }
            return updateBandShelfCoeffs<Coeff>(n, 0, f, fs, g_dB, q0, coeffs);
        case kLowShelf:
            return updateShelfCoeffs<Coeff, kLowShelf>(n, 0, w0, g_dB, shelfQ(q0), coeffs);
        case kLowPass:
            return updatePassCoeffs<Coeff, kLowPass>(n, 0, w0, q0, coeffs);
        case kHighShelf:
            return updateShelfCoeffs<Coeff, kHighShelf>(n, 0, w0, g_dB, shelfQ(q0), coeffs);
        case kHighPass:
            return updatePassCoeffs<Coeff, kHighPass>(n, 0, w0, q0, coeffs);
        case kTiltShelf:
            return updateShelfCoeffs<Coeff, kTiltShelf>(n, 0, w0, g_dB, shelfQ(q0), coeffs);
        case kFlatTilt:
            return updateFlatShelfCoeffs<Coeff>(f, fs, g_dB, coeffs);
        case kFlatGain:
            assert(!coeffs.empty());
            coeffs[0] = Coeff::getIdentity(std::exp2(g_dB * kDbToExp2));
            return 1;
        case kNotch:
            return updateNotchCoeffs<Coeff>(n, 0, w0, q0, coeffs);
        case kBandPass:
            return updateBandPassCoeffs<Coeff>(n, 0, w0, q0, coeffs);
        case kAllPass:
            return updatePassCoeffs<Coeff, kAllPass>(n, 0, w0, q0, coeffs);
#if ZL_ENABLE_FILTER_SCALED_PASS
        case kScaledLowPass:
        case kScaledHighPass:
            return 0;  // scaled passes use a dedicated designer
#endif
        default:
            return 0;
        }
    }

    template <class Coeff>
    void updateCache(const FilterType filterType, const size_t n,
                     const double f, const double fs, const double q0,
                     double* cache) {
        const auto w0 = f / fs;
        switch (filterType) {
        case kPeak:
            if (n == 2) {
                Coeff::update2PeakDynamicCache(w0, q0, cache);
            } else if (n > 2) {
                updateBandShelfDynamicCache<Coeff>(n, f, fs, q0, cache);
            }
            break;
        case kLowShelf:
            if (n > 0) { updateShelfDynamicCache<Coeff, kLowShelf>(n, w0, n == 1 ? q0 : shelfQ(q0), cache); }
            break;
        case kHighShelf:
            if (n > 0) { updateShelfDynamicCache<Coeff, kHighShelf>(n, w0, n == 1 ? q0 : shelfQ(q0), cache); }
            break;
        case kTiltShelf:
            if (n > 0) { updateShelfDynamicCache<Coeff, kTiltShelf>(n, w0, n == 1 ? q0 : shelfQ(q0), cache); }
            break;
        case kFlatTilt:
            updateFlatShelfDynamicCache<Coeff>(f, fs, cache);
            break;
        case kFlatGain:
        case kLowPass:
        case kHighPass:
#if ZL_ENABLE_FILTER_SCALED_PASS
        case kScaledLowPass:
        case kScaledHighPass:
#endif
        case kNotch:
        case kBandPass:
        case kAllPass:
        default:
            return;
        }
    }

    template <class Coeff>
    void updateCache(const FilterType filterType, const size_t n,
                     const double f, const double fs, const double q0,
                     std::span<double> cache) {
        assert(cache.size() >= maxRequiredCacheSize(filterType, n));
        updateCache<Coeff>(filterType, n, f, fs, q0, cache.data());
    }

    template <class Coeff, FilterType filter_type>
    inline void updateShelfGainLinear(const size_t n, const size_t start_idx, const double g_linear_sqrt,
                                      const double* cache, std::span<std::array<double, 5>> coeffs) {
        if (n == 0) { return; }
        if (n == 1) {
            assert(start_idx < coeffs.size());
            const auto coeff = Coeff::template get1PreparedShelf<filter_type>(g_linear_sqrt, cache);
            coeffs[start_idx] = Coeff::pack1stOrder(coeff);
        } else {
            const size_t count = n / 2;
            assert(start_idx + count <= coeffs.size());
            for (size_t i = 0; i < count; ++i) {
                coeffs[start_idx + i] = Coeff::template get2PreparedShelf<filter_type>(
                    g_linear_sqrt, cache, cache + 2 + 2 * i);
            }
        }
    }

    template <class Coeff>
    inline void updateBandShelfGainLinear(const size_t n, const double g_linear_sqrt,
                                          const double* cache, std::span<std::array<double, 5>> coeffs) {
        assert(cache[0] == static_cast<double>(PeakBanks::gainOnly)
            || cache[0] == static_cast<double>(PeakBanks::highShelf)
            || cache[0] == static_cast<double>(PeakBanks::lowShelf)
            || cache[0] == static_cast<double>(PeakBanks::twoLowShelves));
        const auto mode = static_cast<int>(cache[0]);
        if (mode == PeakBanks::twoLowShelves) {
            const size_t number = n / 2;
            const size_t bank_cache = ivantsov::shelfBankCacheSize(number);
            updateShelfGainLinear<Coeff, kLowShelf>(n, 0, 1.0 / g_linear_sqrt, cache + 1, coeffs);
            updateShelfGainLinear<Coeff, kLowShelf>(n, number, g_linear_sqrt, cache + 1 + bank_cache, coeffs);
        } else if (mode == PeakBanks::highShelf) {
            updateShelfGainLinear<Coeff, kHighShelf>(n, 0, g_linear_sqrt, cache + 1, coeffs);
        } else if (mode == PeakBanks::lowShelf) {
            updateShelfGainLinear<Coeff, kLowShelf>(n, 0, g_linear_sqrt, cache + 1, coeffs);
        } else {
            assert(!coeffs.empty());
            // gain input is per biquad; combine into one scalar for gain-only layout
            const double section_gain = g_linear_sqrt * g_linear_sqrt;
            double total_gain = 1.0;
            for (size_t i = 0; i < n / 2; ++i) { total_gain *= section_gain; }
            coeffs[0] = Coeff::getIdentity(total_gain);
        }
    }

    template <class Coeff>
    void updateFlatShelfGainLinear(const double g_linear_sqrt, const double* cache,
                                   std::span<std::array<double, 5>> coeffs) {
        assert(cache[0] >= 1.0 && cache[0] <= static_cast<double>(kMaxFlatShelfSections));
        const auto count = static_cast<size_t>(cache[0]);
        const double* ratios = cache + 1;
        const double* warps = ratios + count;
        const double makeup = flatShelfMakeup(count, g_linear_sqrt, [=](size_t i) { return ratios[i]; });
        const double shelf_gain_sqrt = std::sqrt(g_linear_sqrt);
        writeFlatShelves<Coeff>(count, makeup,
            [=](size_t i) { return Coeff::template get1PreparedShelf<kHighShelf>(shelf_gain_sqrt, warps + 2 * i); }, coeffs);
    }

    template <class Coeff>
    void updateGainLinear(const FilterType filterType, const size_t n, const double g_linear_sqrt,
                          const double* cache, std::span<std::array<double, 5>> coeffs) {
        switch (filterType) {
        case kPeak:
            if (n == 2) {
                assert(!coeffs.empty());
                coeffs[0] = Coeff::get2PeakWithCache(g_linear_sqrt, cache);
            } else if (n > 2) {
                updateBandShelfGainLinear<Coeff>(n, g_linear_sqrt, cache, coeffs);
            }
            break;
        case kLowShelf:
            updateShelfGainLinear<Coeff, kLowShelf>(n, 0, g_linear_sqrt, cache, coeffs);
            break;
        case kHighShelf:
            updateShelfGainLinear<Coeff, kHighShelf>(n, 0, g_linear_sqrt, cache, coeffs);
            break;
        case kTiltShelf:
            updateShelfGainLinear<Coeff, kTiltShelf>(n, 0, g_linear_sqrt, cache, coeffs);
            break;
        case kFlatTilt:
            updateFlatShelfGainLinear<Coeff>(g_linear_sqrt, cache, coeffs);
            break;
        case kFlatGain:
            assert(!coeffs.empty());
            coeffs[0] = Coeff::getIdentity(g_linear_sqrt * g_linear_sqrt);
            break;
        case kLowPass:
        case kHighPass:
#if ZL_ENABLE_FILTER_SCALED_PASS
        case kScaledLowPass:
        case kScaledHighPass:
#endif
        case kNotch:
        case kBandPass:
        case kAllPass:
        default:
            break;
        }
    }

    template <class Coeff>
    void updateGainLinear(const FilterType filterType, const size_t n, const double g_linear_sqrt,
                          std::span<const double> cache, std::span<std::array<double, 5>> coeffs) {
        assert(!cache.empty());
        updateGainLinear<Coeff>(filterType, n, g_linear_sqrt, cache.data(), coeffs);
    }
}
