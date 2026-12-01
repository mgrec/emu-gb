#include "cpu.h"
#include <format>
#include <iostream>

Cpu::Cpu(Bus& bus) : bus(bus) {}

uint8_t Cpu::fetch() {
    uint8_t value = bus.read(pc);
    pc++;
    return value;
}

int Cpu::step() {
    uint8_t opcode = fetch();

    switch (opcode) {
        case 0x00: // NOP
            return 4;
        case 0xC3: // JP a16
            pc = fetch16();
            return 16;
        case 0x21: // LD HL, n16
            l = fetch();
            h = fetch();
            return 12;
        case 0x47: // LD B, A
            b = a;
            return 4;
        case 0x11: // LD DE, n16
            e = fetch();
            d = fetch();
            return 12;
        case 0x0E: // LD C, n8
            c = fetch();
            return 8;
        case 0x2A: // LD A, [HL+]
            a = bus.read(static_cast<uint16_t>((h << 8) | l));
            l++;
            if (l == 0) {
                h++;
            }
            return 8;
        case 0x12: // LD [DE], A
            bus.write(static_cast<uint16_t>((d << 8) | e), a);
            return 8;
        case 0x1C: // INC E
            e++;
            f = f & 0x10;
            if (e == 0) {
                f = f | 0x80;
            }
            if ((e & 0x0F) == 0) {
                f = f | 0x20;
            }
            return 4;

        // --- LD rr, n16: load a 16-bit value into a register pair -----------
        case 0x01: // LD BC, n16
            c = fetch();
            b = fetch();
            return 12;
        case 0x31: // LD SP, n16
            sp = fetch16();
            return 12;

        // --- LD between A and memory pointed by a pair ---------------------
        case 0x02: // LD [BC], A
            bus.write(bc(), a);
            return 8;
        case 0x0A: // LD A, [BC]
            a = bus.read(bc());
            return 8;
        case 0x1A: // LD A, [DE]
            a = bus.read(de());
            return 8;
        case 0x22: // LD [HL+], A
            bus.write(hl(), a);
            set_hl(static_cast<uint16_t>(hl() + 1));
            return 8;

        // --- INC rr: 16-bit increment, no flags ----------------------------
        case 0x03: // INC BC
            set_bc(static_cast<uint16_t>(bc() + 1));
            return 8;
        case 0x13: // INC DE
            set_de(static_cast<uint16_t>(de() + 1));
            return 8;
        case 0x23: // INC HL
            set_hl(static_cast<uint16_t>(hl() + 1));
            return 8;
        case 0x33: // INC SP
            sp++;
            return 8;

        // --- INC r: 8-bit increment, flags Z 0 H - -------------------------
        case 0x04: // INC B
            b = inc8(b);
            return 4;
        case 0x0C: // INC C
            c = inc8(c);
            return 4;
        case 0x14: // INC D
            d = inc8(d);
            return 4;
        case 0x24: // INC H
            h = inc8(h);
            return 4;
        case 0x2C: // INC L
            l = inc8(l);
            return 4;
        case 0x3C: // INC A
            a = inc8(a);
            return 4;
        case 0x34: // INC [HL]
            bus.write(hl(), inc8(bus.read(hl())));
            return 12;

        // --- LD r, n8: load an 8-bit value ---------------------------------
        case 0x06: // LD B, n8
            b = fetch();
            return 8;
        case 0x16: // LD D, n8
            d = fetch();
            return 8;
        case 0x1E: // LD E, n8
            e = fetch();
            return 8;
        case 0x26: // LD H, n8
            h = fetch();
            return 8;
        case 0x2E: // LD L, n8
            l = fetch();
            return 8;
        case 0x3E: // LD A, n8
            a = fetch();
            return 8;
        case 0x36: // LD [HL], n8
            bus.write(hl(), fetch());
            return 12;

        // --- LD r, r': copy between registers and [HL] (0x40-0x7F) ---------
        case 0x40: // LD B, B (does nothing)
            return 4;
        case 0x41: // LD B, C
            b = c;
            return 4;
        case 0x42: // LD B, D
            b = d;
            return 4;
        case 0x43: // LD B, E
            b = e;
            return 4;
        case 0x44: // LD B, H
            b = h;
            return 4;
        case 0x45: // LD B, L
            b = l;
            return 4;
        case 0x46: // LD B, [HL]
            b = bus.read(hl());
            return 8;
        case 0x48: // LD C, B
            c = b;
            return 4;
        case 0x49: // LD C, C (does nothing)
            return 4;
        case 0x4A: // LD C, D
            c = d;
            return 4;
        case 0x4B: // LD C, E
            c = e;
            return 4;
        case 0x4C: // LD C, H
            c = h;
            return 4;
        case 0x4D: // LD C, L
            c = l;
            return 4;
        case 0x4E: // LD C, [HL]
            c = bus.read(hl());
            return 8;
        case 0x4F: // LD C, A
            c = a;
            return 4;
        case 0x50: // LD D, B
            d = b;
            return 4;
        case 0x51: // LD D, C
            d = c;
            return 4;
        case 0x52: // LD D, D (does nothing)
            return 4;
        case 0x53: // LD D, E
            d = e;
            return 4;
        case 0x54: // LD D, H
            d = h;
            return 4;
        case 0x55: // LD D, L
            d = l;
            return 4;
        case 0x56: // LD D, [HL]
            d = bus.read(hl());
            return 8;
        case 0x57: // LD D, A
            d = a;
            return 4;
        case 0x58: // LD E, B
            e = b;
            return 4;
        case 0x59: // LD E, C
            e = c;
            return 4;
        case 0x5A: // LD E, D
            e = d;
            return 4;
        case 0x5B: // LD E, E (does nothing)
            return 4;
        case 0x5C: // LD E, H
            e = h;
            return 4;
        case 0x5D: // LD E, L
            e = l;
            return 4;
        case 0x5E: // LD E, [HL]
            e = bus.read(hl());
            return 8;
        case 0x5F: // LD E, A
            e = a;
            return 4;
        case 0x60: // LD H, B
            h = b;
            return 4;
        case 0x61: // LD H, C
            h = c;
            return 4;
        case 0x62: // LD H, D
            h = d;
            return 4;
        case 0x63: // LD H, E
            h = e;
            return 4;
        case 0x64: // LD H, H (does nothing)
            return 4;
        case 0x65: // LD H, L
            h = l;
            return 4;
        case 0x66: // LD H, [HL]
            h = bus.read(hl());
            return 8;
        case 0x67: // LD H, A
            h = a;
            return 4;
        case 0x68: // LD L, B
            l = b;
            return 4;
        case 0x69: // LD L, C
            l = c;
            return 4;
        case 0x6A: // LD L, D
            l = d;
            return 4;
        case 0x6B: // LD L, E
            l = e;
            return 4;
        case 0x6C: // LD L, H
            l = h;
            return 4;
        case 0x6D: // LD L, L (does nothing)
            return 4;
        case 0x6E: // LD L, [HL]
            l = bus.read(hl());
            return 8;
        case 0x6F: // LD L, A
            l = a;
            return 4;
        case 0x70: // LD [HL], B
            bus.write(hl(), b);
            return 8;
        case 0x71: // LD [HL], C
            bus.write(hl(), c);
            return 8;
        case 0x72: // LD [HL], D
            bus.write(hl(), d);
            return 8;
        case 0x73: // LD [HL], E
            bus.write(hl(), e);
            return 8;
        case 0x74: // LD [HL], H
            bus.write(hl(), h);
            return 8;
        case 0x75: // LD [HL], L
            bus.write(hl(), l);
            return 8;
        case 0x77: // LD [HL], A
            bus.write(hl(), a);
            return 8;
        case 0x78: // LD A, B
            a = b;
            return 4;
        case 0x79: // LD A, C
            a = c;
            return 4;
        case 0x7A: // LD A, D
            a = d;
            return 4;
        case 0x7B: // LD A, E
            a = e;
            return 4;
        case 0x7C: // LD A, H
            a = h;
            return 4;
        case 0x7D: // LD A, L
            a = l;
            return 4;
        case 0x7E: // LD A, [HL]
            a = bus.read(hl());
            return 8;
        case 0x7F: // LD A, A (does nothing)
            return 4;
        case 0x20: { // JR NZ, e8
            int8_t offset = static_cast<int8_t>(fetch());
            if ((f & 0x80) == 0) {
                pc = static_cast<uint16_t>(pc + offset);
                return 12;
            }
            return 8;
        }
        default:
            std::cerr << std::format("Unknown opcode {:02X} at {:04X}\n", opcode, pc - 1);
            return 0;
    }
}

uint16_t Cpu::fetch16() {
    uint8_t low = fetch();
    uint8_t high = fetch();
    return static_cast<uint16_t>((high << 8) | low);
}

uint16_t Cpu::bc() const { return static_cast<uint16_t>((b << 8) | c); }
uint16_t Cpu::de() const { return static_cast<uint16_t>((d << 8) | e); }
uint16_t Cpu::hl() const { return static_cast<uint16_t>((h << 8) | l); }

// Splits a 16-bit value: high byte in the first register, low byte in the second
void Cpu::set_bc(uint16_t value) {
    b = static_cast<uint8_t>(value >> 8);
    c = static_cast<uint8_t>(value & 0xFF);
}

void Cpu::set_de(uint16_t value) {
    d = static_cast<uint8_t>(value >> 8);
    e = static_cast<uint8_t>(value & 0xFF);
}

void Cpu::set_hl(uint16_t value) {
    h = static_cast<uint8_t>(value >> 8);
    l = static_cast<uint8_t>(value & 0xFF);
}

uint8_t Cpu::inc8(uint8_t value) {
    uint8_t result = static_cast<uint8_t>(value + 1);
    f = f & 0x10; // clear Z, N, H; keep C
    if (result == 0) {
        f = f | 0x80; // Z: the result is 0
    }
    if ((result & 0x0F) == 0) {
        f = f | 0x20; // H: the low 4 bits overflowed
    }
    return result;
}

std::string Cpu::state() const {
    return std::format(
        "A:{:02X} F:{:02X} B:{:02X} C:{:02X} D:{:02X} E:{:02X} H:{:02X} L:{:02X} "
        "SP:{:04X} PC:{:04X} PCMEM:{:02X},{:02X},{:02X},{:02X}",
        a, f, b, c, d, e, h, l, sp, pc, bus.read(pc), bus.read(static_cast<uint16_t>(pc + 1)),
        bus.read(static_cast<uint16_t>(pc + 2)), bus.read(static_cast<uint16_t>(pc + 3)));
}
