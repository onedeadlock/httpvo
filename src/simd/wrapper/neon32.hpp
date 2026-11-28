#ifndef HTTPVO_SIMD_ARM_NEON_HPP
#define HTTPVO_SIMD_ARM_NEON_HPP
#include "simd.hpp"

namespace httpvo::simd
{

    template <>
    struct simdv<8>
    {
        static constexpr int bitpos = 8;
        static constexpr int N      = 8;

        uint8x8_t v;
        simdv(void) = default;
        constexpr simdv(const uint8x8_t x) : v( x ) {}
        constexpr simdv(const simdv&    x) : v(x.v) {}
        explicit  simdv(const void *const b) noexcept
        {
            v = vld1_u64(b);
        }

        static inline int countzero(const mask_t m)
        {
            return bits::countzero<u64_t>(static_cast<u64_t>(m)) >> 3;
        }

        static inline simdv splat(const int x)
        {
            return vdup_n_u8(x);
        }

        mask_t to_bitmask(void) const noexcept
        {
            return vget_lane_u64(vand_u64(vreinterpret_u64_u8(v), vcreate_u64(constant::c80)));
        }

        operator mask_t(void) const noexcept
        {
            return to_bitmask();
        }

        simdv operator==(const int x) const noexcept
        {
            return vceq_u8(v, vdup_n_u8(x));
        }

        simdv operator|(const simdv &x) const noexcept
        {
            return vorr_u8(v, x.v);
        }

        template <int A, int B>
        simdv off_range(void) const noexcept
        {
            uint8x8_t x = vsub_u8(v, vdup_n_u8(A));
            return vcgt_u8(x, vdup_n_u8(B - A));
        }

        simdv is_not_space(void)  const noexcept
        {
            return vcneqq_u8(v, vdupq_n_u8(0x20));
        }

        simdv is_not_tchar(void) const noexcept
        {
            const uint8x16_t   ld0  = vld1q_u8(TCHAR_CLASS_LUT + 00);
            const uint8x16_t   ld1  = vld1q_u8(TCHAR_CLASS_LUT + 16);
            const uint8x16x2_t ldlo = {{vget_low_u8(ld0), vget_high_u8(ld0)}};
            const uint8x16x2_t ldhi = {{vget_low_u8(ld1), vget_high_u8(ld1)}};
            uint8x8_t lo  = vand_u8(v, vdup_n_u8(0xf));
            uint8x8_t hi  = vshr_n_u8(v, 4);
            uint8x8_t rlo = vtbl2_u8(ldlo, lo);
            uint8x8_t rhi = vtbl2_u8(ldhi, hi);
            return vcgt_u8(rlo, rhi);
        }

        template <bool INCLUDE_TAB = setup::priotize_horizontal_tab>
        simdv is_not_print_char(void) const
        {
            const uint8x8_t not_print = vorr_u8(vclt_u8(v, vcreate_u8(constant::c20)), vceq_u8(v, vcreate_u8(constant::c7f)));
            if HTTPVO_CXX17_CONSTEXPR (INCLUDE_TAB)
                return vorr_u8(not_print, vceq_u8(v, vcreate_u8(constant::c09)));
            else return not_print;
        }

        forceinline static const u8_t *find_non_token_char(const u8_t *b, const u8_t * const e)
        {
            return find<not_tchar>(b, e);
        }

        forceinline static const u8_t *find_non_printable_char(const u8_t *b, const u8_t * const e)
        {
            return find<not_print>(b, e);
        }

        forceinline static const u8_t *find_non_url_char(const u8_t *b, const u8_t * const e)
        {
            return find<not_url>(b, e);
        }

        forceinline static const u8_t * trim_space(const u8_t *b, const u8_t * const e)
        {
            return find<not_space>(b, e);
        }

        private:
            struct Width { static constexpr size_t width = N; };

            struct not_tchar : Width
            {
                forceinline static mask_t find(const u8_t *const b)
                { return simdv(b).is_not_tchar(); }
                forceinline static std::size_t offset(mask_t x, const u8_t * const b)
                { return countzero(x); }
            };

            struct not_print : Width
            {
                forceinline static mask_t find(const u8_t *const b)
                { return simdv(b).is_not_print_char(); }
                forceinline static std::size_t offset(mask_t x, const u8_t * const b=nullptr)
                { return countzero(x); };
            };

            struct not_url : Width
            {
                forceinline static mask_t find(const u8_t *const b)
                { return simdv(b).off_range<0x21, 0x7e>(); }
                forceinline static std::size_t offset(mask_t x, const u8_t * const b=nullptr)
                { return countzero(x); };
            };

            struct not_space : Width
            {
                forceinline static mask_t find(const u8_t *const b)
                { return simdv(b).is_not_space(); }
                forceinline static std::size_t offset(mask_t x, const u8_t * const b=nullptr)
                { return countzero(x); };
            };
    }; // SIMDV
}
#endif // HTTPVO_SIMD_ARM_NEON_HPP