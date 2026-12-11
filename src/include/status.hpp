#include "definition.hpp"

namespace httpvo 
{
    struct status
    {
        enum : int {
            // state
            PARTIAL     =  1,
            COMPLETE    =  0,
            // error
            UNEXPECTED_ERROR = -1,
            EXPECTED_EOL     = -2,
            UNEXPECTED_CHAR  = -3,
            BAD_WHITESPACE   = -4,
            // info
            excess           =  0,
            unrecognized     =  0
        };

        int stat; std::size_t offset;
        constexpr status(const int s=0, const size_t o=0) : stat{s}, offset{o} {}
        constexpr operator int(void) const { return stat; }

        template<typename T>
        inline static std::size_t getoffset(T e, T const s = 0)
        { return e - s; }
        template<typename T>
        inline static status multispace(T e, T const s = 0)
        { return {(setup::allow_multispace ? PARTIAL : BAD_WHITESPACE), getoffset(e, s)}; }
        template<typename T>
        inline static status partial(T e, T const s = 0)
        { return {PARTIAL, getoffset(e, s)}; }
        template<typename T>
        inline static status unexpected_char(T e, T const s = 0)
        { return {UNEXPECTED_CHAR, getoffset(e, s)}; }

        static status error(const int status, const std::size_t offset)
        {
            return {status, offset};
        }
    };
}