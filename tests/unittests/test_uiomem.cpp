/**
 * @file test_uiomem.cpp
 *
 * Tests for the UIO memory access library.
 */

/* Test framework includes */
#include <catch2/catch_test_macros.hpp>
#include <catch2/internal/catch_run_context.hpp>

/* Test includes */
#include <regex.h>
#include <climits>
#include <cstdint>
#include <cstring>

/* Library includes */
#include "uiomem.h"

#ifndef TEST_MEM_SIZE
#define TEST_MEM_SIZE 4096U
#endif

#ifndef TEST_RANGE_READ
#define TEST_RANGE_READ 0x100U
#endif
#define TEST_RANGE_READ_IDX_MAX (TEST_RANGE_READ / sizeof(unsigned int))

#define TEST_ADDR_FROM_SEED ((Catch::rngSeed() % TEST_MEM_SIZE) & ~0x3UL)

/**
 * Set up a uio_map_file backed by a user-provided memory buffer.
 *
 * @param effective_len  The user-addressable byte range starting at addr=0,
 *                       i.e. (total physical mapped size - offset).  The
 *                       helper derives map_len = effective_len + offset so
 *                       that the bounds checks in uio_device_read/write use
 *                       the correct total physical size.
 */
static void setup_map_file(struct uio_map_file *mf, volatile void *mem,
                           size_t effective_len, unsigned int offset = 0,
                           unsigned int no_maps = 1) {
    memset(mf, 0, sizeof(*mf));
    mf->uio_fd = -1;
    mf->map_virt_addr = mem;
    mf->map_len = effective_len + offset;   /* total physical mapped size */
    mf->map_idx = 0;
    mf->offset = offset;
    mf->dev.no_maps = no_maps;
    mf->dev.maps[0].size = effective_len + offset;
    mf->dev.maps[0].offset = offset;
}

TEST_CASE("uio_version_get_string", "[library_api]") {
    char string[8] = "";
    regex_t regex;

    SECTION("Err: short string") {
        REQUIRE(uio_version_get_string(string, 3) == -UIO_RET_RANGE_ERROR);
    }

    SECTION("Success") {
        REQUIRE(uio_version_get_string(string, 8) == UIO_RET_SUCCESS);

        REQUIRE(regcomp(&regex, "^[0-9]+\\.[0-9]+\\.[0-9]+$", REG_EXTENDED) == 0);
        REQUIRE(regexec(&regex, string, 0, nullptr, 0) == 0);

        regfree(&regex);
    }
}

TEST_CASE("uio_device_read", "[library_api]") {
    unsigned int mem[UIO_MAPS_MAX][TEST_MEM_SIZE / sizeof(unsigned int)] = {0U};
    struct uio_map_file map_f[UIO_MAPS_MAX] = {0};
    unsigned int value = 0U;
    unsigned int i = 0U;

    unsigned int test_value = 0x40404040U;
    unsigned long addr = TEST_ADDR_FROM_SEED;
    unsigned long addr_idx = addr / sizeof(unsigned int);

    for(i = 0U; i < UIO_MAPS_MAX; ++i) {
        mem[i][addr_idx] = test_value;
    }

    /* Set up 'map_f's for test */
    for(i = 0U; i < UIO_MAPS_MAX; ++i) {
        map_f[i].map_idx = i;
        map_f[i].map_virt_addr = &mem[i][0];
        map_f[i].map_len = TEST_MEM_SIZE;
    }

    SECTION("Err: unaligned address") {
        addr = 1U;
        for(i = 0U; i < UIO_MAPS_MAX; ++i) {
            REQUIRE(uio_device_read(&map_f[i], &addr, &value) == -UIO_RET_ADDRESS_UNALIGNED);
        }
    }

    SECTION("Err: NULL map_f") {
        REQUIRE(uio_device_read(nullptr, &addr, &value) == -UIO_RET_NULLPTR);
    }

    SECTION("Err: NULL addr") {
        REQUIRE(uio_device_read(&map_f[0], nullptr, &value) == -UIO_RET_NULLPTR);
    }

    SECTION("Err: NULL value") {
        REQUIRE(uio_device_read(&map_f[0], &addr, nullptr) == -UIO_RET_NULLPTR);
    }

    SECTION("Err: NULL map_virt_addr") {
        struct uio_map_file mf;
        setup_map_file(&mf, nullptr, TEST_MEM_SIZE);
        REQUIRE(uio_device_read(&mf, &addr, &value) == -UIO_RET_NULLPTR);
    }

    SECTION("Err: access range error") {
        addr = TEST_MEM_SIZE;
        REQUIRE(uio_device_read(&map_f[0], &addr, &value) == -UIO_RET_ACCESS_RANGE_ERROR);
    }

    SECTION("Err: access range off-by-one (last valid word succeeds)") {
        addr = TEST_MEM_SIZE - 4;
        mem[0][addr / 4] = 0xDEADBEEF;
        value = 0;
        REQUIRE(uio_device_read(&map_f[0], &addr, &value) == UIO_RET_SUCCESS);
        REQUIRE(value == 0xDEADBEEF);
    }

    SECTION("Err: access range off-by-one (one past last word fails)") {
        addr = TEST_MEM_SIZE;
        REQUIRE(uio_device_read(&map_f[0], &addr, &value) == -UIO_RET_ACCESS_RANGE_ERROR);
    }

    SECTION("Err: addr near SIZE_MAX (overflow guard)") {
        addr = SIZE_MAX - 2;
        addr = addr & ~0x3UL;
        REQUIRE(uio_device_read(&map_f[0], &addr, &value) == -UIO_RET_ACCESS_RANGE_ERROR);
    }

    SECTION("Err: out-of-range read does not modify output value") {
        value = 0x12345678;
        addr = TEST_MEM_SIZE;
        int ret = uio_device_read(&map_f[0], &addr, &value);
        REQUIRE(ret == -UIO_RET_ACCESS_RANGE_ERROR);
        REQUIRE(value == 0x12345678);
    }

    SECTION("Err: unaligned addr does not modify output value") {
        value = 0x12345678;
        addr = 3;
        int ret = uio_device_read(&map_f[0], &addr, &value);
        REQUIRE(ret == -UIO_RET_ADDRESS_UNALIGNED);
        REQUIRE(value == 0x12345678);
    }

    SECTION("Success") {
        for(i = 0U; i < UIO_MAPS_MAX; ++i) {
            value = 0U;
            REQUIRE(uio_device_read(&map_f[i], &addr, &value) == UIO_RET_SUCCESS);
            REQUIRE(value == test_value);
        }
    }

    SECTION("Success: read with non-zero offset") {
        const unsigned int buf_words = 32;
        unsigned int offset_mem[buf_words] = {0};
        struct uio_map_file mf;
        unsigned int offset_bytes = 16;
        size_t effective_len = (buf_words * sizeof(unsigned int)) - offset_bytes;

        setup_map_file(&mf, offset_mem, effective_len, offset_bytes);

        /* addr=0 with offset=16 reads mem[4] */
        offset_mem[4] = 0xFACEFACE;
        addr = 0;
        value = 0;
        REQUIRE(uio_device_read(&mf, &addr, &value) == UIO_RET_SUCCESS);
        REQUIRE(value == 0xFACEFACE);
    }

    SECTION("Err: read past end with non-zero offset") {
        const unsigned int buf_words = 32;
        unsigned int offset_mem[buf_words] = {0};
        struct uio_map_file mf;
        unsigned int offset_bytes = 16;
        size_t effective_len = (buf_words * sizeof(unsigned int)) - offset_bytes;

        setup_map_file(&mf, offset_mem, effective_len, offset_bytes);

        addr = effective_len;
        REQUIRE(uio_device_read(&mf, &addr, &value) == -UIO_RET_ACCESS_RANGE_ERROR);
    }

    SECTION("Success: read at last valid addr with non-zero offset") {
        const unsigned int buf_words = 32;
        unsigned int offset_mem[buf_words] = {0};
        struct uio_map_file mf;
        unsigned int offset_bytes = 16;
        size_t effective_len = (buf_words * sizeof(unsigned int)) - offset_bytes;

        setup_map_file(&mf, offset_mem, effective_len, offset_bytes);

        addr = effective_len - 4;
        unsigned int idx = (offset_bytes + addr) / 4;
        offset_mem[idx] = 0x99887766;
        value = 0;
        REQUIRE(uio_device_read(&mf, &addr, &value) == UIO_RET_SUCCESS);
        REQUIRE(value == 0x99887766);
    }
}

TEST_CASE("uio_device_read_range", "[library_api]") {
    unsigned int mem[UIO_MAPS_MAX][TEST_MEM_SIZE / sizeof(unsigned int)] = {0U};
    struct uio_map_file map_f[UIO_MAPS_MAX] = {0};
    unsigned int test_value[TEST_RANGE_READ_IDX_MAX] = {0U};
    unsigned int value[TEST_RANGE_READ_IDX_MAX] = {0U};
    unsigned int range = TEST_RANGE_READ;
    unsigned int i = 0U;

    unsigned long addr = TEST_ADDR_FROM_SEED;
    addr = (addr + range) < TEST_MEM_SIZE ? addr : (TEST_MEM_SIZE - TEST_RANGE_READ);
    unsigned long test_addr_idx = addr / sizeof(unsigned int);

    for(i = 0U; i < TEST_RANGE_READ_IDX_MAX; ++i) {
        test_value[i] = 0x40404040U + i;
    }

    for(i = 0U; i < UIO_MAPS_MAX; ++i) {
        memcpy(&mem[i][test_addr_idx], test_value, TEST_RANGE_READ);
    }

    /* Set up 'map_f's for test */
    for(i = 0U; i < UIO_MAPS_MAX; ++i) {
        map_f[i].map_idx = i;
        map_f[i].map_virt_addr = &mem[i][0];
        map_f[i].map_len = TEST_MEM_SIZE;
    }

    SECTION("Err: unaligned address") {
        addr = 1U;
        for(i = 0U; i < UIO_MAPS_MAX; ++i) {
            REQUIRE(uio_device_read_range(&map_f[0], &addr, range, value) == -UIO_RET_ADDRESS_UNALIGNED);
        }
    }

    SECTION("Err: unaligned length") {
        range = 1U;
        for(i = 0U; i < UIO_MAPS_MAX; ++i) {
            REQUIRE(uio_device_read_range(&map_f[0], &addr, range, value) == -UIO_RET_ADDRESS_UNALIGNED);
        }
    }

    SECTION("Err: NULL map_f") {
        REQUIRE(uio_device_read_range(nullptr, &addr, range, value) == -UIO_RET_NULLPTR);
    }

    SECTION("Err: NULL addr") {
        REQUIRE(uio_device_read_range(&map_f[0], nullptr, range, value) == -UIO_RET_NULLPTR);
    }

    SECTION("Err: NULL dst") {
        REQUIRE(uio_device_read_range(&map_f[0], &addr, range, nullptr) == -UIO_RET_NULLPTR);
    }

    SECTION("Err: NULL map_virt_addr") {
        unsigned int dst[4] = {0};
        struct uio_map_file mf;
        setup_map_file(&mf, nullptr, TEST_MEM_SIZE);
        REQUIRE(uio_device_read_range(&mf, &addr, range, dst) == -UIO_RET_NULLPTR);
    }

    SECTION("Err: access range error") {
        range = TEST_MEM_SIZE;
        REQUIRE(uio_device_read_range(&map_f[0], &addr, range, value) == -UIO_RET_ACCESS_RANGE_ERROR);
    }

    SECTION("Err: off-by-one (addr + len exactly at map_len succeeds)") {
        unsigned int full_mem[TEST_MEM_SIZE / sizeof(unsigned int)] = {0};
        struct uio_map_file mf;
        unsigned int dst[4] = {0};
        setup_map_file(&mf, full_mem, TEST_MEM_SIZE);

        addr = TEST_MEM_SIZE - 16;
        unsigned long len = 16;
        REQUIRE(uio_device_read_range(&mf, &addr, len, dst) == UIO_RET_SUCCESS);
    }

    SECTION("Err: off-by-one (addr + len one word past map_len fails)") {
        unsigned int full_mem[TEST_MEM_SIZE / sizeof(unsigned int)] = {0};
        struct uio_map_file mf;
        unsigned int dst[4] = {0};
        setup_map_file(&mf, full_mem, TEST_MEM_SIZE);

        addr = TEST_MEM_SIZE - 12;
        unsigned long len = 16;
        REQUIRE(uio_device_read_range(&mf, &addr, len, dst) == -UIO_RET_ACCESS_RANGE_ERROR);
    }

    SECTION("Err: addr + len integer overflow") {
        unsigned int full_mem[TEST_MEM_SIZE / sizeof(unsigned int)] = {0};
        struct uio_map_file mf;
        unsigned int dst[4] = {0};
        setup_map_file(&mf, full_mem, TEST_MEM_SIZE);

        addr = SIZE_MAX - 4;
        addr = addr & ~0x3UL;
        unsigned long len = 16;
        REQUIRE(uio_device_read_range(&mf, &addr, len, dst) == -UIO_RET_ACCESS_RANGE_ERROR);
    }

    SECTION("Err: huge len exceeding map") {
        unsigned int full_mem[TEST_MEM_SIZE / sizeof(unsigned int)] = {0};
        struct uio_map_file mf;
        unsigned int dst[4] = {0};
        setup_map_file(&mf, full_mem, TEST_MEM_SIZE);

        addr = 0;
        unsigned long len = TEST_MEM_SIZE + 4;
        len = len & ~0x3UL;
        REQUIRE(uio_device_read_range(&mf, &addr, len, dst) == -UIO_RET_ACCESS_RANGE_ERROR);
    }

    SECTION("Success: full map read") {
        unsigned int full_mem[TEST_MEM_SIZE / sizeof(unsigned int)] = {0};
        unsigned int dst_full[TEST_MEM_SIZE / sizeof(unsigned int)] = {0};
        struct uio_map_file mf;
        setup_map_file(&mf, full_mem, TEST_MEM_SIZE);

        addr = 0;
        unsigned long len = TEST_MEM_SIZE;
        REQUIRE(uio_device_read_range(&mf, &addr, len, dst_full) == UIO_RET_SUCCESS);
    }

    SECTION("Success: zero-length read") {
        unsigned int full_mem[TEST_MEM_SIZE / sizeof(unsigned int)] = {0};
        unsigned int dst_z[1] = {0};
        struct uio_map_file mf;
        setup_map_file(&mf, full_mem, TEST_MEM_SIZE);

        addr = 0;
        unsigned long len = 0;
        REQUIRE(uio_device_read_range(&mf, &addr, len, dst_z) == UIO_RET_SUCCESS);
    }

    SECTION("Success") {
        for(i = 0U; i < UIO_MAPS_MAX; ++i) {
            memset(value, 0U, TEST_RANGE_READ);
            REQUIRE(uio_device_read_range(&map_f[i], &addr, range, value) == UIO_RET_SUCCESS);
            for(unsigned int j = 0U; j < TEST_RANGE_READ_IDX_MAX; ++j) {
                REQUIRE(value[j] == test_value[j]);
            }
        }
    }
}

TEST_CASE("uio_device_write", "[library_api]") {
    unsigned int mem[UIO_MAPS_MAX][TEST_MEM_SIZE / sizeof(unsigned int)] = {0U};
    struct uio_map_file map_f[UIO_MAPS_MAX] = {0};
    unsigned int i = 0U;

    unsigned int test_value = 0x40404040U;
    unsigned long addr = TEST_ADDR_FROM_SEED;
    unsigned long addr_idx = addr / sizeof(unsigned int);

    /* Set up 'map_f's for test */
    for(i = 0U; i < UIO_MAPS_MAX; ++i) {
        map_f[i].map_idx = i;
        map_f[i].map_virt_addr = &mem[i][0];
        map_f[i].map_len = TEST_MEM_SIZE;
    }

    SECTION("Err: unaligned address") {
        addr = 1U;
        for(i = 0U; i < UIO_MAPS_MAX; ++i) {
            REQUIRE(uio_device_write(&map_f[i], &addr, &test_value) == -UIO_RET_ADDRESS_UNALIGNED);
        }
    }

    SECTION("Err: NULL map_f") {
        REQUIRE(uio_device_write(nullptr, &addr, &test_value) == -UIO_RET_NULLPTR);
    }

    SECTION("Err: NULL addr") {
        REQUIRE(uio_device_write(&map_f[0], nullptr, &test_value) == -UIO_RET_NULLPTR);
    }

    SECTION("Err: NULL value") {
        REQUIRE(uio_device_write(&map_f[0], &addr, nullptr) == -UIO_RET_NULLPTR);
    }

    SECTION("Err: NULL map_virt_addr") {
        struct uio_map_file mf;
        setup_map_file(&mf, nullptr, TEST_MEM_SIZE);
        REQUIRE(uio_device_write(&mf, &addr, &test_value) == -UIO_RET_NULLPTR);
    }

    SECTION("Err: access range error") {
        addr = TEST_MEM_SIZE;
        REQUIRE(uio_device_write(&map_f[0], &addr, &test_value) == -UIO_RET_ACCESS_RANGE_ERROR);
    }

    SECTION("Err: access range off-by-one (last valid word succeeds)") {
        addr = TEST_MEM_SIZE - 4;
        unsigned int val = 0xCAFEBABE;
        REQUIRE(uio_device_write(&map_f[0], &addr, &val) == UIO_RET_SUCCESS);
        REQUIRE(mem[0][addr / 4] == 0xCAFEBABE);
    }

    SECTION("Err: access range off-by-one (one past last word fails)") {
        addr = TEST_MEM_SIZE;
        unsigned int val = 0xCAFEBABE;
        REQUIRE(uio_device_write(&map_f[0], &addr, &val) == -UIO_RET_ACCESS_RANGE_ERROR);
    }

    SECTION("Err: addr near SIZE_MAX (overflow guard)") {
        addr = SIZE_MAX - 2;
        addr = addr & ~0x3UL;
        unsigned int val = 0x41414141;
        REQUIRE(uio_device_write(&map_f[0], &addr, &val) == -UIO_RET_ACCESS_RANGE_ERROR);
    }

    SECTION("Err: out-of-range write does not corrupt memory") {
        addr = TEST_MEM_SIZE;
        unsigned int val = 0xDEADDEAD;
        int ret = uio_device_write(&map_f[0], &addr, &val);
        REQUIRE(ret == -UIO_RET_ACCESS_RANGE_ERROR);
        REQUIRE(mem[0][TEST_MEM_SIZE / sizeof(unsigned int) - 1] == 0);
    }

    SECTION("Success: write with non-zero offset") {
        const unsigned int buf_words = 32;
        unsigned int offset_mem[buf_words] = {0};
        struct uio_map_file mf;
        unsigned int offset_bytes = 16;
        size_t effective_len = (buf_words * sizeof(unsigned int)) - offset_bytes;

        setup_map_file(&mf, offset_mem, effective_len, offset_bytes);

        addr = 0;
        unsigned int val = 0xBEEFBEEF;
        REQUIRE(uio_device_write(&mf, &addr, &val) == UIO_RET_SUCCESS);
        REQUIRE(offset_mem[4] == 0xBEEFBEEF);
    }

    SECTION("Success") {
        for(i = 0U; i < UIO_MAPS_MAX; ++i) {
            REQUIRE(uio_device_write(&map_f[i], &addr, &test_value) == UIO_RET_SUCCESS);
            REQUIRE(mem[i][addr_idx] == test_value);
        }
    }
}

TEST_CASE("uio_device_open", "[library_api]") {
    struct uio_map_file mf;
    memset(&mf, 0, sizeof(mf));

    SECTION("Err: NULL map_f") {
        REQUIRE(uio_device_open(nullptr, 0, 0) == -UIO_RET_NULLPTR);
    }

    SECTION("Err: map_idx == UIO_MAPS_MAX") {
        mf.dev.no_maps = 2;
        REQUIRE(uio_device_open(&mf, 0, UIO_MAPS_MAX) == -UIO_RET_RANGE_ERROR);
    }

    SECTION("Err: map_idx > UIO_MAPS_MAX") {
        mf.dev.no_maps = 2;
        REQUIRE(uio_device_open(&mf, 0, UIO_MAPS_MAX + 10) == -UIO_RET_RANGE_ERROR);
    }

    SECTION("Err: map_idx >= no_maps (within UIO_MAPS_MAX)") {
        mf.dev.no_maps = 2;
        REQUIRE(uio_device_open(&mf, 0, 2) == -UIO_RET_RANGE_ERROR);
    }

    SECTION("Err: map_idx == 1 with no_maps == 1") {
        mf.dev.no_maps = 1;
        REQUIRE(uio_device_open(&mf, 0, 1) == -UIO_RET_RANGE_ERROR);
    }

    SECTION("Err: map_idx == UIO_MAPS_MAX - 1 with no_maps == 1") {
        mf.dev.no_maps = 1;
        REQUIRE(uio_device_open(&mf, 0, UIO_MAPS_MAX - 1) == -UIO_RET_RANGE_ERROR);
    }

    SECTION("map_idx within range but device not present returns file error") {
        mf.uio_fd = -1;
        mf.dev.no_maps = 2;
        mf.dev.maps[0].size = TEST_MEM_SIZE;
        int ret = uio_device_open(&mf, UINT_MAX, 0);
        REQUIRE(ret == -UIO_RET_FILE_NOT_OPENED);
    }
}

TEST_CASE("uio_device_close", "[library_api]") {
    SECTION("NULL map_f should not crash") {
        uio_device_close(nullptr);
        REQUIRE(true);
    }

    SECTION("Uninitialized fd=-1 and NULL virt_addr should not crash") {
        struct uio_map_file mf;
        memset(&mf, 0, sizeof(mf));
        mf.uio_fd = -1;
        mf.map_virt_addr = nullptr;
        mf.map_len = 0;

        uio_device_close(&mf);

        REQUIRE(mf.uio_fd == -1);
        REQUIRE(mf.map_virt_addr == nullptr);
        REQUIRE(mf.map_idx == 0);
    }

    SECTION("After close, fd should be -1 (not 0/stdin)") {
        struct uio_map_file mf;
        memset(&mf, 0, sizeof(mf));
        mf.uio_fd = -1;
        mf.map_virt_addr = nullptr;

        uio_device_close(&mf);
        REQUIRE(mf.uio_fd == -1);
    }
}

TEST_CASE("uio_device_get", "[library_api]") {
    SECTION("Err: NULL device pointer") {
        REQUIRE(uio_device_get(0, nullptr) == -UIO_RET_NULLPTR);
    }
}

TEST_CASE("uio_device_list", "[library_api]") {
    SECTION("Err: NULL devices pointer") {
        REQUIRE(uio_device_list(nullptr, 10) == -UIO_RET_NULLPTR);
    }

    SECTION("Err: zero length") {
        struct uio_device dev;
        REQUIRE(uio_device_list(&dev, 0) == -UIO_RET_RANGE_ERROR);
    }

    SECTION("Err: negative length") {
        struct uio_device dev;
        REQUIRE(uio_device_list(&dev, -1) == -UIO_RET_RANGE_ERROR);
    }
}

TEST_CASE("uio_device_find_idx", "[library_api]") {
    SECTION("Err: empty string") {
        char empty[] = "";
        REQUIRE(uio_device_find_idx(empty) == -UIO_RET_EMPTY_STRING);
    }
}
