#include "simd.hpp"

namespace httpvo::simd
{
    template <>
    struct simdv<simd0_tag>
    {
        static constexpr int bitpos = 1;
        static constexpr int N      = 1;

        const u8_t * const v;
        simdv(void) = default;
                
        static inline const u8_t *find_non_token_char(const u8_t *b, const u8_t * const e)
        {
            return find<non_tchar>(b, e);
        }

        static inline const u8_t *find_non_url_char(const u8_t *b, const u8_t * const e)
        {
            return find<non_url_char>(b, e);
        }

        static inline const u8_t *find_non_print_char(const u8_t *b, const u8_t * const e)
        {
            return find<non_print_char>(b, e);
        }

        static inline const u8_t * trim_space(const u8_t *b, const u8_t * const e)
        {
            for (; b < e and b[0] == 0x20; b++) pass();
            return b;
        }

        private:
            forceinline static const u8_t *align_end(const u8_t * const e, const size_t a)
            {
                return reinterpret_cast<const u8_t *>(bits::align(reinterpret_cast<uintptr_t>(e), a));
            }

            template <typename T>
            forceinline static const u8_t *find(const u8_t * b, const u8_t * const e)
            {
                for (const u8_t * const s = align_end(e, 8); b < s; b += 8)
                {
                    if (T::F(b+0)){return b+0;} if (T::F(b+1)){return b+1;}
                    if (T::F(b+2)){return b+2;} if (T::F(b+3)){return b+3;}
                    if (T::F(b+4)){return b+4;} if (T::F(b+5)){return b+5;}
                    if (T::F(b+6)){return b+6;} if (T::F(b+7)){return b+7;}
                }
                for (; b < e and not T::F(b); b += 1) pass();
                return b;
                
            }

            struct non_url_char
            {
                forceinline static std::size_t F(const u8_t *const b)
                {
                    // X < 0x21 and Y > 0x7e
                    return static_cast<u8_t>(*b - 0x21) > 0x5d;
                };
            };

            struct non_print_char
            {
                forceinline static std::size_t F(const u8_t *const b)
                { return ((*b < 0x20) | (*b == 0x09)) & (*b != 0x7f); }
            };

            struct non_tchar
            {
                forceinline static std::size_t F(const u8_t *const b)
                { return TCHAR_LUT[*b] != TCHAR; }
            };

            struct non_print_char_from_table
            {
                forceinline static std::size_t F(const u8_t *const b)
                { return TCHAR_LUT[*b] != PCHAR; }
            };
    };
}