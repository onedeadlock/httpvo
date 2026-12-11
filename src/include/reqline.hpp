#ifndef HTTPVO_REQLINE_HPP
#define HTTPVO_REQLINE_HPP
#include "definition.hpp"

namespace httpvo
{
    struct ReqLine
    {
        std::size_t method, url; // or message
        u8_t stat, version;
        std::size_t setmethod(const std::size_t len)
        { return method = len; }
        std::size_t seturl(const std::size_t len)
        { return url = len; }
        std::size_t setmessage(const std::size_t len)
        { return seturl(len); }
        int minor_version(void)
        { return version; }
    };
}

#endif // HTTPVO_REQLINE_HPP