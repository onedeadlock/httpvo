#include "simd.hpp"

namespace httpvo::simd
{
    template <>
    struct simdv<VMIN>
    {
        static constexpr int bitpos = 8;
        static constexpr int N      = VMIN;

        uint_t v;
        simdv(void) = default;
        constexpr simdv(const uint_t x) : v( x ) {}
        constexpr simdv(const simdv& x) : v(x.v) {}
        explicit  simdv(const void *const b) noexcept
        {
            httpvo_memcopy(&v, b, VMIN);
        }

        static constexpr uint_t splat(const int x)
        {
            return x * constant::c01;
        }

        static int countzero(const mask_t m)
        {
            return bits::countzero<uint_t>(static_cast<const uint_t>(m)) >> 3;
        }

        mask_t to_bitmask(void) const noexcept
        {
            return v;
        }

        operator mask_t(void) const noexcept
        {
            return v;
        }

        simdv operator==(const int x) const noexcept
        {
            const uint_t u = v ^ splat(x);
            return bits::andnot(constant::c80, u | ((u & constant::c7f) + constant::c7f));
        }

        simdv operator|(const simdv &x) const noexcept
        {
            return v | x.v;
        }

        template <int A, int B>
        simdv off_range(void) const noexcept
        {
            static_assert(A < 0x7f && B < 0x80);
            constexpr uint_t a = splat(0x7f + A);
            constexpr uint_t b = splat(0x7f - B);
            const     uint_t x = v & constant::c7f;
            return ((a - x) | (b + x)) & bits::andnot(constant::c80, v);
        }

        simdv is_not_space(void)  const noexcept
        {
            constexpr uint_t SP     = splat(0x20);
            const uint_t not_space  = ((v & constant::c7f) ^ SP) + constant::c7f;
            return  (v | not_space) & constant::c80;
        }

        simdv is_not_tchar(void) const noexcept
        {
            const uint_t x = v & constant::c80; // make v < 0x80
            return ((_is_not_letter(x) & _is_not_number(x)) & (_is_not_hyphen(x) | v)) & constant::c80;
        }

        template <bool INCLUDE_TAB = setup::priotize_horizontal_tab>
        simdv is_not_print_char(void) const noexcept
        {
            const uint_t x = v & constant::c7f; // make v < 0x80
            // @not_print: (159 - v) > 127 when v < 32 (control bytes) therefore its bit 7 is left set whereas v => 32 unsets it
            // @is_del:    v + 1, shifts 0x7f to 0x80 setting bit 7
            const uint_t not_print = constant::c9f - x;
            const uint_t is_del    = x + constant::c01;
            const uint_t out       = not_print | is_del;

            if HTTPVO_CXX17_CONSTEXPR (INCLUDE_TAB)
            {
                 const  uint_t is_htab  = (x ^ constant::c09) - constant::c01;
                 return (out ^ is_htab) & bits::andnot(constant::c80, v); // HTAB exclude from bad chars
            }
            else return out & bits::andnot(constant::c80, v); // HTAB include in bad chars 
        }

        forceinline static const u8_t *find_non_token_char(const u8_t *b, const u8_t * const e)
        {
            // find non-token characters in method/name
            return find<not_tchar>(b, e);
        }

        forceinline static const u8_t *find_non_printable_char(const u8_t *b, const u8_t * const e)
        {
            // find non-printable characters
            return find<not_print>(b, e);
        }

        forceinline static const u8_t *find_non_url_char(const u8_t *b, const u8_t * const e)
        {
            // find non-url characters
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

                inline static std::size_t offset(mask_t x, const u8_t * const b)
                {
                    for (; x; x = bits::clear_least_set_bit(x))
                    {
                        const std::size_t o = countzero(o);
                        if (TCHAR_LUT[ b[o] ] != 3) // TODO: mask tchar table public
                            return o;
                    }
                    return N;
                }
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

            uint_t _is_not_letter(const uint_t u) const noexcept
            {
                // :: u < 0x80
                constexpr uint_t A = splat(0x80 + 0x40);
                constexpr uint_t Z = splat(0x80 - 0x5b);

                const  uint_t x  = u & constant::cdf; // Convert ['a' - 'z'] to ['A' - 'Z']
                return (Z + x) | (A - x); // above Z or below A 
            }

            uint_t _is_not_number(const uint_t u) const noexcept
            {
                // :: u < 0x80
                constexpr uint_t N10 = splat(0x80 - 0xa);

                const uint_t x = u ^ constant::c30; // convert ['0' - '9'] to [0 - 9]
                return       x + N10; // is greater than 9                    
            }

            uint_t _is_not_hyphen(const uint_t u) const noexcept
            {
                // :: u < 0x80
                constexpr uint_t HYPHEN_NORM = splat(0x2d);
                const uint_t to_zero = (u & constant::c7f) ^ HYPHEN_NORM; // set all hyphens to zero
                return       to_zero + constant::c7f; // set zero lanes
            }
    };
} // namespace simd