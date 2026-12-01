#include <doctest/doctest.h>
#include "cartridge.h"
#include "test_helpers.h"

#include <filesystem>

TEST_CASE("Cartridge: an unloaded cartridge reads 0xFF everywhere") {
    Cartridge cart;
    CHECK(cart.size() == 0);
    CHECK(cart.read(0x0000) == 0xFF);
    CHECK(cart.read(0x7FFF) == 0xFF);
}

TEST_CASE("Cartridge: load() fails on a missing file") {
    Cartridge cart;
    CHECK_FALSE(cart.load("this/file/does/not/exist.gb"));
}

TEST_CASE("Cartridge: load() rejects a file smaller than the header") {
    // The header ends at 0x014F, so 0x14F bytes is one byte too short.
    std::string path = write_temp_file("emu-gb-test-too-small.gb", std::vector<uint8_t>(0x14F));
    Cartridge cart;
    CHECK_FALSE(cart.load(path));
    std::filesystem::remove(path);
}

TEST_CASE("Cartridge: load() keeps every byte of the file") {
    std::string path = write_temp_file("emu-gb-test-numbered.gb", make_numbered_rom());
    Cartridge cart;
    REQUIRE(cart.load(path));
    CHECK(cart.size() == 0x8000);
    CHECK(cart.read(0x0000) == 0x00);
    CHECK(cart.read(0x0134) == 0x34);
    CHECK(cart.read(0x7FFF) == 0xFF);
    // Past the end of the file: no crash, 0xFF like an empty bus line.
    CHECK(cart.read(0x8000) == 0xFF);
    std::filesystem::remove(path);
}
