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

    SECTION("Err: access range error") {
        addr = TEST_MEM_SIZE;
        REQUIRE(uio_device_read(&map_f[i], &addr, &value) == -UIO_RET_ACCESS_RANGE_ERROR);
    }

    SECTION("Success") {
        for(i = 0U; i < UIO_MAPS_MAX; ++i) {
            value = 0U;
            REQUIRE(uio_device_read(&map_f[i], &addr, &value) == UIO_RET_SUCCESS);
            REQUIRE(value == test_value);
        }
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

    SECTION("Err: access range error") {
        range = TEST_MEM_SIZE;
        REQUIRE(uio_device_read_range(&map_f[0], &addr, range, value) == -UIO_RET_ACCESS_RANGE_ERROR);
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

    SECTION("Err: access range error") {
        addr = TEST_MEM_SIZE;
        REQUIRE(uio_device_write(&map_f[i], &addr, &test_value) == -UIO_RET_ACCESS_RANGE_ERROR);
    }

    SECTION("Success") {
        for(i = 0U; i < UIO_MAPS_MAX; ++i) {
            REQUIRE(uio_device_write(&map_f[i], &addr, &test_value) == UIO_RET_SUCCESS);
            REQUIRE(mem[i][addr_idx] == test_value);
        }
    }
}