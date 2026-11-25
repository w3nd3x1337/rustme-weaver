#pragma once
#include <array>
#include <cstdint>
#include <cstring>

namespace internal_client::encoded_numbers {
inline uint32_t rotate_right32(uint32_t value,unsigned shift){shift&=31;return shift?((value>>shift)|(value<<(32-shift))):value;}
inline uint64_t rotate_right(uint64_t value,unsigned shift) {
    shift&=63;
    return shift?((value>>shift)|(value<<(64-shift))):value;
}
inline double decoded_double(uint64_t value,unsigned shift) {
    value=rotate_right(value,shift);
    double result{};
    std::memcpy(&result,&value,sizeof(result));
    return result;
}
inline uint64_t join(uint32_t low,uint32_t high) {
    return static_cast<uint64_t>(low)|(static_cast<uint64_t>(high)<<32);
}
inline int key_code_20261122(uint32_t value) {
    return static_cast<int>((value>>20)|(value<<12));
}
inline float decoded_float(uint32_t value,unsigned shift) {
    shift&=31;if(shift)value=(value>>shift)|(value<<(32-shift));
    float result{};std::memcpy(&result,&value,sizeof(result));return result;
}
inline uint32_t encoded_float(float value,unsigned shift) {
    uint32_t bits{};std::memcpy(&bits,&value,sizeof(bits));
    shift&=31;return shift?((bits<<shift)|(bits>>(32-shift))):bits;
}
inline std::array<double,6> bounds_20261122(uint32_t n237,uint32_t n237h,uint64_t n238,
                                         uint64_t n239,uint64_t n240,uint32_t n241,
                                         uint32_t n241h,uint64_t n242) {
    return {decoded_double(join(n237,n237h),61),decoded_double(n238,47),
            decoded_double(n239,3),decoded_double(n240,55),
            decoded_double(join(n241,n241h),41),decoded_double(n242,28)};
}
}
