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

// --- DEC instructions ---------------------------------------------------------

TEST_CASE("CPU: DEC r sets Z, N and H, and keeps C") {
    // F starts at B0: Z, H and C set.
    SUBCASE("01 - 1 = 00: Z and N set") {
        Machine m({0x3E, 0x01, 0x3D}); // LD A,01 / DEC A
        m.run(1);
        CHECK(m.run(1) == 4);
        CHECK(m.reg("A") == "00");
        CHECK(m.reg("F") == "D0"); // Z N C
    }
    SUBCASE("10 - 1 = 0F: H and N set") {
        Machine m({0x06, 0x10, 0x05}); // LD B,10 / DEC B
        m.run(2);
        CHECK(m.reg("B") == "0F");
        CHECK(m.reg("F") == "70"); // N H C
    }
    SUBCASE("05 - 1 = 04: only N set") {
        Machine m({0x2E, 0x05, 0x2D}); // LD L,05 / DEC L
        m.run(2);
        CHECK(m.reg("L") == "04");
        CHECK(m.reg("F") == "50"); // N C
    }
    SUBCASE("every DEC r opcode decrements its own register") {
        // DEC B / DEC C / DEC D / DEC E / DEC H / DEC L / DEC A
        Machine m({0x05, 0x0D, 0x15, 0x1D, 0x25, 0x2D, 0x3D});
        m.run(7);
        CHECK(m.reg("B") == "FF"); // 00 - 1 wraps to FF
        CHECK(m.reg("C") == "12");
        CHECK(m.reg("D") == "FF");
        CHECK(m.reg("E") == "D7");
        CHECK(m.reg("H") == "00");
        CHECK(m.reg("L") == "4C");
        CHECK(m.reg("A") == "00");
    }
}

TEST_CASE("CPU: DEC [HL] decrements a byte in memory") {
    // LD HL,C000 / LD [HL],10 / DEC [HL]
    Machine m({0x21, 0x00, 0xC0, 0x36, 0x10, 0x35});
    m.run(2);
    CHECK(m.run(1) == 12);
    CHECK(m.bus.read(0xC000) == 0x0F);
    CHECK(m.reg("F") == "70"); // N H C
}

TEST_CASE("CPU: DEC rr decrements register pairs without touching the flags") {
    // LD BC,0000 / DEC BC / LD HL,0100 / DEC HL / DEC SP
    Machine m({0x01, 0x00, 0x00, 0x0B, 0x21, 0x00, 0x01, 0x2B, 0x3B});
    m.run(1);
    CHECK(m.run(1) == 8);
    CHECK(m.reg("B") == "FF"); // 0000 - 1 wraps to FFFF
    CHECK(m.reg("C") == "FF");
    m.run(1);
    CHECK(m.run(1) == 8);
    CHECK(m.reg("H") == "00"); // 0100 - 1 = 00FF
    CHECK(m.reg("L") == "FF");
    CHECK(m.run(1) == 8);
    CHECK(m.reg("SP") == "FFFD");
    CHECK(m.reg("F") == "B0");
}

// --- More LD instructions -----------------------------------------------------

TEST_CASE("CPU: LD with [HL-] moves HL back by one") {
    // LD HL,C100 / LD A,77 / LD [HL-],A / LD [HL],55 / LD A,[HL-]
    Machine m({0x21, 0x00, 0xC1, 0x3E, 0x77, 0x32, 0x36, 0x55, 0x3A});
    m.run(2);
    CHECK(m.run(1) == 8);
    CHECK(m.bus.read(0xC100) == 0x77);
    CHECK(m.reg("H") == "C0"); // C100 - 1 = C0FF
    CHECK(m.reg("L") == "FF");
    m.run(1);
    CHECK(m.run(1) == 8);
    CHECK(m.reg("A") == "55");
    CHECK(m.reg("L") == "FE");
}

TEST_CASE("CPU: LD with a 16-bit address") {
    // LD A,42 / LD [C123],A / LD A,00 / LD A,[C123]
    // LD SP,BEEF / LD [C200],SP / LD HL,C0DE / LD SP,HL
    Machine m({0x3E, 0x42, 0xEA, 0x23, 0xC1, 0x3E, 0x00, 0xFA, 0x23, 0xC1,
               0x31, 0xEF, 0xBE, 0x08, 0x00, 0xC2, 0x21, 0xDE, 0xC0, 0xF9});
    m.run(1);
    CHECK(m.run(1) == 16);
    CHECK(m.bus.read(0xC123) == 0x42);
    m.run(1);
    CHECK(m.run(1) == 16);
    CHECK(m.reg("A") == "42");
    m.run(1);
    CHECK(m.run(1) == 20);
    CHECK(m.bus.read(0xC200) == 0xEF); // low byte first
    CHECK(m.bus.read(0xC201) == 0xBE);
    m.run(1);
    CHECK(m.run(1) == 8);
    CHECK(m.reg("SP") == "C0DE");
}

// --- Jumps --------------------------------------------------------------------

TEST_CASE("CPU: JR e8 jumps forward and backward") {
    SUBCASE("forward") {
        Machine m({0x18, 0x02, 0xD3, 0xD3, 0x00}); // JR +2, over the two end markers
        CHECK(m.run(1) == 12);
        CHECK(m.reg("PC") == "0104");
        CHECK(m.run(1) == 4); // the NOP behind them
    }
    SUBCASE("backward") {
        Machine m({0x00, 0x18, 0xFD}); // NOP / JR -3: back to the NOP
        m.run(2);
        CHECK(m.reg("PC") == "0100");
    }
}

TEST_CASE("CPU: conditional jumps follow the Z and C flags") {
    // At startup F is B0: Z and C are set.
    SUBCASE("JR Z is taken when Z is set") {
        Machine m({0x28, 0x02}); // JR Z, +2
        CHECK(m.run(1) == 12);
        CHECK(m.reg("PC") == "0104");
    }
    SUBCASE("JR Z is not taken when Z is clear") {
        Machine m({0x3E, 0x02, 0x3D, 0x28, 0x02}); // LD A,02 / DEC A (Z clear) / JR Z, +2
        m.run(2);
        CHECK(m.run(1) == 8);
        CHECK(m.reg("PC") == "0105");
    }
    SUBCASE("JR NC is not taken and JR C is taken when C is set") {
        Machine m({0x30, 0x10, 0x38, 0x02}); // JR NC, +16 / JR C, +2
        CHECK(m.run(1) == 8);
        CHECK(m.reg("PC") == "0102");
        CHECK(m.run(1) == 12);
        CHECK(m.reg("PC") == "0106");
    }
    SUBCASE("JP NZ and JP NC are not taken, JP Z and JP C are") {
        // JP NZ,0150 / JP NC,0150 / JP Z,0160
        Machine m({0xC2, 0x50, 0x01, 0xD2, 0x50, 0x01, 0xCA, 0x60, 0x01});
        CHECK(m.run(1) == 12);
        CHECK(m.run(1) == 12);
        CHECK(m.reg("PC") == "0106");
        CHECK(m.run(1) == 16);
        CHECK(m.reg("PC") == "0160");
    }
    SUBCASE("JP C is taken when C is set") {
        Machine m({0xDA, 0x70, 0x01}); // JP C,0170
        CHECK(m.run(1) == 16);
        CHECK(m.reg("PC") == "0170");
    }
    SUBCASE("JP HL jumps to the address in HL") {
        Machine m({0x21, 0x50, 0x01, 0xE9}); // LD HL,0150 / JP HL
        m.run(1);
        CHECK(m.run(1) == 4);
        CHECK(m.reg("PC") == "0150");
    }
}

// --- LDH: I/O registers at FF00 + offset --------------------------------------

TEST_CASE("CPU: LDH reads and writes FF00 + an offset") {
    // LD A,81 / LDH [02],A / LD A,00 / LDH A,[02]
    // LD C,80 / LD A,3C / LDH [C],A / LD A,00 / LDH A,[C]
    Machine m({0x3E, 0x81, 0xE0, 0x02, 0x3E, 0x00, 0xF0, 0x02, 0x0E, 0x80, 0x3E, 0x3C, 0xE2, 0x3E,
               0x00, 0xF2});
    m.run(1);
    CHECK(m.run(1) == 12);
    CHECK(m.bus.read(0xFF02) == 0x81); // serial control, an I/O register
    m.run(1);
    CHECK(m.run(1) == 12);
    CHECK(m.reg("A") == "81");
    m.run(2);
    CHECK(m.run(1) == 8);
    CHECK(m.bus.read(0xFF80) == 0x3C); // FF00 + 80: first HRAM byte
    m.run(1);
    CHECK(m.run(1) == 8);
    CHECK(m.reg("A") == "3C");
}

TEST_CASE("CPU: LDH [a8] with FF reaches the IE register") {
    // LD A,0D / LDH [FF],A: what Pokemon Red does to enable its interrupts
    Machine m({0x3E, 0x0D, 0xE0, 0xFF});
    m.run(2);
    CHECK(m.bus.read(0xFFFF) == 0x0D);
}

TEST_CASE("CPU: DI disables interrupts and takes 4 cycles") {
    Machine m({0xF3});
    CHECK(m.run(1) == 4);
}

// --- The stack ----------------------------------------------------------------

TEST_CASE("CPU: CALL pushes the return address and RET takes it back") {
    // 0100: CALL 0110 / 0103: end marker / 0110: RET
    std::vector<uint8_t> program = {0xCD, 0x10, 0x01, 0xD3};
    program.resize(0x11);
    program[0x10] = 0xC9;
    Machine m(program);
    CHECK(m.run(1) == 24);
    CHECK(m.reg("PC") == "0110");
    CHECK(m.reg("SP") == "FFFC");
    CHECK(m.bus.read(0xFFFD) == 0x01); // return address 0103: high byte on top...
    CHECK(m.bus.read(0xFFFC) == 0x03); // ...low byte at SP
    CHECK(m.run(1) == 16);
    CHECK(m.reg("PC") == "0103");
    CHECK(m.reg("SP") == "FFFE");
}

TEST_CASE("CPU: PUSH and POP move register pairs through the stack") {
    // LD BC,1234 / PUSH BC / POP DE / LD HL,ABCD / PUSH HL / POP BC
    Machine m({0x01, 0x34, 0x12, 0xC5, 0xD1, 0x21, 0xCD, 0xAB, 0xE5, 0xC1});
    m.run(1);
    CHECK(m.run(1) == 16);
    CHECK(m.reg("SP") == "FFFC");
    CHECK(m.run(1) == 12);
    CHECK(m.reg("D") == "12");
    CHECK(m.reg("E") == "34");
    CHECK(m.reg("SP") == "FFFE");
    m.run(3);
    CHECK(m.reg("B") == "AB");
    CHECK(m.reg("C") == "CD");
}

TEST_CASE("CPU: POP AF keeps the low 4 bits of F at 0") {
    // LD BC,12FF / PUSH BC / POP AF / PUSH AF / POP DE
    Machine m({0x01, 0xFF, 0x12, 0xC5, 0xF1, 0xF5, 0xD1});
    m.run(3);
    CHECK(m.reg("A") == "12");
    CHECK(m.reg("F") == "F0");
    m.run(2);
    CHECK(m.reg("D") == "12");
    CHECK(m.reg("E") == "F0");
}

TEST_CASE("CPU: conditional CALL and RET follow the flags") {
    // At startup F is B0: Z and C are set.
    SUBCASE("CALL NZ and CALL NC are not taken") {
        Machine m({0xC4, 0x50, 0x01, 0xD4, 0x50, 0x01}); // CALL NZ,0150 / CALL NC,0150
        CHECK(m.run(1) == 12);
        CHECK(m.run(1) == 12);
        CHECK(m.reg("PC") == "0106");
        CHECK(m.reg("SP") == "FFFE");
    }
    SUBCASE("CALL Z and CALL C are taken") {
        Machine m({0xCC, 0x50, 0x01}); // CALL Z,0150
        CHECK(m.run(1) == 24);
        CHECK(m.reg("PC") == "0150");
        CHECK(m.reg("SP") == "FFFC");
        Machine m2({0xDC, 0x60, 0x01}); // CALL C,0160
        CHECK(m2.run(1) == 24);
        CHECK(m2.reg("PC") == "0160");
    }
    SUBCASE("RET NZ and RET NC are not taken, RET Z is") {
        // 0100: CALL 0110 / 0110: RET NZ / RET NC / RET Z
        std::vector<uint8_t> program = {0xCD, 0x10, 0x01};
        program.resize(0x13);
        program[0x10] = 0xC0;
        program[0x11] = 0xD0;
        program[0x12] = 0xC8;
        Machine m(program);
        m.run(1);
        CHECK(m.run(1) == 8);
        CHECK(m.run(1) == 8);
        CHECK(m.run(1) == 20);
        CHECK(m.reg("PC") == "0103");
        CHECK(m.reg("SP") == "FFFE");
    }
    SUBCASE("RET C is taken") {
        std::vector<uint8_t> program = {0xCD, 0x10, 0x01};
        program.resize(0x11);
        program[0x10] = 0xD8; // RET C
        Machine m(program);
        m.run(1);
        CHECK(m.run(1) == 20);
        CHECK(m.reg("PC") == "0103");
    }
}

TEST_CASE("CPU: RST calls a fixed address") {
    const uint8_t opcodes[8] = {0xC7, 0xCF, 0xD7, 0xDF, 0xE7, 0xEF, 0xF7, 0xFF};
    for (int i = 0; i < 8; i++) {
        CAPTURE(i);
        Machine m({opcodes[i]});
        CHECK(m.run(1) == 16);
        uint16_t expected = static_cast<uint16_t>(i * 8);
        CHECK(std::stoi(m.reg("PC"), nullptr, 16) == expected);
        CHECK(m.bus.read(0xFFFC) == 0x01); // return address 0101
        CHECK(m.bus.read(0xFFFD) == 0x01);
    }
}

TEST_CASE("CPU: RETI returns like RET, EI takes 4 cycles") {
    // 0100: CALL 0110 / 0103: EI / 0110: RETI
    std::vector<uint8_t> program = {0xCD, 0x10, 0x01, 0xFB};
    program.resize(0x11);
    program[0x10] = 0xD9;
    Machine m(program);
    m.run(1);
    CHECK(m.run(1) == 16);
    CHECK(m.reg("PC") == "0103");
    CHECK(m.run(1) == 4);
}

// --- Logic --------------------------------------------------------------------

TEST_CASE("CPU: OR combines A with a value and only keeps Z") {
    SUBCASE("0F | F0 = FF, every flag cleared") {
        Machine m({0x3E, 0x0F, 0x0E, 0xF0, 0xB1}); // LD A,0F / LD C,F0 / OR A,C
        m.run(2);
        CHECK(m.run(1) == 4);
        CHECK(m.reg("A") == "FF");
        CHECK(m.reg("F") == "00");
    }
    SUBCASE("00 | 00 = 00, only Z set") {
        Machine m({0x3E, 0x00, 0x06, 0x00, 0xB0}); // LD A,00 / LD B,00 / OR A,B
        m.run(3);
        CHECK(m.reg("A") == "00");
        CHECK(m.reg("F") == "80");
    }
    SUBCASE("every OR opcode reads its own operand") {
        // OR A,r for B C D E H L A: start from A = 00 and one bit per register
        const uint8_t opcodes[7] = {0xB0, 0xB1, 0xB2, 0xB3, 0xB4, 0xB5, 0xB7};
        const uint8_t loads[7] = {0x06, 0x0E, 0x16, 0x1E, 0x26, 0x2E, 0x3E};
        for (int i = 0; i < 7; i++) {
            CAPTURE(i);
            // LD A,00 / LD r,0x40 / OR A,r  (for OR A,A the load sets A itself)
            Machine m({0x3E, 0x00, loads[i], 0x40, opcodes[i]});
            m.run(2);
            CHECK(m.run(1) == 4);
            CHECK(m.reg("A") == "40");
        }
    }
    SUBCASE("OR [HL] and OR n8 take 8 cycles") {
        // LD HL,C000 / LD [HL],03 / LD A,10 / OR A,[HL] / OR A,n8 80
        Machine m({0x21, 0x00, 0xC0, 0x36, 0x03, 0x3E, 0x10, 0xB6, 0xF6, 0x80});
        m.run(3);
        CHECK(m.run(1) == 8);
        CHECK(m.reg("A") == "13");
        CHECK(m.run(1) == 8);
        CHECK(m.reg("A") == "93");
    }
}

// --- Compare ------------------------------------------------------------------

TEST_CASE("CPU: CP compares A without changing it") {
    SUBCASE("equal: Z and N") {
        Machine m({0x3E, 0x11, 0xFE, 0x11}); // LD A,11 / CP A,11
        m.run(1);
        CHECK(m.run(1) == 8);
        CHECK(m.reg("A") == "11");
        CHECK(m.reg("F") == "C0");
    }
    SUBCASE("A smaller: N, H and C") {
        Machine m({0x3E, 0x05, 0xFE, 0x07}); // LD A,05 / CP A,07
        m.run(2);
        CHECK(m.reg("A") == "05");
        CHECK(m.reg("F") == "70");
    }
    SUBCASE("Pokemon's console check on a Game Boy: 01 against 11") {
        Machine m({0x3E, 0x01, 0xFE, 0x11}); // LD A,01 / CP A,11
        m.run(2);
        CHECK(m.reg("F") == "50"); // N C: not equal, A smaller, no half borrow
    }
    SUBCASE("A bigger: only N") {
        Machine m({0x3E, 0x20, 0x06, 0x10, 0xB8}); // LD A,20 / LD B,10 / CP A,B
        m.run(2);
        CHECK(m.run(1) == 4);
        CHECK(m.reg("F") == "40");
    }
    SUBCASE("every CP opcode reads its own operand") {
        const uint8_t opcodes[6] = {0xB8, 0xB9, 0xBA, 0xBB, 0xBC, 0xBD};
        const uint8_t loads[6] = {0x06, 0x0E, 0x16, 0x1E, 0x26, 0x2E};
        for (int i = 0; i < 6; i++) {
            CAPTURE(i);
            // LD A,42 / LD r,42 / CP A,r: equal, so Z must be set
            Machine m({0x3E, 0x42, loads[i], 0x42, opcodes[i]});
            m.run(3);
            CHECK(m.reg("F") == "C0");
        }
    }
    SUBCASE("CP A,A is always equal, CP A,[HL] takes 8 cycles") {
        // LD HL,C000 / LD [HL],30 / LD A,30 / CP A,[HL] / CP A,A
        Machine m({0x21, 0x00, 0xC0, 0x36, 0x30, 0x3E, 0x30, 0xBE, 0xBF});
        m.run(3);
        CHECK(m.run(1) == 8);
        CHECK(m.reg("F") == "C0");
        CHECK(m.run(1) == 4);
        CHECK(m.reg("F") == "C0");
    }
}

TEST_CASE("CPU: AND keeps the bits set in both, with H always set") {
    SUBCASE("0F & 3C = 0C: only H") {
        Machine m({0x3E, 0x0F, 0xE6, 0x3C}); // LD A,0F / AND A,3C
        m.run(1);
        CHECK(m.run(1) == 8);
        CHECK(m.reg("A") == "0C");
        CHECK(m.reg("F") == "20");
    }
    SUBCASE("F0 & 0F = 00: Z and H") {
        Machine m({0x3E, 0xF0, 0x06, 0x0F, 0xA0}); // LD A,F0 / LD B,0F / AND A,B
        m.run(2);
        CHECK(m.run(1) == 4);
        CHECK(m.reg("A") == "00");
        CHECK(m.reg("F") == "A0");
    }
    SUBCASE("every AND opcode reads its own operand") {
        const uint8_t opcodes[6] = {0xA0, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5};
        const uint8_t loads[6] = {0x06, 0x0E, 0x16, 0x1E, 0x26, 0x2E};
        for (int i = 0; i < 6; i++) {
            CAPTURE(i);
            // LD A,FF / LD r,24 / AND A,r
            Machine m({0x3E, 0xFF, loads[i], 0x24, opcodes[i]});
            m.run(3);
            CHECK(m.reg("A") == "24");
        }
    }
    SUBCASE("AND A,[HL] takes 8 cycles, AND A,A keeps A") {
        // LD HL,C000 / LD [HL],0F / LD A,3C / AND A,[HL] / AND A,A
        Machine m({0x21, 0x00, 0xC0, 0x36, 0x0F, 0x3E, 0x3C, 0xA6, 0xA7});
        m.run(3);
        CHECK(m.run(1) == 8);
        CHECK(m.reg("A") == "0C");
        CHECK(m.run(1) == 4);
        CHECK(m.reg("A") == "0C");
    }
}

TEST_CASE("CPU: XOR keeps the bits that differ") {
    SUBCASE("0F ^ 3C = 33, every flag cleared") {
        Machine m({0x3E, 0x0F, 0x0E, 0x3C, 0xA9}); // LD A,0F / LD C,3C / XOR A,C
        m.run(2);
        CHECK(m.run(1) == 4);
        CHECK(m.reg("A") == "33");
        CHECK(m.reg("F") == "00");
    }
    SUBCASE("XOR A,A always gives 00 with Z set") {
        Machine m({0x3E, 0x5A, 0xAF}); // LD A,5A / XOR A,A
        m.run(2);
        CHECK(m.reg("A") == "00");
        CHECK(m.reg("F") == "80");
    }
    SUBCASE("every XOR opcode reads its own operand") {
        const uint8_t opcodes[6] = {0xA8, 0xA9, 0xAA, 0xAB, 0xAC, 0xAD};
        const uint8_t loads[6] = {0x06, 0x0E, 0x16, 0x1E, 0x26, 0x2E};
        for (int i = 0; i < 6; i++) {
            CAPTURE(i);
            // LD A,FF / LD r,0F / XOR A,r
            Machine m({0x3E, 0xFF, loads[i], 0x0F, opcodes[i]});
            m.run(3);
            CHECK(m.reg("A") == "F0");
        }
    }
    SUBCASE("XOR A,[HL] and XOR A,n8 take 8 cycles") {
        // LD HL,C000 / LD [HL],0F / LD A,FF / XOR A,[HL] / XOR A,n8 F0
        Machine m({0x21, 0x00, 0xC0, 0x36, 0x0F, 0x3E, 0xFF, 0xAE, 0xEE, 0xF0});
        m.run(3);
        CHECK(m.run(1) == 8);
        CHECK(m.reg("A") == "F0");
        CHECK(m.run(1) == 8);
        CHECK(m.reg("A") == "00");
        CHECK(m.reg("F") == "80");
    }
}

// --- Arithmetic ---------------------------------------------------------------

TEST_CASE("CPU: ADD sets Z, H and C from the full sum") {
    SUBCASE("F0 + 20 = 10 with a carry") {
        Machine m({0x3E, 0xF0, 0xC6, 0x20}); // LD A,F0 / ADD A,20
        m.run(1);
        CHECK(m.run(1) == 8);
        CHECK(m.reg("A") == "10");
        CHECK(m.reg("F") == "10"); // C
    }
    SUBCASE("0F + 01 = 10 with a half carry") {
        Machine m({0x3E, 0x0F, 0xC6, 0x01});
        m.run(2);
        CHECK(m.reg("A") == "10");
        CHECK(m.reg("F") == "20"); // H
    }
    SUBCASE("FF + 01 = 00: Z, H and C") {
        Machine m({0x3E, 0xFF, 0x06, 0x01, 0x80}); // LD A,FF / LD B,01 / ADD A,B
        m.run(2);
        CHECK(m.run(1) == 4);
        CHECK(m.reg("A") == "00");
        CHECK(m.reg("F") == "B0");
    }
    SUBCASE("every ADD opcode reads its own operand") {
        const uint8_t opcodes[6] = {0x80, 0x81, 0x82, 0x83, 0x84, 0x85};
        const uint8_t loads[6] = {0x06, 0x0E, 0x16, 0x1E, 0x26, 0x2E};
        for (int i = 0; i < 6; i++) {
            CAPTURE(i);
            Machine m({0x3E, 0x10, loads[i], 0x22, opcodes[i]}); // A = 10 + 22
            m.run(3);
            CHECK(m.reg("A") == "32");
        }
    }
    SUBCASE("ADD A,A doubles A, ADD A,[HL] takes 8 cycles") {
        // LD HL,C000 / LD [HL],05 / LD A,03 / ADD A,[HL] / ADD A,A
        Machine m({0x21, 0x00, 0xC0, 0x36, 0x05, 0x3E, 0x03, 0x86, 0x87});
        m.run(3);
        CHECK(m.run(1) == 8);
        CHECK(m.reg("A") == "08");
        CHECK(m.run(1) == 4);
        CHECK(m.reg("A") == "10");
    }
}

TEST_CASE("CPU: ADC adds the carry flag too") {
    // F starts at B0, so the carry is set: 0E + 01 + 1 = 10
    Machine m({0x3E, 0x0E, 0xCE, 0x01, 0x06, 0x01, 0xB7, 0x88});
    m.run(1);
    CHECK(m.run(1) == 8);
    CHECK(m.reg("A") == "10");
    CHECK(m.reg("F") == "20"); // H
    // LD B,01 / OR A,A (clears the carry) / ADC A,B: 10 + 01 + 0 = 11
    m.run(2);
    CHECK(m.run(1) == 4);
    CHECK(m.reg("A") == "11");
}

TEST_CASE("CPU: SUB sets N, and H and C on borrows") {
    SUBCASE("10 - 01 = 0F: N and H") {
        Machine m({0x3E, 0x10, 0xD6, 0x01}); // LD A,10 / SUB A,01
        m.run(1);
        CHECK(m.run(1) == 8);
        CHECK(m.reg("A") == "0F");
        CHECK(m.reg("F") == "60");
    }
    SUBCASE("05 - 07 = FE: N, H and C") {
        Machine m({0x3E, 0x05, 0x06, 0x07, 0x90}); // LD A,05 / LD B,07 / SUB A,B
        m.run(2);
        CHECK(m.run(1) == 4);
        CHECK(m.reg("A") == "FE");
        CHECK(m.reg("F") == "70");
    }
    SUBCASE("SUB A,A = 00: Z and N") {
        Machine m({0x3E, 0x3E, 0x97});
        m.run(2);
        CHECK(m.reg("A") == "00");
        CHECK(m.reg("F") == "C0");
    }
    SUBCASE("every SUB opcode reads its own operand") {
        const uint8_t opcodes[6] = {0x90, 0x91, 0x92, 0x93, 0x94, 0x95};
        const uint8_t loads[6] = {0x06, 0x0E, 0x16, 0x1E, 0x26, 0x2E};
        for (int i = 0; i < 6; i++) {
            CAPTURE(i);
            Machine m({0x3E, 0x50, loads[i], 0x20, opcodes[i]}); // A = 50 - 20
            m.run(3);
            CHECK(m.reg("A") == "30");
        }
    }
}

TEST_CASE("CPU: SBC subtracts the carry flag too") {
    // F starts at B0, so the carry is set: 10 - 0F - 1 = 00
    Machine m({0x3E, 0x10, 0xDE, 0x0F});
    m.run(1);
    CHECK(m.run(1) == 8);
    CHECK(m.reg("A") == "00");
    CHECK(m.reg("F") == "E0"); // Z N H
    // LD HL,C000 / LD [HL],01 / LD A,05 / OR A,A (clears the carry) / SBC A,[HL]
    Machine m2({0x21, 0x00, 0xC0, 0x36, 0x01, 0x3E, 0x05, 0xB7, 0x9E});
    m2.run(4);
    CHECK(m2.run(1) == 8);
    CHECK(m2.reg("A") == "04");
}

TEST_CASE("CPU: ADD HL, rr keeps Z and sets H and C from bits 11 and 15") {
    // LD HL,0FFF / LD BC,0001 / ADD HL,BC
    Machine m({0x21, 0xFF, 0x0F, 0x01, 0x01, 0x00, 0x09});
    m.run(2);
    CHECK(m.run(1) == 8);
    CHECK(m.reg("H") == "10");
    CHECK(m.reg("L") == "00");
    CHECK(m.reg("F") == "A0"); // Z kept from the start, H set
    // LD HL,8000 / ADD HL,HL: 8000 + 8000 = 0000 with a carry
    Machine m2({0x21, 0x00, 0x80, 0x29});
    m2.run(2);
    CHECK(m2.reg("H") == "00");
    CHECK(m2.reg("F") == "90"); // Z kept, C set
}

TEST_CASE("CPU: ADD SP, e8 and LD HL, SP+e8 add a signed offset") {
    SUBCASE("FFF8 + 08 = 0000, H and C from the low byte") {
        Machine m({0x31, 0xF8, 0xFF, 0xE8, 0x08}); // LD SP,FFF8 / ADD SP,+8
        m.run(1);
        CHECK(m.run(1) == 16);
        CHECK(m.reg("SP") == "0000");
        CHECK(m.reg("F") == "30");
    }
    SUBCASE("0005 - 2 = 0003") {
        Machine m({0x31, 0x05, 0x00, 0xE8, 0xFE}); // LD SP,0005 / ADD SP,-2
        m.run(2);
        CHECK(m.reg("SP") == "0003");
        CHECK(m.reg("F") == "30");
    }
    SUBCASE("LD HL, SP-1 leaves SP alone") {
        Machine m({0x31, 0x00, 0x00, 0xF8, 0xFF}); // LD SP,0000 / LD HL,SP-1
        m.run(1);
        CHECK(m.run(1) == 12);
        CHECK(m.reg("H") == "FF");
        CHECK(m.reg("L") == "FF");
        CHECK(m.reg("SP") == "0000");
        CHECK(m.reg("F") == "00");
    }
}

// --- CB prefix ----------------------------------------------------------------

TEST_CASE("CPU: CB rotations and shifts") {
    struct Case {
        uint8_t cb_opcode;
        uint8_t before;
        const char* after;
        const char* flags;
    };
    // The carry starts set (F = B0), which matters for RL and RR.
    const Case cases[] = {
        {0x07, 0x85, "0B", "10"}, // RLC A
        {0x0F, 0x01, "80", "10"}, // RRC A
        {0x17, 0x80, "01", "10"}, // RL A: bit 7 to C, old C into bit 0
        {0x1F, 0x01, "80", "10"}, // RR A
        {0x27, 0x80, "00", "90"}, // SLA A: Z and C
        {0x2F, 0x81, "C0", "10"}, // SRA A: bit 7 stays
        {0x37, 0xF1, "1F", "00"}, // SWAP A
        {0x3F, 0x01, "00", "90"}, // SRL A: Z and C
    };
    for (const Case& t : cases) {
        CAPTURE(static_cast<int>(t.cb_opcode));
        Machine m({0x3E, t.before, 0xCB, t.cb_opcode}); // LD A,before / CB opcode
        m.run(1);
        CHECK(m.run(1) == 8);
        CHECK(m.reg("A") == t.after);
        CHECK(m.reg("F") == t.flags);
    }
}

TEST_CASE("CPU: CB SET and RES reach every operand") {
    const std::string names[8] = {"B", "C", "D", "E", "H", "L", "[HL]", "A"};
    for (int operand = 0; operand < 8; operand++) {
        if (operand == 4 || operand == 5 || operand == 6) {
            continue; // H, L and [HL]: covered below, since HL is the address
        }
        CAPTURE(operand);
        // SET 3,r then RES 0,r on a register that starts at 01: 01 | 08 = 09, then 08
        uint8_t set3 = static_cast<uint8_t>(0xC0 | (3 << 3) | operand);
        uint8_t res0 = static_cast<uint8_t>(0x80 | (0 << 3) | operand);
        uint8_t load = static_cast<uint8_t>(0x06 | (operand << 3)); // LD r,n8
        Machine m({load, 0x01, 0xCB, set3, 0xCB, res0});
        m.run(1);
        CHECK(m.run(1) == 8);
        CHECK(m.reg(names[operand]) == "09");
        m.run(1);
        CHECK(m.reg(names[operand]) == "08");
    }
}

TEST_CASE("CPU: CB on [HL] reads and writes memory in 16 cycles") {
    // LD HL,C000 / LD [HL],81 / RLC [HL] / SET 7,[HL] / RES 0,[HL]
    Machine m({0x21, 0x00, 0xC0, 0x36, 0x81, 0xCB, 0x06, 0xCB, 0xFE, 0xCB, 0x86});
    m.run(2);
    CHECK(m.run(1) == 16);
    CHECK(m.bus.read(0xC000) == 0x03); // 81 rotated left
    CHECK(m.run(1) == 16);
    CHECK(m.bus.read(0xC000) == 0x83);
    CHECK(m.run(1) == 16);
    CHECK(m.bus.read(0xC000) == 0x82);
}

TEST_CASE("CPU: CB BIT tests one bit of every operand") {
    const std::string names[8] = {"B", "C", "D", "E", "H", "L", "[HL]", "A"};
    for (int operand = 0; operand < 8; operand++) {
        for (int bit = 0; bit < 8; bit++) {
            CAPTURE(operand);
            CAPTURE(bit);
            uint8_t bit_opcode = static_cast<uint8_t>(0x40 | (bit << 3) | operand);
            // Every register and [HL] hold 0x55 = 0101 0101: even bits on, odd bits off.
            // LD B..L,55 / LD A,55 / LD HL,C000 for [HL] / LD [HL],55 / BIT
            std::vector<uint8_t> program;
            if (operand == 6) {
                program = {0x21, 0x00, 0xC0, 0x36, 0x55, 0xCB, bit_opcode};
            } else {
                uint8_t load = static_cast<uint8_t>(0x06 | (operand << 3)); // LD r,n8
                program = {load, 0x55, 0xCB, bit_opcode};
            }
            Machine m(program);
            m.run(operand == 6 ? 2 : 1);
            CHECK(m.run(1) == (operand == 6 ? 12 : 8));
            bool bit_is_on = (0x55 >> bit) & 1;
            // C keeps its startup value (set), H is set, N is cleared
            CHECK(m.reg("F") == (bit_is_on ? "30" : "B0"));
        }
    }
}

// --- Rotations of A and flag tricks -------------------------------------------

TEST_CASE("CPU: RLCA, RRCA, RLA and RRA always clear Z") {
    SUBCASE("RLCA") {
        Machine m({0x3E, 0x85, 0x07});
        m.run(1);
        CHECK(m.run(1) == 4);
        CHECK(m.reg("A") == "0B");
        CHECK(m.reg("F") == "10");
    }
    SUBCASE("RLCA on 00 keeps Z clear") {
        Machine m({0x3E, 0x00, 0x07});
        m.run(2);
        CHECK(m.reg("A") == "00");
        CHECK(m.reg("F") == "00");
    }
    SUBCASE("RRCA") {
        Machine m({0x3E, 0x01, 0x0F});
        m.run(2);
        CHECK(m.reg("A") == "80");
        CHECK(m.reg("F") == "10");
    }
    SUBCASE("RLA uses the old carry") {
        Machine m({0x3E, 0x40, 0x17}); // carry starts set
        m.run(2);
        CHECK(m.reg("A") == "81");
        CHECK(m.reg("F") == "00");
    }
    SUBCASE("RRA uses the old carry") {
        Machine m({0x3E, 0x00, 0x1F}); // carry starts set
        m.run(2);
        CHECK(m.reg("A") == "80");
        CHECK(m.reg("F") == "00");
    }
}

TEST_CASE("CPU: CPL, SCF and CCF") {
    SUBCASE("CPL flips A and sets N and H") {
        Machine m({0x3E, 0x35, 0x2F});
        m.run(1);
        CHECK(m.run(1) == 4);
        CHECK(m.reg("A") == "CA");
        CHECK(m.reg("F") == "F0"); // Z and C kept from B0, N and H set
    }
    SUBCASE("SCF sets C, CCF flips it") {
        Machine m({0x37, 0x3F, 0x3F});
        m.run(1);
        CHECK(m.reg("F") == "90"); // Z kept, C set, N and H cleared
        m.run(1);
        CHECK(m.reg("F") == "80");
        m.run(1);
        CHECK(m.reg("F") == "90");
    }
}

TEST_CASE("CPU: DAA turns A back into decimal") {
    // PUSH BC / POP AF sets A and F to any value: B goes to A, C to F.
    SUBCASE("after an addition: 0A becomes 10") {
        Machine m({0x01, 0x00, 0x0A, 0xC5, 0xF1, 0x27}); // A=0A F=00
        m.run(3);
        CHECK(m.run(1) == 4);
        CHECK(m.reg("A") == "10");
        CHECK(m.reg("F") == "00");
    }
    SUBCASE("after an addition: 9A becomes 00 with a carry") {
        Machine m({0x01, 0x00, 0x9A, 0xC5, 0xF1, 0x27});
        m.run(4);
        CHECK(m.reg("A") == "00");
        CHECK(m.reg("F") == "90");
    }
    SUBCASE("after a subtraction with a half borrow: 0F becomes 09") {
        Machine m({0x01, 0x60, 0x0F, 0xC5, 0xF1, 0x27}); // A=0F F=60 (N H)
        m.run(4);
        CHECK(m.reg("A") == "09");
        CHECK(m.reg("F") == "40");
    }
    SUBCASE("a real sum: 15 + 27 = 42 in decimal") {
        // LD A,15 / ADD A,27 / DAA
        Machine m({0x3E, 0x15, 0xC6, 0x27, 0x27});
        m.run(3);
        CHECK(m.reg("A") == "42");
    }
}

// --- Interrupts ---------------------------------------------------------------

TEST_CASE("CPU: an enabled and requested interrupt calls its address") {
    // LD A,04 / LDH [FF],A (IE: timer) / LDH [0F],A (IF: timer rang) / EI / NOP / NOP
    Machine m({0x3E, 0x04, 0xE0, 0xFF, 0xE0, 0x0F, 0xFB, 0x00, 0x00});
    m.run(4); // up to EI
    CHECK(m.run(1) == 4);
    CHECK(m.reg("PC") == "0108"); // EI waits one instruction: the NOP still ran
    CHECK(m.run(1) == 20);        // now the timer interrupt is answered
    CHECK(m.reg("PC") == "0050");
    CHECK(m.reg("SP") == "FFFC");
    CHECK(m.bus.read(0xFFFD) == 0x01); // return address 0108
    CHECK(m.bus.read(0xFFFC) == 0x08);
    CHECK((m.bus.read(0xFF0F) & 0x04) == 0); // the request was cleared
}

TEST_CASE("CPU: no interrupt while IME is off") {
    // LD A,04 / LDH [FF],A / LDH [0F],A / NOP / NOP: IME was never turned on
    Machine m({0x3E, 0x04, 0xE0, 0xFF, 0xE0, 0x0F, 0x00, 0x00});
    m.run(5);
    CHECK(m.reg("PC") == "0108");
}

TEST_CASE("CPU: the lowest requested bit is answered first") {
    // LD A,1F / LDH [FF],A / LD A,14 / LDH [0F],A (timer and joypad) / EI / NOP / NOP
    Machine m({0x3E, 0x1F, 0xE0, 0xFF, 0x3E, 0x14, 0xE0, 0x0F, 0xFB, 0x00, 0x00});
    m.run(6); // up to the NOP that follows EI
    CHECK(m.run(1) == 20);
    CHECK(m.reg("PC") == "0050");               // timer (bit 2) before joypad (bit 4)
    CHECK((m.bus.read(0xFF0F) & 0x1F) == 0x10); // joypad still waiting
}

TEST_CASE("CPU: HALT sleeps until an enabled interrupt is requested") {
    SUBCASE("nothing requested: the CPU stays asleep") {
        Machine m({0x76, 0x00}); // HALT / NOP
        CHECK(m.run(1) == 4);
        CHECK(m.reg("PC") == "0101");
        m.run(3);
        CHECK(m.reg("PC") == "0101"); // still asleep, the NOP never runs
    }
    SUBCASE("IME on: it wakes up and answers the interrupt") {
        // LD A,04 / LDH [FF],A / EI / HALT / then IF is set by hand below
        Machine m({0x3E, 0x04, 0xE0, 0xFF, 0xFB, 0x76, 0x00});
        m.run(4); // up to HALT
        m.run(2);
        CHECK(m.reg("PC") == "0106"); // asleep after HALT
        m.bus.write(0xFF0F, 0x04);    // the timer rings
        CHECK(m.run(1) == 20);
        CHECK(m.reg("PC") == "0050");
        CHECK(m.bus.read(0xFFFC) == 0x06); // it will return after the HALT
    }
    SUBCASE("IME off: it wakes up and simply goes on") {
        // LD A,04 / LDH [FF],A / HALT / NOP / NOP
        Machine m({0x3E, 0x04, 0xE0, 0xFF, 0x76, 0x00, 0x00});
        m.run(3);
        m.run(2);
        CHECK(m.reg("PC") == "0105");
        m.bus.write(0xFF0F, 0x04);
        CHECK(m.run(1) == 4); // the NOP after HALT runs
        CHECK(m.reg("PC") == "0106");
    }
}
