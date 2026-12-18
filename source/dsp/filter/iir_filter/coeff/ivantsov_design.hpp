// Copyright (C) 2026 - zsliu98
// This file is part of ZLEqualizer
//
// ZLEqualizer is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License Version 3 as published by the Free Software Foundation.
//
// ZLEqualizer is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License along with ZLEqualizer. If not, see <https://www.gnu.org/licenses/>.

#pragma once

#include <array>
#include "ivantsov_common.hpp"

namespace zldsp::filter::ivantsov {
    // owner selects the fitted profile when a cascade uses a different primitive
    template <bool svf, int owner = -1>
    class SectionDesign {
        template <FilterType primitive>
        static constexpr FilterType effectiveType() noexcept {
            return owner < 0 ? primitive : static_cast<FilterType>(owner);
        }

        template <FilterType primitive>
        static constexpr Profile weights() noexcept {
            return profile(effectiveType<primitive>());
        }

        template <FilterType primitive>
        static constexpr bool hpMap() noexcept {
            return usesHighPassMap(effectiveType<primitive>());
        }

        static std::array<double, 3> first(const double dc, const double numerator_root,
                                           const double denominator_root, const double gain = 1.0) {
            const auto inv = 1.0 / (1.0 + denominator_root);
            if constexpr (svf) {
                return {0.5 * gain * (dc + numerator_root), 2.0 * inv, gain * dc};
            } else {
                const auto scale = gain * inv;
                return {(1.0 - denominator_root) * inv, (dc + numerator_root) * scale, (dc - numerator_root) * scale};
            }
        }

        static std::array<double, 5> second(const Factor num, const Factor den, const double gain = 1.0) {
            if constexpr (svf) {
                const auto den_lead = den.leading();
                const auto root = std::sqrt(den.nyquist);
                const auto common_inv = 1.0 / (den_lead * root);
                return {0.5 * gain * num.leading(), (2.0 * root) * common_inv, root,
                        (gain * num.nyquist * den_lead) * common_inv, gain * num.dc};
            } else {
                const auto inv = 1.0 / den.leading();
                const auto scale = gain * inv;
                return {2.0 * (den.dc - den.nyquist) * inv, (den.dc + den.nyquist - den.middle) * inv,
                        num.leading() * scale, 2.0 * (num.dc - num.nyquist) * scale,
                        (num.dc + num.nyquist - num.middle) * scale};
            }
        }

        template <FilterType type>
        static auto firstShelf(const double g, const double r, const double s) {
            const auto linear = g * g;
            // scale the reciprocal-gain factor by g, including its DC term
            const auto high = std::sqrt(s + r * linear), low = std::sqrt(r + s * linear);
            if constexpr (type == kLowShelf) {
                return first(g, low, high, g);
            } else if constexpr (svf) {
                const auto gain = type == kTiltShelf ? 1.0 / g : 1.0;
                return std::array<double, 3>{0.5 * gain * (1.0 + high), (2.0 * g) / (g + low), gain};
            } else {
                const auto inv = 1.0 / (g + low);
                const auto scale = type == kTiltShelf ? inv : g * inv;
                return std::array<double, 3>{(g - low) * inv, (1.0 + high) * scale, (1.0 - high) * scale};
            }
        }

        template <FilterType type>
        static auto unitDCShelf(const double g, const Shape a) {
            const auto inv = 1.0 / g;
            const auto high = shelfFactor(g, a.r, a.s, a.l, a.n);
            const auto low = shelfFactor(inv, a.r, a.s, a.l, a.n);
            if constexpr (type == kLowShelf) { return second(low, high, g * g); } else {
                return second(high, low, type == kTiltShelf ? inv : 1.0);
            }
        }

        template <FilterType type>
        static auto shelf(const double g, const Shape a) {
            if constexpr (svf) {
                // keep the denominator at unit DC for the SVF state coordinates
                return unitDCShelf<type>(g, a);
            } else {
                const auto y = a.s - g * a.r, l = g * a.l, n = g * a.n;
                const auto high = dampedFactor(y, y * y, l, n);
                const auto low = reciprocalFactor(g, g * a.s - a.r, l, n);
                if constexpr (type == kLowShelf) { return second(low, high, g); } else {
                    return second(high, low, type == kTiltShelf ? 1.0 : g);
                }
            }
        }

        template <FilterType type>
        static auto firstShelfAt(const double x, const double g) {
            const auto a = shapeAt(x, weights<type>(), hpMap<type>(), 1.0, orderCoord(1));
            return firstShelf<type>(g, a.r, a.s);
        }

        template <FilterType type>
        static auto shelfAt(const ivantsov::ShelfContext& ctx, const double q) {
            const auto a = makeShapeFromBase({ctx.r0, kS0}, ctx.u, q, weights<type>(), ctx.v_ord);
            const auto inv_q2 = 1.0 / (q * q);
            return shelf<type>(ctx.gain_sqrt, {a.r, a.s, a.l * inv_q2, a.n * inv_q2});
        }

        static auto get1Pass(const Shape a, const bool hp) {
            return first(hp ? 0.0 : 1.0, std::sqrt(hp ? a.r : a.s), std::sqrt(a.s + a.r));
        }

        template <FilterType type>
        static constexpr Profile passProfile() noexcept {
            auto p = weights<type>();
            if constexpr (type != kLowPass && type != kHighPass) { p.warp = {}; }
            return p;
        }

        static Shape serialPeakShape(const double x, const double q) {
            auto a = shapeAt(x, passProfile<kPeak>(), hpMap<kPeak>(), q);
            if (x > 0.5) [[unlikely]] {
                const auto floor = 0.5 * a.l * (a.s - a.r);
                const auto inv = (0.25 / kPeakJoinWidth) / a.n;
                const auto delta = std::max(0.0, kPeakJoinWidth * a.n - std::abs(floor - a.n));
                a.n = std::max(a.n, floor) + (delta * delta) * inv;
            }
            return a;
        }

    public:
        using ShelfContext = ivantsov::ShelfContext;
        using PassBankContext = ivantsov::PassBankContext;
        using ShelfBankContext = ivantsov::ShelfBankContext;
        using PassContext = ivantsov::WarpContext;
        template <FilterType type>
        using WithProfile = SectionDesign<svf, type>;

        static constexpr std::array<double, 5> getIdentity(const double gain) {
            if constexpr (svf) { return {2.0 * gain, 0.5, 1.0, gain, gain}; } else {
                return {0.0, 0.0, gain, 0.0, 0.0};
            }
        }

        static std::array<double, 5> pack1stOrder(const std::array<double, 3>& c, const double gain = 1.0) {
            if constexpr (svf) { return {c[0] * gain, 0.0, c[1], c[2] * gain, 0.0}; } else {
                return {c[0], 0.0, c[1] * gain, c[2] * gain, 0.0};
            }
        }

        // scaled passes supply the modified numerator later
        static auto get2PassDenominator(const double r, const double s, const double q) {
            const auto y = s - r, l = r / (q * q);
            return second({1.0, 0.0, 0.0}, dampedFactor(y, y * y, l, l * s));
        }

        static auto getPeak(const Shape a, const double db, const double q) {
            const auto y = a.s - a.r, inv_q2 = 1.0 / (q * q), g = std::exp2(db * kDbToExp2);
            const auto l = a.l * inv_q2, n = a.n * inv_q2;
            if constexpr (svf) {
                const auto inv = 1.0 / g;
                return second(dampedFactor(y, y * y, l * g, n * g),
                              dampedFactor(y, y * y, l * inv, n * inv));
            } else {
                const auto lg = g * l, ng = g * n;
                return second(dampedFactor(y, y * y, lg, ng), reciprocalFactor(g, g * y, lg, ng), g);
            }
        }

        static auto get1LowPass(const double x) {
            return get1Pass(shapeAt(x, weights<kLowPass>(), hpMap<kLowPass>(), 1.0, orderCoord(1)), false);
        }

        static auto get1HighPass(const double x) {
            return get1Pass(shapeAt(x, weights<kHighPass>(), hpMap<kHighPass>(), 1.0, orderCoord(1)), true);
        }

        static auto get1AllPass(const double x) {
            const auto a = shapeAt(x, weights<kAllPass>(), hpMap<kAllPass>(), 1.0, orderCoord(1));
            const auto root = std::sqrt(a.r + a.s);
            return first(1.0, -root, root);
        }

        template <FilterType type>
        static auto getPassContext(const double x, const std::size_t order = 2) {
            if constexpr (type == kNotch) {
                return notchShape(x);
            } else {
                constexpr auto p = passProfile<type>();
                return makeWarp(baseMapAt(x, hpMap<type>()), frequencyCoord(x), p.warp, orderCoord(order));
            }
        }

        template <FilterType type>
        static auto get2PassFromShape(const Shape a, const double q) {
            const auto y = a.s - a.r, inv_q2 = 1.0 / (q * q);
            const auto l = a.l * inv_q2, n = a.n * inv_q2;
            const auto den = dampedFactor(y, y * y, l, n);
            if constexpr (type == kLowPass) {
                return second({1.0, a.s, 2.0 * std::sqrt(a.s)}, den);
            } else if constexpr (type == kHighPass) {
                return second({0.0, a.r, 0.0}, den);
            } else if constexpr (type == kAllPass) {
                return second({1.0, den.nyquist, -den.middle}, den);
            } else {
                static_assert(type == kBandPass);
                return second({0.0, std::sqrt(n), std::sqrt(l)}, den);
            }
        }

        template <FilterType type>
        static auto get2PassFromContext(const NotchShape& a, const double q) {
            static_assert(type == kNotch);
            const auto inv_q2 = 1.0 / (q * q);
            const auto den = dampedFactor(a.y, a.y * a.y, a.l * inv_q2, a.n * inv_q2);
            return second({1.0, std::abs(a.y), a.middle}, den);
        }

        template <FilterType type>
        static auto get2PassFromContext(const PassContext& ctx, const double q) {
            return get2PassFromShape<type>(shapeFromWarp(ctx, passProfile<type>(), q), q);
        }

        template <FilterType type>
        static PassBankContext getPassBankContext(const double x, const std::size_t order) {
            static_assert(type != kNotch);
            const auto w = getPassContext<type>(x, order);
            const auto y = w.s - w.r;
            return {w, y, y * y, w.r * w.s, type == kLowPass ? 2.0 * std::sqrt(w.s) : 0.0};
        }

        template <FilterType type>
        static auto get2PassFromBank(const PassBankContext& ctx, const double q) {
            constexpr auto p = passProfile<type>();
            if constexpr (p.interior.empty() && p.nyquist.empty()) {
                const auto inv_q2 = 1.0 / (q * q);
                const auto den = dampedFactor(ctx.y, ctx.y2, ctx.warp.r * inv_q2, ctx.rs * inv_q2);
                if constexpr (type == kLowPass) {
                    return second({1.0, ctx.warp.s, ctx.lp_mid}, den);
                } else if constexpr (type == kHighPass) {
                    return second({0.0, ctx.warp.r, 0.0}, den);
                } else {
                    static_assert(type == kAllPass);
                    return second({1.0, den.nyquist, -den.middle}, den);
                }
            } else {
                return get2PassFromShape<type>(shapeFromWarp(ctx.warp, p, q), q);
            }
        }

        template <FilterType type>
        static auto get2PassAt(const double x, const double q) {
            return get2PassFromContext<type>(getPassContext<type>(x, 2), q);
        }

        static auto get2LowPass(const double x, const double q) { return get2PassAt<kLowPass>(x, q); }
        static auto get2HighPass(const double x, const double q) { return get2PassAt<kHighPass>(x, q); }
        static auto get2BandPass(const double x, const double q) { return get2PassAt<kBandPass>(x, q); }
        static auto get2Notch(const double x, const double q) { return get2PassAt<kNotch>(x, q); }
        static auto get2AllPass(const double x, const double q) { return get2PassAt<kAllPass>(x, q); }

        // W = 1 - notch; notch zero tracks center up to Nyquist, denominator uses peak map
        static auto get2ParallelPeakWet(const double x, const double q) {
            const auto ctx = getPassContext<kPeak>(x, 2);
            const auto a = shapeFromWarp(ctx, passProfile<kPeak>(), q);
            const auto y = a.s - a.r, inv_q2 = 1.0 / (q * q);
            const auto l = a.l * inv_q2, n = a.n * inv_q2;
            const auto den = dampedFactor(y, y * y, l, n);
            const auto abs_y = std::abs(y);
            auto notch_y = y;
            auto wet_nyquist = n / (den.nyquist + abs_y);
            if (x > kBridgeStart && x < kBridgeEnd) {
                if (x <= 0.5) {
                    notch_y = -cotSquared(2.0 * x);
                } else {
                    // match mapped zero and slope at bridge end; squared smoothstep keeps zero slope at Nyquist
                    const double t = (x - 0.5) / (kBridgeEnd - 0.5);
                    const double blend = t * t * (3.0 - 2.0 * t);
                    notch_y = y * blend * blend;
                }
                wet_nyquist += abs_y - std::abs(notch_y);
            }
            const double notch_middle = notch_y > 0.0 ? 2.0 * std::sqrt(notch_y) : 0.0;
            return second({0.0, wet_nyquist, den.middle - notch_middle}, den);
        }

        static auto get2Peak(const double x, const double db, const double q) {
            return getPeak(serialPeakShape(x, q), db, q);
        }

        static ShelfContext get2ShelfContext(const double x, const double db, const std::size_t order = 2) {
            return {getWrappingR0(x), std::exp2(db * kDbToExp2Sqrt), frequencyCoord(x), orderCoord(order)};
        }

        template <FilterType type>
        static ShelfBankContext get2ShelfBankContext(const double x, const double db, const std::size_t order) {
            constexpr auto p = weights<type>();
            const auto w = makeWarp(baseMapAt(x, hpMap<type>()), frequencyCoord(x), p.warp, orderCoord(order));
            const auto g = std::exp2(db * kDbToExp2Sqrt), inv = 1.0 / g;
            const auto out_gain = type == kLowShelf ? g * g : (type == kTiltShelf ? inv : 1.0);
            const auto yh = w.s - w.r * g, yl = w.s - w.r * inv;
            return {w, w.r * w.s, g, inv, out_gain, yh, yh * yh, yl, yl * yl};
        }

        template <FilterType type>
        static auto get2ShelfFromBank(const ShelfBankContext& ctx, const double q) {
            constexpr auto p = weights<type>();
            const auto inv_q2 = 1.0 / (q * q);
            if constexpr (p.interior.empty() && p.nyquist.empty()) {
                const auto l = ctx.warp.r * inv_q2, n = ctx.rs * inv_q2;
                const auto high = dampedFactor(ctx.yh, ctx.yh2, l * ctx.gain_sqrt, n * ctx.gain_sqrt);
                const auto low = dampedFactor(ctx.yl, ctx.yl2, l * ctx.inv_gain_sqrt, n * ctx.inv_gain_sqrt);
                if constexpr (type == kLowShelf) {
                    return second(low, high, ctx.out_gain);
                } else {
                    return second(high, low, ctx.out_gain);
                }
            } else {
                const auto a = shapeFromWarp(ctx.warp, p, q);
                return shelf<type>(ctx.gain_sqrt, {a.r, a.s, a.l * inv_q2, a.n * inv_q2});
            }
        }

        static auto get1LowShelf(const double x, const double db) {
            return firstShelfAt<kLowShelf>(x, std::exp2(db * kDbToExp2Sqrt));
        }

        static auto get2LowShelf(const ShelfContext& ctx, const double q) {
            return shelfAt<kLowShelf>(ctx, q);
        }

        static auto get2LowShelf(const double x, const double db, const double q) {
            return get2LowShelf(get2ShelfContext(x, db), q);
        }

        static auto get1HighShelf(const double x, const double db) {
            return firstShelfAt<kHighShelf>(x, std::exp2(db * kDbToExp2Sqrt));
        }

        static auto get1HighShelfWithGain(const double x, const double gain_sqrt) {
            return firstShelfAt<kHighShelf>(x, gain_sqrt);
        }

        static auto get2HighShelf(const ShelfContext& ctx, const double q) {
            return shelfAt<kHighShelf>(ctx, q);
        }

        static auto get2HighShelf(const double x, const double db, const double q) {
            return get2HighShelf(get2ShelfContext(x, db), q);
        }

        static auto get1TiltShelf(const double x, const double db) {
            return firstShelfAt<kTiltShelf>(x, std::exp2(db * kDbToExp2Sqrt));
        }

        static auto get2TiltShelf(const ShelfContext& ctx, const double q) {
            return shelfAt<kTiltShelf>(ctx, q);
        }

        static auto get2TiltShelf(const double x, const double db, const double q) {
            return get2TiltShelf(get2ShelfContext(x, db), q);
        }

        static void update2PeakDynamicCache(const double x, const double q, double* cache) {
            const auto a = serialPeakShape(x, q);
            const auto inv_q2 = 1.0 / (q * q);
            cache[0] = a.s - a.r;
            cache[1] = cache[0] * cache[0];
            cache[2] = a.l * inv_q2;
            cache[3] = a.n * inv_q2;
        }

        static auto get2PeakWithCache(const double g, const double* cache) {
            const auto y = cache[0], y2 = cache[1], l = cache[2], n = cache[3], linear = g * g;
            const auto num = dampedFactor(y, y2, l * linear, n * linear);
            // scale the denominator by g to reuse the cached l and n without a reciprocal
            const auto den = reciprocalFactor(g, g * y, l, n);
            if constexpr (svf) {
                // restore the SVF coordinates using v / sqrt(g*v) = sqrt(v/g)
                const auto v = den.nyquist, lead = den.leading(), root = std::sqrt(g * v);
                const auto inv = 1.0 / (lead * root), inv_root = lead * inv;
                return std::array<double, 5>{0.5 * num.leading(), (2.0 * g * root) * inv,
                                             v * inv_root, g * num.nyquist * inv_root, 1.0};
            } else {
                return second(num, den, g);
            }
        }

        template <FilterType type>
        static auto get1PreparedShelf(const double g, const double* warp) {
            return firstShelf<type>(g, warp[0], warp[1]);
        }

        template <FilterType type>
        static auto get2PreparedShelf(const double g, const double* warp, const double* damping) {
            // use unit-DC factors to match the SIMD path and let callers hoist 1/g across the bank
            return unitDCShelf<type>(g, {warp[0], warp[1], damping[0], damping[1]});
        }
    };
}
