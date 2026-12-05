#pragma once

// checks for structures that go over the wire (or into the server's memory checks) byte for byte
// sa-mp 0.3.7 is x86 msvc: little-endian, 8 bit bytes, ieee floats, #pragma pack(1) records
// any port (x64, arm, clang/gcc) has to keep every NET_WIRE_* assert below and in the wire headers passing

#include <stdint.h>
#include <stddef.h>
#include <limits.h>

#include <limits>
#include <type_traits>

#include <RakNetDefines.h>

// raknet must copy host bytes (sa-mp's bitstreams carry little-endian values, never network order)
#ifndef __BITSTREAM_NATIVE_END
#error "raknet without __BITSTREAM_NATIVE_END byte-swaps every value, sa-mp's wire is little-endian"
#endif

// the one endianness check: wire structs are memcpy'd and bitstream Read/Write(T) copies host bytes
#if defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64) || defined(_M_ARM) || defined(_M_ARM64))
#define NET_WIRE_LITTLE_ENDIAN 1
#elif defined(__BYTE_ORDER__) && defined(__ORDER_LITTLE_ENDIAN__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
#define NET_WIRE_LITTLE_ENDIAN 1
#else
#error "sa-mp wire structs are copied raw, this target must be little-endian (or byte-swap every wire field)"
#endif

static_assert(CHAR_BIT == 8, "wire bytes are 8 bits");
static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559, "wire floats are ieee 754 single");
static_assert(sizeof(int32_t) == 4 && sizeof(uint32_t) == 4 && sizeof(uint16_t) == 2, "fixed width ints");

// size of a wire record plus raw-copy safety (no vtable, no padding games from non standard layout)
#define NET_WIRE_SIZE(T, n)                                                                                           \
    static_assert(sizeof(T) == (n), #T " wire size");                                                                 \
    static_assert(std::is_trivially_copyable<T>::value, #T " is copied raw");                                         \
    static_assert(std::is_standard_layout<T>::value, #T " needs a fixed member layout")

#define NET_WIRE_OFFSET(T, field, n) static_assert(offsetof(T, field) == (n), #T "::" #field " wire offset")

// a layout the server reads raw from game memory (ClientCheck): only fixed on 32 bit gta_sa
#define NET_GAME_SIZE(T, n) static_assert(sizeof(T) == (n), #T " gta_sa layout")
