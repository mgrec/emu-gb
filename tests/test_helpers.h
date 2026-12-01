#pragma once
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

// Writes bytes to a file in the system temp folder and returns its path.
// Tests use it to build small fake ROMs: real ROMs are never in the repo.
inline std::string write_temp_file(const std::string& name, const std::vector<uint8_t>& bytes) {
    std::filesystem::path path = std::filesystem::temp_directory_path() / name;
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char*>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));
    return path.string();
}

// A fake 32 KiB ROM filled with zeros, with `program` copied at 0x0100,
// the address where the CPU starts (right after the boot ROM).
inline std::vector<uint8_t> make_rom_with_program(const std::vector<uint8_t>& program) {
    std::vector<uint8_t> rom(0x8000);
    for (std::size_t i = 0; i < program.size(); i++) {
        rom[0x0100 + i] = program[i];
    }
    return rom;
}

// A fake 32 KiB ROM where each byte holds the low 8 bits of its own address,
// so a read at any address tells which byte was actually returned.
inline std::vector<uint8_t> make_numbered_rom() {
    std::vector<uint8_t> rom(0x8000);
    for (std::size_t i = 0; i < rom.size(); i++) {
        rom[i] = static_cast<uint8_t>(i & 0xFF);
    }
    return rom;
}
