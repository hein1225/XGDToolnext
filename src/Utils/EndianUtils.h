#ifndef _ENDIAN_UTILS_H_
#define _ENDIAN_UTILS_H_

#include <cstdint>

namespace EndianUtils {

    // The previous implementation was `((1 << 24) & 0x01000000) != 0`, which is
    // a compile-time constant 0x01000000 != 0 and therefore always true on
    // every platform. That made little_16/little_32 byte-swap on little-endian
    // hosts, so every value written by them came out big-endian: XISO root
    // sectors, volume sizes, and anything else built from Xiso::Header.
    // Test the low byte of a multi-byte value instead.
    inline bool is_big_endian()
    {
        const uint16_t probe = 0x0001;
        return *reinterpret_cast<const uint8_t*>(&probe) == 0;
    }

    void big_16(uint16_t &value);    // Only swaps if sys is little endian
    void big_32(uint32_t &value);    // Only swaps if sys is little endian
    void little_16(uint16_t &value); // Only swaps if sys is big endian
    void little_32(uint32_t &value); // Only swaps if sys is big endian
    void swap_endian(uint32_t &value);
    void swap_endian(uint16_t &value);
    
};

#endif // _ENDIAN_UTILS_H_
