#include <catch2/catch_test_macros.hpp>
#include "deconz/buffer_helper.h"

TEST_CASE( "get_u64_le_n reads nbytes little-endian bytes", "[buffer_helper]" )
{
    const uint8_t wire[8] = { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x88 };
    uint64_t value = 0;

    REQUIRE(get_u64_le_n(wire, &value, 3) == wire + 3);
    REQUIRE(value == UINT64_C(0x030201));

    REQUIRE(get_u64_le_n(wire, &value, 8) == wire + 8);
    REQUIRE(value == UINT64_C(0x8807060504030201));
}

TEST_CASE( "put_u64_le_n writes the low nbytes of the value little-endian", "[buffer_helper]" )
{
    const uint64_t value = (uint64_t)INT64_C(-3);
    uint8_t wire[4] = { 0, 0, 0, 0xAA };

    REQUIRE(put_u64_le_n(wire, &value, 3) == wire + 3);
    REQUIRE(wire[0] == 0xFD);
    REQUIRE(wire[1] == 0xFF);
    REQUIRE(wire[2] == 0xFF);
    REQUIRE(wire[3] == 0xAA);
}

TEST_CASE( "put_u64_le_n and get_u64_le_n refuse nbytes outside 1 to 8", "[buffer_helper]" )
{
    const uint64_t value = 1;
    uint8_t wire[9] = { 0 };
    uint64_t out = 0;

    REQUIRE(put_u64_le_n(wire, &value, 0) == nullptr);
    REQUIRE(put_u64_le_n(wire, &value, 9) == nullptr);
    REQUIRE(get_u64_le_n(wire, &out, 0) == nullptr);
    REQUIRE(get_u64_le_n(wire, &out, 9) == nullptr);
}

TEST_CASE( "sign_extend_s64 treats the top bit of nbytes as the sign", "[buffer_helper]" )
{
    REQUIRE(sign_extend_s64(0xFFFFFD, 3) == -3);
    REQUIRE(sign_extend_s64(0x800000, 3) == -8388608);
    REQUIRE(sign_extend_s64(0x7FFFFF, 3) == 8388607);
    REQUIRE(sign_extend_s64(UINT64_C(0x8807060504030201), 8) == (int64_t)UINT64_C(0x8807060504030201));
}

TEST_CASE( "Signed limits of every width survive a round trip", "[buffer_helper]" )
{
    for (unsigned nbytes = 1; nbytes < 8; nbytes++)
    {
        const int64_t max = (INT64_C(1) << (nbytes * 8 - 1)) - 1;
        const int64_t values[] = { 0, 1, -1, max, -max - 1 };

        for (int64_t expected : values)
        {
            const uint64_t value = (uint64_t)expected;
            uint64_t raw = 0;
            uint8_t wire[8] = { 0 };

            put_u64_le_n(wire, &value, nbytes);
            get_u64_le_n(wire, &raw, nbytes);
            REQUIRE(sign_extend_s64(raw, nbytes) == expected);
        }
    }
}
