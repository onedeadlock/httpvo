#ifndef HTTPVO_SIMD_HPP
#define HTTPVO_SIMD_HPP
#include "../../include/definition.hpp"
#include "../../include/constants.hpp"
#include "../../include/bits.hpp"
#include "../../include/tables.hpp"

namespace httpvo::simd
{
     template<int W>
     struct Width { static constexpr int N = W; };

     struct simd0_tag  : Width<1> {};
     struct simd8_tag  : Width<8> {};
     struct simd16_tag : Width<16>{};
     struct simd32_tag : Width<32>{};

     using scalar = simd0_tag;

     template <class T>
     struct simdv;

     template <class... Ts>
     struct SIMD_IMPLEMENTATION_SET{};
     template <bool...>
     struct BOOL_SET;
     template <class T, class Ts = void>
     struct IS_SIMD;

     using SIMD_SET = SIMD_IMPLEMENTATION_SET<simdv<simd0_tag>, simdv<simd8_tag>, simdv<simd16_tag>, simdv<simd32_tag>>;

     template <class T>
     using REMOVE_CVREF_T = typename std::remove_cv<typename std::remove_reference<T>::type>::type;
     template <bool... Bs>
     using ANY_OF_T = std::integral_constant<bool, not std::is_same<BOOL_SET<false, Bs...>, BOOL_SET<Bs..., false>>::value>;
     template <class T, class... Ts>
     struct IS_SIMD <T, SIMD_IMPLEMENTATION_SET<Ts...>> : ANY_OF_T<std::is_same<REMOVE_CVREF_T<T>, Ts>::value...>{};
     template <class T>
     using is_simd = IS_SIMD<T, SIMD_SET>;

     constexpr u8_t WIDTH_SELECT[8]{31, 63, 15, 0, 31};
     constexpr u8_t MASK_SELECT [8]{0xff, 0xaa, 0, 0x88, 0, 0, 0, 0x80};

     template<int I, int N>
     constexpr mask_t make_mask(const int n)
     {
          // unset high n bits
          if HTTPVO_CXX17_CONSTEXPR (I)
               return constant::cff >> n * N;
          // unset low n bits
          else return constant::cff << n * N;
     }

     template<int N>
     constexpr int mask_width(void)
     {
          static_assert(N > 0 and N <= 64 and bits::is_power_of_two(N));
          return static_cast<int>(WIDTH_SELECT[N >> 3]);
     }

     template<int N>
     constexpr int mask_nwidth(void)
     {
          return (mask_width<N>() + 1) >> 3;
     }

     template <typename T, T width, T splat>
     constexpr typename std::make_unsigned<T>::type mask_fill(void)
     {
          static_assert(std::is_integral<T>() and not std::is_same<T, bool>());
          // fill & mask
          using U = typename std::make_unsigned<T>::type;
          return static_cast<U>((1ULL << mask_width<width>()) - 1) & static_cast<U>(MASK_SELECT[splat - 1] * constant::c01);
     }

     template<typename T>
     forceinline T& setvar(T& lhs, const T& rhs)
     {
          return lhs = rhs;
     }

     template <class T>
     inline const u8_t * find(const u8_t *b, const u8_t * const e)
     {
          auto ok = [](const mask_t m, const u8_t * const b, size_t& o)
          { return m and T::ok(setvar<size_t>(o, T::offset(m, b))); };
          // :: assumes e - b >= T::width
          const u8_t * const s = e - T::width;
          size_t o = 0;
          for (; b < s; b += T::width)
          {
               if (ok(T::find(b), b, o))
                    return b + o;
          }
          // We have T::width bytes here. We mask it to prevent failure overlapped read from the loop or elsewhere.
          const mask_t m = T::find(s) & make_mask<0, mask_nwidth<T::width>()>(static_cast<std::size_t>(b - s));
          if (ok(m, s, o))
               return s + o;
          else return e;
     }

     template<class T>
     struct Common
     {
          static_assert(is_simd<T>() and T::N != 1);
          struct Shared
          {
               static constexpr size_t width = T::N;
               forceinline static std::size_t offset(mask_t x, const u8_t * const b=nullptr)
               { return T::countzero(x); };
               forceinline static bool ok(const std::size_t)
               { return true; };
          };

          struct non_print_char : Shared
          {
               forceinline static mask_t find(const u8_t *const b)
               { return T(b).is_not_print_char(); }
          };

          struct non_url_char   : Shared
          {
               forceinline static mask_t find(const u8_t *const b)
               { return T(b).template off_range<0x21, 0x7e>(); }
          };

          struct non_tchar      : Shared
          {
               forceinline static mask_t find(const u8_t *const b)
               { return T(b).is_not_tchar(); }
          };

          struct non_space_char : Shared
          {
               forceinline static mask_t find(const u8_t *const b)
               { return T(b).is_not_space(); }
          };
     };
}
#endif // HTTPVO_SIMD_IMPLEMENTAION_HPP