#include <doctest/doctest.h>
#include "cpu.h"
#include "test_helpers.h"

#include <filesystem>
#include <string>

// Each test writes a tiny program at 0x0100 (where the CPU starts),
// loads it as a cartridge and runs it one instruction at a time.
// 0xD3 is used as "end of program": it does not exist on the Game Boy CPU,
// so it will always be an unknown opcode.

TEST_CASE("CPU: state() gives the Gameboy Doctor line, starting from the post-boot registers") {
    // The same first bytes as most cartridges: NOP, then JP 0150.
    std::string path = write_temp_file("emu-gb-test-cpu-state.gb",
                                       make_rom_with_program({0x00, 0xC3, 0x50, 0x01}));
    Cartridge cart;
    REQUIRE(cart.load(path));
    Bus bus(cart);
    Cpu cpu(bus);
    CHECK(cpu.state() ==
          "A:01 F:B0 B:00 C:13 D:00 E:D8 H:01 L:4D SP:FFFE PC:0100 PCMEM:00,C3,50,01");
    cpu.step(); // NOP
    CHECK(cpu.state() ==
          "A:01 F:B0 B:00 C:13 D:00 E:D8 H:01 L:4D SP:FFFE PC:0101 PCMEM:C3,50,01,00");
    cpu.step(); // JP 0150
    CHECK(cpu.state() ==
          "A:01 F:B0 B:00 C:13 D:00 E:D8 H:01 L:4D SP:FFFE PC:0150 PCMEM:00,00,00,00");
    std::filesystem::remove(path);
}

TEST_CASE("CPU: NOP takes 4 cycles") {
    std::string path = write_temp_file("emu-gb-test-cpu-nop.gb", make_rom_with_program({0x00}));
    Cartridge cart;
    REQUIRE(cart.load(path));
    Bus bus(cart);
    Cpu cpu(bus);
    CHECK(cpu.step() == 4);
    std::filesystem::remove(path);
}

TEST_CASE("CPU: an unknown opcode stops the CPU") {
    std::string path = write_temp_file("emu-gb-test-cpu-unknown.gb", make_rom_with_program({0xD3}));
    Cartridge cart;
    REQUIRE(cart.load(path));
    Bus bus(cart);
    Cpu cpu(bus);
    CHECK(cpu.step() == 0);
    std::filesystem::remove(path);
}

TEST_CASE("CPU: JP nn jumps to a little-endian address and takes 16 cycles") {
    // 0100: JP 0110 (C3 10 01), with the end marker right after it:
    // if the jump fails, the CPU stops at 0103 instead of reaching 0110.
    std::vector<uint8_t> rom = make_rom_with_program({0xC3, 0x10, 0x01, 0xD3});
    rom[0x0110] = 0x00; // NOP
    rom[0x0111] = 0xD3; // end marker
    std::string path = write_temp_file("emu-gb-test-cpu-jp.gb", rom);
    Cartridge cart;
    REQUIRE(cart.load(path));
    Bus bus(cart);
    Cpu cpu(bus);
    CHECK(cpu.step() == 16); // JP 0110
    CHECK(cpu.step() == 4);  // NOP at 0110: the jump landed
    CHECK(cpu.step() == 0);  // end marker at 0111
    std::filesystem::remove(path);
}

TEST_CASE("CPU: instructions run one after the other") {
    // NOP, NOP, then the end marker: fetch() must move PC forward each time.
    std::string path =
        write_temp_file("emu-gb-test-cpu-sequence.gb", make_rom_with_program({0x00, 0x00, 0xD3}));
    Cartridge cart;
    REQUIRE(cart.load(path));
    Bus bus(cart);
    Cpu cpu(bus);
    CHECK(cpu.step() == 4);
    CHECK(cpu.step() == 4);
    CHECK(cpu.step() == 0);
    std::filesystem::remove(path);
}

// --- Helpers for the instruction tests ---------------------------------------

namespace {

// A cartridge holding `program` at 0x0100, plugged into a bus and a CPU.
struct Machine {
    Cartridge cart;
    Bus bus{cart};
    Cpu cpu{bus};

    explicit Machine(const std::vector<uint8_t>& program) {
        std::string path =
            write_temp_file("emu-gb-test-cpu-machine.gb", make_rom_with_program(program));
        REQUIRE(cart.load(path));
        std::filesystem::remove(path);
    }

    // Runs `count` instructions and returns the cycles of the last one.
    int run(int count) {
        int cycles = 0;
        for (int i = 0; i < count; i++) {
            cycles = cpu.step();
        }
        return cycles;
    }

    // Reads one register from the Gameboy Doctor line, e.g. reg("B") -> "42".
    std::string reg(const std::string& name) const {
        std::string line = " " + cpu.state();
        std::size_t start = line.find(" " + name + ":") + name.size() + 2;
        return line.substr(start, line.find(' ', start) - start);
    }
};

} // namespace

// --- LD instructions ----------------------------------------------------------

TEST_CASE("CPU: LD rr, n16 loads register pairs") {
    // LD BC, 1234 / LD SP, C0DE
    Machine m({0x01, 0x34, 0x12, 0x31, 0xDE, 0xC0});
    CHECK(m.run(1) == 12);
    CHECK(m.reg("B") == "12");
    CHECK(m.reg("C") == "34");
    CHECK(m.run(1) == 12);
    CHECK(m.reg("SP") == "C0DE");
}

TEST_CASE("CPU: LD r, n8 loads every register") {
    // LD B,B1 / LD C,C1 / LD D,D1 / LD E,E1 / LD H,C0 / LD L,10 / LD A,A1 / LD [HL],99
    Machine m({0x06, 0xB1, 0x0E, 0xC1, 0x16, 0xD1, 0x1E, 0xE1, 0x26, 0xC0, 0x2E, 0x10, 0x3E, 0xA1,
               0x36, 0x99});
    CHECK(m.run(7) == 8);
    CHECK(m.reg("B") == "B1");
    CHECK(m.reg("C") == "C1");
    CHECK(m.reg("D") == "D1");
    CHECK(m.reg("E") == "E1");
    CHECK(m.reg("H") == "C0");
    CHECK(m.reg("L") == "10");
    CHECK(m.reg("A") == "A1");
    CHECK(m.run(1) == 12);
    CHECK(m.bus.read(0xC010) == 0x99);
}

TEST_CASE("CPU: LD r, r' copies between every register and [HL] (0x40-0x7F)") {
    // Index used by the opcode bits: 0=B 1=C 2=D 3=E 4=H 5=L 6=[HL] 7=A
    const std::string names[8] = {"B", "C", "D", "E", "H", "L", "[HL]", "A"};
    // Values loaded before each copy. HL = C000 points into WRAM, which holds 99.
    const uint8_t values[8] = {0xB1, 0xC1, 0xD1, 0xE1, 0xC0, 0x00, 0x99, 0xA1};

    for (int opcode = 0x40; opcode <= 0x7F; opcode++) {
        if (opcode == 0x76) {
            continue; // HALT, not a copy
        }
        int dest = (opcode >> 3) & 7;
        int src = opcode & 7;
        CAPTURE(opcode);

        // LD B,B1 / LD C,C1 / LD D,D1 / LD E,E1 / LD A,A1 / LD H,C0 / LD L,00 / LD [HL],99 / opcode
        Machine m({0x06, 0xB1, 0x0E, 0xC1, 0x16, 0xD1, 0x1E, 0xE1, 0x3E, 0xA1, 0x26, 0xC0, 0x2E,
                   0x00, 0x36, 0x99, static_cast<uint8_t>(opcode)});
        m.run(8);
        int cycles = m.run(1);

        CHECK(cycles == ((dest == 6 || src == 6) ? 8 : 4));
        if (dest == 6) {
            CHECK(m.bus.read(0xC000) == values[src]);
        } else {
            uint8_t got = static_cast<uint8_t>(std::stoi(m.reg(names[dest]), nullptr, 16));
            CHECK(got == values[src]);
        }
    }
}

TEST_CASE("CPU: LD between A and memory pointed by BC, DE and HL+") {
    // LD BC,C010 / LD A,5A / LD [BC],A / LD A,00 / LD A,[BC]
    // LD DE,C010 / LD A,00 / LD A,[DE]
    // LD HL,C0FF / LD A,77 / LD [HL+],A
    Machine m({0x01, 0x10, 0xC0, 0x3E, 0x5A, 0x02, 0x3E, 0x00, 0x0A, 0x11, 0x10,
               0xC0, 0x3E, 0x00, 0x1A, 0x21, 0xFF, 0xC0, 0x3E, 0x77, 0x22});
    CHECK(m.run(3) == 8);
    CHECK(m.bus.read(0xC010) == 0x5A);
    CHECK(m.run(2) == 8);
    CHECK(m.reg("A") == "5A");
    CHECK(m.run(3) == 8);
    CHECK(m.reg("A") == "5A");
    CHECK(m.run(3) == 8);
    CHECK(m.bus.read(0xC0FF) == 0x77);
    CHECK(m.reg("H") == "C1"); // HL went from C0FF to C100
    CHECK(m.reg("L") == "00");
}

// --- INC instructions ---------------------------------------------------------

TEST_CASE("CPU: INC rr increments register pairs without touching the flags") {
    // LD BC,FFFF / INC BC / LD HL,00FF / INC HL / INC SP
    Machine m({0x01, 0xFF, 0xFF, 0x03, 0x21, 0xFF, 0x00, 0x23, 0x33});
    m.run(1);
    CHECK(m.run(1) == 8);
    CHECK(m.reg("B") == "00"); // FFFF + 1 wraps to 0000
    CHECK(m.reg("C") == "00");
    m.run(1);
    CHECK(m.run(1) == 8);
    CHECK(m.reg("H") == "01"); // 00FF + 1 = 0100
    CHECK(m.reg("L") == "00");
    CHECK(m.run(1) == 8);
    CHECK(m.reg("SP") == "FFFF");
    CHECK(m.reg("F") == "B0"); // flags unchanged since the start
}

TEST_CASE("CPU: INC r sets Z and H, clears N and keeps C") {
    // F starts at B0: Z, H and C set.
    SUBCASE("FF + 1 = 00: Z and H set") {
        Machine m({0x3E, 0xFF, 0x3C}); // LD A,FF / INC A
        m.run(1);
        CHECK(m.run(1) == 4);
        CHECK(m.reg("A") == "00");
        CHECK(m.reg("F") == "B0"); // Z H C
    }
    SUBCASE("0F + 1 = 10: only H set") {
        Machine m({0x06, 0x0F, 0x04}); // LD B,0F / INC B
        m.run(2);
        CHECK(m.reg("B") == "10");
        CHECK(m.reg("F") == "30"); // H C
    }
    SUBCASE("01 + 1 = 02: no flag but C") {
        Machine m({0x2E, 0x01, 0x2C}); // LD L,01 / INC L
        m.run(2);
        CHECK(m.reg("L") == "02");
        CHECK(m.reg("F") == "10"); // C only
    }
    SUBCASE("every INC r opcode increments its own register") {
        // INC B / INC C / INC D / INC E / INC H / INC L / INC A
        Machine m({0x04, 0x0C, 0x14, 0x1C, 0x24, 0x2C, 0x3C});
        m.run(7);
        CHECK(m.reg("B") == "01");
        CHECK(m.reg("C") == "14");
        CHECK(m.reg("D") == "01");
        CHECK(m.reg("E") == "D9");
        CHECK(m.reg("H") == "02");
        CHECK(m.reg("L") == "4E");
        CHECK(m.reg("A") == "02");
    }
}

TEST_CASE("CPU: INC [HL] increments a byte in memory") {
    // LD HL,C000 / LD [HL],0F / INC [HL]
    Machine m({0x21, 0x00, 0xC0, 0x36, 0x0F, 0x34});
    m.run(2);
    CHECK(m.run(1) == 12);
    CHECK(m.bus.read(0xC000) == 0x10);
    CHECK(m.reg("F") == "30"); // H C
}
