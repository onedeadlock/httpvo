#ifndef HTTPVO_IMPLEMENTATION_SCALAR_HPP
#define HTTPVO_IMPLEMENTATION_SCALAR_HPP
#include "implementation.hpp"

namespace httpvo::Implementation
{
    using namespace simd;

    enum set : u8_t {
        alpha   =1,
        space   =1,
        inverse =1,
    };

    enum Character : u8_t {
        HorizontalTab  = '\x09',
        LineFeed       = '\x0a',
        CarriageReturn = '\x0d',
        NonPrintMax    = '\x19',
        Space          = '\x20',
        Colon          = '\x3a',
        Delete         = '\x7f',
    };

    template<typename T, bool SPCONLY>
    inline T is_whitespace(const T& c)
    {
        static_assert(std::is_integral<T>() or simd::is_simd<T>());
        if HTTPVO_CXX17_CONSTEXPR (SPCONLY) return c == Character::Space;
        else return (c == Character::Space) | (c == Character::HorizontalTab);
    }

    inline std::size_t size(const u8_t * const e, const u8_t * const s)
    {
        return static_cast<std::size_t>(e - s);
    }

#   define USH(c, n) (static_cast<u32_t>(c) << (n))

    inline u32_t load4(const u8_t * const b)
    {
        // :: assume len(b) >= 4
        u32_t LD = 0;
        if HTTPVO_CXX17_CONSTEXPR (setup::little_endian)
            httpvo_memcopy(&LD, b, 4);
        else
        {
            // GCC and clang should fold these shifts into a DWORD load (with a bswap on Big Endian mode). It is not the case for MSVC, but in our use case,the other option cost as much or even more.
            // @discard_reginfo: clang may not emit a single load if LD is used in some ways (like shifting/masking out any of the bytes), so we force it.
            LD = USH(b[0], 0) | USH(b[1], 8) | USH(b[2], 16) | USH(b[3], 24);
            httpvo_discard_reginfo(LD);
         }
         return LD;
    }

    inline u64_t load8(const u8_t * const b)
    {
        // :: assume len(b) >= 8
        u64_t LD = 0;
        if HTTPVO_CXX17_CONSTEXPR (setup::little_endian)
            httpvo_memcopy(&LD, b, 8);
        else
        {
            // Again, GCC and clang should fold these shifts into a QWORD load with a bswap if needed.
            u32_t LD0 = USH(b[0], 0U) | USH(b[1], 8U) | USH(b[2], 16) | USH(b[3], 24);
            u32_t LD1 = USH(b[4], 0U) | USH(b[5], 8U) | USH(b[6], 16) | USH(b[7], 24);
            LD = LD0 | static_cast<u64_t>(LD1) << 32;
            httpvo_discard_reginfo(LD);
        }
        return LD;
    }

#   undef USH

    inline int Parse::end_of_parse(const u8_t * const b) noexcept
    {
        constexpr u32_t CRLF = 0x0a0d;
        const u32_t v = load4(b);
        end_of_parse_marker = v == (CRLF | (CRLF << 16));
        return (v & 0xffffu) == CRLF;
    }
    
    inline int Parse::is_not_end_of_line(const u8_t * const b, const std::size_t rem) noexcept
    {
        // :: assume rem >= 2
        if HTTPVO_CXX17_CONSTEXPR (setup::use_line_feed)
            pass(); // TODO
        if HTTPVO_CXX17_LIKELY (rem > 3)
            return not end_of_parse(b);
         return (b[0] != Character::CarriageReturn) | (b[1] != Character::LineFeed);
    }

    inline bool is_expected_minor_version(const int minor, ReqLine& out)
    {
         return (out.version = minor ^ 0x30) < 10;
    }

    template<class T>
    inline bool is_protocol(const u64_t proto)
    {
        constexpr u64_t http_slash_one_dot = 0x2e312f5054544800ULL;
        constexpr u64_t rtsp_slash_one_dot = 0x2e312f5053545200ULL;
        constexpr u64_t rtsp_slash_two_dot = 0x2e322f5053545200ULL;
        if HTTPVO_CXX17_CONSTEXPR (std::is_same<T, Rtsp_Protocol>())
            return (proto == rtsp_slash_two_dot) | (proto == rtsp_slash_one_dot);
        return proto == http_slash_one_dot;
    }

    template<class T>
    inline bool set_version(const u8_t * const b, ReqLine& out)
    {
        const u64_t LD = load8(b);
        return is_protocol<T>(LD << 8) & is_expected_minor_version(LD >> 56, out);
    }

    template<class T>
    inline const u8_t * find_non_tchar(const u8_t * const b, const std::size_t len)
    {
        // :: assumes len >= N
        return simdv<T>::find_non_token_char(b, b + len);
    }

    template<class T, int BYPASS=0>
    const u8_t * trim_space(const u8_t *b, const u8_t * const end)
    {
        if HTTPVO_CXX17_LIKELY (b[0] != Character::Space)
            return b;

        if HTTPVO_CXX17_CONSTEXPR (setup::allow_multispace or BYPASS)
        {
            return simdv<T>::trim_space(b, end);
        }
        // failed. No space character is expected.
        return end;
    }

    template <class T>
    inline status scan_url(const u8_t *b, const u8_t *p, const u8_t * const end, ReqLine& out)
    {
        static_assert(is_simd<simdv<T>>());
        // :: assumes end - b >= T::N
        p = trim_space<T>(p, end);
        if HTTPVO_CXX17_UNLIKELY (p == end)
            return status::multispace_error(offset(p, b));
        p = simdv<T>::find_non_url_char(p, end);
        if HTTPVO_CXX17_UNLIKELY (p == end)
            return status::expect_bytes(offset(p, b));
        if HTTPVO_CXX17_UNLIKELY (p[0] != Character::Space)
            return status::unexpected_char(offset(p, b));
        p += 1;
        if HTTPVO_CXX17_UNLIKELY (p < end and setvar(p, trim_space<T>(p, end)) == end)
            return status::multispace_error(p, b);
        return {(end - p) < (setup::req_line_min_size - 4), out.advance(offset(p, b))};
    }

    noinline status scan_url_s(const u8_t *b, const u8_t *p, const u8_t * const end, ReqLine& out)
    {
        return scan_url<scalar>(b, p, end, out);
    }

    template <class T>
    inline status find_request_url_end(const u8_t *b, const size_t pos, const size_t len, ReqLine& out)
    {
        const u8_t *p = b + pos, * const e = b + len;

        if (len < T::N)
        {
            scan_url_s(b, p, e, out);
        }

        return scan_url<T>(b, p, e, out);
    }

    inline status find_request_method_end(const u8_t * const b, const std::size_t len, ReqLine& out)
    {
        std::size_t o = 0;
        for (; o < len and TCHAR_LUT[ b[o] ] == TCHAR; o++) pass();
        if HTTPVO_CXX17_UNLIKELY ((o == 0) | (o == len))
            return status::expect_bytes(len); // TODO
        if HTTPVO_CXX17_UNLIKELY (b[o] != Character::Space)
            return status::unexpected_char(o);
        return {(len - o) < setup::req_line_min_size - 2, out.advance(o)};
    }

    template<class T>
    [[nodiscard]] inline status end_of_method_and_url(const u8_t *b, const std::size_t run_size, ReqLine& out) noexcept
    {
        if (run_size < setup::req_line_min_size)
            return status::expect_bytes(run_size);
        const status end_of_method = find_request_method_end(b, run_size, out);
        if HTTPVO_CXX17_UNLIKELY (end_of_method != 0)
            return end_of_method;
        return find_request_url_end<T>(b, end_of_method.offset + 1, run_size, out);
    }

    template<class T, class Protocol=Http_Protocol>
    [[nodiscard]] inline status Parse::request_line(const u8_t *b, const std::size_t run_size, ReqLine& out) noexcept
    {
        const status end_of_mth_url = end_of_method_and_url<T>(b, run_size, out);
        if HTTPVO_CXX17_UNLIKELY (end_of_mth_url != 0)
            return end_of_mth_url;
        const std::size_t o = end_of_mth_url.offset;
        if HTTPVO_CXX17_UNLIKELY (set_version<Protocol>(b + o, out) == status::unrecognized or is_not_end_of_line(b + (o + 8), run_size - (o + 8)))
            return status::unexpected_char(o);
        return {0, o + 10};
    }

    #if 0
    template<int N, class Protocol=Http_Protocol>
    [[nodiscard]] inline status Parse::response_line(const u8_t *b, const std::size_t run_size, ReqLine& out) noexcept
    {
        return 0;
    }


     inline std::size_t _find_bad_char_in_value(const u8_t * const b, const std::size_t i, const std::size_t len)
    {
        std::size_t j = i;
        for (; j < len and TCHAR_LUT[b[j]]; j++) pass();
        return j;
    }

    inline std::size_t find_bad_char_in_value(const u8_t * const b, const std::size_t i, const std::size_t len)
    {
        constexpr int N = simdv<>::N;
        if (len < N) return _find_bad_char_in_value(b, i, len);
        const u8_t *p = simdv<N>::find_non_printable_char(b + i, b + len);
        return size(p, b);
    }

    template <int N>
    [[nodiscard]] inline status Parse::header(u8_t *const b, header_view &out, const std::size_t run_size) noexcept
    {
        static_assert(simd::is_simd<simdv<N>>() and N > 8);
        static_assert(N == 16 or N == 32);
        const u8_t *const stop = b + bits::align(run_size, N);
        bool parsing_value = false;

        for (const u8_t *p = b; p < stop; p += N)
        {
            simdv<N> v{p};
            if (not parsing_value)
            {
                mask_t non_tchar = v.is_non_tchar().to_bitmask();
                if (not non_tchar)
                    continue;
                const u8_t *const q = p + simdv<N>::countzero_bitmask(non_tchar);
                if HTTPVO_CXX17_UNLIKELY (q[0] != Character::Colon)
                    return status::unexpected_char;
                out.set_name_end(static_cast<std::size_t>(q - b), nullptr);
                parsing_value = true;
            }
            if (mask_t control_char = v.is_not_print_char().to_bitmask())
            {
                const u8_t *const q = p + simdv<N>::countzero_bitmask(control_char);
                const std::size_t offset = size(q, b);
                if (is_not_end_of_line(q, run_size - offset))
                    return status::unexpected_char; // TODO: end_of_line function changed
                return out.set_value_end(offset, b);
            }
        }
        return status::expect_bytes;
    }

    template <>
    [[nodiscard]] inline status Parse::header<0>(u8_t *b, header_view &out, const std::size_t run_size) noexcept
    {
        const u8_t  *p = find_non_tchar<false>(b, run_size);
        size_t o = size(p, b);
        if HTTPVO_CXX17_LIKELY ((p == b) | (o == run_size))
            return status::expect_bytes;
        if HTTPVO_CXX17_UNLIKELY (p[0] != Character::Colon)
            return status::unexpected_char;
        out.set_name_end(o, nullptr);

        o = find_bad_char_in_value(b, o, run_size);
        if (o == run_size) [[unlikely]]
            return status::expect_bytes;
        if HTTPVO_CXX17_UNLIKELY (is_not_end_of_line(b + o, run_size - o))
            return status::unexpected_char;
        return out.set_value_end(o, reinterpret_cast<const u8_t *>(b));
    }
    #endif
} // NAMESPACE::HTTVO
#endif // HTTPVO_IMPLEMENTATION_SCALAR_HPP
