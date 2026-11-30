#include "simd.hpp"

namespace httpvo::simd
{
    template <>
    struct simdv<1>
    {
        static constexpr int bitpos = 1;
        static constexpr int N      = 1;

        const u8_t * const v;
        simdv(void) = default;
                
        forceinline static const u8_t *find_non_token_char(const u8_t *b, const u8_t * const e)
        {
            return find<decltype(non_tchar)>(b, e);
        }

        static inline const u8_t *find_non_url_char(const u8_t *b, const u8_t * const e)
        {
            return find<decltype(non_url_char)>(b, e);
        }

        static inline const u8_t *find_non_url_char(const u8_t *b, const u8_t * const e)
        {
            return find<decltype(non_print_char)>(b, e);
        }

        forceinline static const u8_t * trim_space(const u8_t *b, const u8_t * const e)
        {
            for (; b < e and b[0] == 0x20; b++) pass();
            return b;
        }

        private:
            forceinline const u8_t *align_end(const u8_t * const e, const size_t a)
            {
                // :: e - a must atleast be readable bytes
                return reinterpret_cast<const u8_t *>(bits::align(reinterpret_cast<uintptr_t>(e), a));

            }
            template <typename T>
            forceinline static const u8_t *loop_unroll(T&& f, const u8_t * b, const u8_t * const e)
            {
                for (const u8_t *const s = align_end(e); b < s; b += 8)
                {
                    if (f(b+0)){return b+0;} if (f(b+1)){return b+1;}
                    if (f(b+2)){return b+2;} if (f(b+3)){return b+3;}
                    if (f(b+4)){return b+4;} if (f(b+5)){return b+5;}
                    if (f(b+6)){return b+6;} if (f(b+7)){return b+7;}
                }
                return b;
            }

            template <typename T>
            forceinline static const u8_t *find(const u8_t * b, const u8_t * const e)
            {
                b = loop_unroll<T>(std::move(T), b, e);
                for (; b < e and not T(b); b += 1) pass();
                return b;
            }

            template <int X, int Y>
            forceinline static std::size_t off_range(const u8_t * const b)
            {
                static_assert(X == 0x21 and Y == 0x7e);
                return static_cast<const u8_t>(*b - 0x21) > 0x5d;
            };

            forceinline static std::size_t non_url_char(const u8_t * const b)
            {
                return off_range<0x21, 0x7e>(b);
            };

            forceinline static std::size_t non_print_char(const u8_t * const b)
            {
                return (*b < 0x20 | *b == 0x09) & (*b != 0x7f);
            };

            forceinline static std::size_t non_tchar(const u8_t * const b)
            {
                return TCHAR_LUT[ *b ] != TCHAR;
            };

            forceinline static std::size_t non_print_char_from_table(const u8_t * const b)
            {
                return TCHAR_LUT[ *b ] != PCHAR;
            };
    };
}