#include "simd.hpp"

namespace httpvo::simd
{
    template <>
    struct simdv<simd8_tag>
    {
        static constexpr int bitpos = 8;
        static constexpr int N      = 8;

        uint_t v;
        simdv(void) = default;
        constexpr simdv(const uint_t x) : v( x ) {}
        constexpr simdv(const simdv& x) : v(x.v) {}
        explicit  simdv(const void *const b) noexcept
        {
            httpvo_memcopy(&v, b, 8);
        }

        mask_t to_bitmask(void) const noexcept
        {
            return v;
        }

        operator mask_t(void) const noexcept
        {
            return v;
        }

        static constexpr uint_t splat(const int x) noexcept
        {
            return x * constant::c01;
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
        
        static int countzero(const mask_t m) noexcept
        {
            return bits::countzero<uint_t>(static_cast<const uint_t>(m)) >> 3;
        }

        static inline const u8_t *find_non_token_char(const u8_t *b, const u8_t * const e) noexcept
        {
            return find<common::non_tchar>(b, e);
        }

        static inline const u8_t *find_non_printable_char(const u8_t *b, const u8_t * const e) noexcept
        {
            return find<common::non_print_char>(b, e);
        }

        static inline const u8_t *find_non_url_char(const u8_t *b, const u8_t * const e) noexcept
        {
            return find<common::non_url_char>(b, e);
        }

        static inline const u8_t * trim_space(const u8_t *b, const u8_t * const e) noexcept
        {
            return find<common::non_space_char>(b, e);
        }

        private:

            struct common : Common<simdv>
            {
                struct non_tchar : Shared
                {
                    forceinline static mask_t find(const u8_t *const b)
                    { return simdv(b).is_not_tchar(); }
                    forceinline static bool ok(const std::size_t n)
                    { return n < N; }

                    static inline std::size_t offset(mask_t x, const u8_t *const b)
                    {
                        for (; x; x = bits::clear_least_set_bit(x))
                        {
                            const std::size_t o = countzero(o);
                            if (TCHAR_LUT[ b[o] ] != 3)
                                return o;
                        }
                        return N;
                    }
                };
            };

            forceinline uint_t _is_not_letter(const uint_t u) const noexcept
            {
                // :: u < 0x80
                constexpr uint_t A = splat(0x80 + 0x40);
                constexpr uint_t Z = splat(0x80 - 0x5b);

                const  uint_t x  = u & constant::cdf; // Convert ['a' - 'z'] to ['A' - 'Z']
                return (Z + x) | (A - x); // above Z or below A 
            }

            forceinline uint_t _is_not_number(const uint_t u) const noexcept
            {
                // :: u < 0x80
                constexpr uint_t N10 = splat(0x80 - 0xa);

                const uint_t x = u ^ constant::c30; // convert ['0' - '9'] to [0 - 9]
                return       x + N10; // is greater than 9                    
            }

            forceinline uint_t _is_not_hyphen(const uint_t u) const noexcept
            {
                // :: u < 0x80
                constexpr uint_t HYPHEN_NORM = splat(0x2d);
                const uint_t to_zero = (u & constant::c7f) ^ HYPHEN_NORM; // set all hyphens to zero
                return       to_zero + constant::c7f; // set zero lanes
            }
    };
} // namespace simd