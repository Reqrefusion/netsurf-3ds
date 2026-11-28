/*
 * Small libc compatibility shims for the FFmpeg static libraries on
 * devkitARM. FFmpeg's network helper references the BSD byte-order
 * functions, but the 3DS newlib does not provide them as linkable symbols.
 */
#include <stdint.h>

uint32_t ntohl(uint32_t v)
{
    return __builtin_bswap32(v);
}

uint32_t htonl(uint32_t v)
{
    return __builtin_bswap32(v);
}

uint16_t ntohs(uint16_t v)
{
    return (uint16_t)__builtin_bswap16(v);
}

uint16_t htons(uint16_t v)
{
    return (uint16_t)__builtin_bswap16(v);
}
