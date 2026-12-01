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
    uint8_t pending = static_cast<uint8_t>(bus.read(0xFFFF) & bus.read(0xFF0F) & 0x1F);
    if (halted) { // still asleep: time passes, nothing runs
        if (pending == 0) {
            return 4;
        }
        halted = false; // a bell rang: wake up
    }

    if (ime && pending != 0) {
        for (int i = 0; i < 5; i++) {
            if ((pending & (1 << i)) != 0) {
                bus.write(0xFF0F, static_cast<uint8_t>(bus.read(0xFF0F) ^ (1 << i)));
                ime = false;
                push16(pc);
                pc = static_cast<uint16_t>(0x40 + i * 8);
                return 20;
            }
        }
    }
    if (ime_scheduled) { // an EI ran during the previous step:
        ime = true;      // IME turns on now, after the instruction that followed it
        ime_scheduled = false;
    }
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
        case 0x0D: // DEC C
            c--;
            f = f & 0x10;
            if (c == 0) {
                f = f | 0x80;
            }
            if ((c & 0x0F) == 0x0F) {
                f = f | 0x20;
            }
            f = f | 0x40;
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

        // --- DEC r: 8-bit decrement, flags Z 1 H - ---------------------------
        case 0x05: // DEC B
            b = dec8(b);
            return 4;
        case 0x15: // DEC D
            d = dec8(d);
            return 4;
        case 0x1D: // DEC E
            e = dec8(e);
            return 4;
        case 0x25: // DEC H
            h = dec8(h);
            return 4;
        case 0x2D: // DEC L
            l = dec8(l);
            return 4;
        case 0x3D: // DEC A
            a = dec8(a);
            return 4;
        case 0x35: // DEC [HL]
            bus.write(hl(), dec8(bus.read(hl())));
            return 12;

            // --- DEC rr: 16-bit decrement, no flags ------------------------------
        case 0x0B: // DEC BC
            set_bc(static_cast<uint16_t>(bc() - 1));
            return 8;
        case 0x1B: // DEC DE
            set_de(static_cast<uint16_t>(de() - 1));
            return 8;
        case 0x2B: // DEC HL
            set_hl(static_cast<uint16_t>(hl() - 1));
            return 8;
        case 0x3B: // DEC SP
            sp--;
            return 8;

            // --- LD with [HL-]: read or write, then HL goes back by one ----------
        case 0x32: // LD [HL-], A
            bus.write(hl(), a);
            set_hl(static_cast<uint16_t>(hl() - 1));
            return 8;
        case 0x3A: // LD A, [HL-]
            a = bus.read(hl());
            set_hl(static_cast<uint16_t>(hl() - 1));
            return 8;

            // --- LD with a 16-bit address written after the opcode --------------
        case 0xEA: // LD [a16], A
            bus.write(fetch16(), a);
            return 16;
        case 0xFA: // LD A, [a16]
            a = bus.read(fetch16());
            return 16;
        case 0x08: { // LD [a16], SP: little-endian, low byte first
            uint16_t address = fetch16();
            bus.write(address, static_cast<uint8_t>(sp & 0xFF));
            bus.write(static_cast<uint16_t>(address + 1), static_cast<uint8_t>(sp >> 8));
            return 20;
        }
        case 0xF9: // LD SP, HL
            sp = hl();
            return 8;

            // --- Relative jumps: the other conditions of JR NZ -------------------
        case 0x18: { // JR e8: always jumps
            int8_t offset = static_cast<int8_t>(fetch());
            pc = static_cast<uint16_t>(pc + offset);
            return 12;
        }
        case 0x28: { // JR Z, e8: jumps if Z is set
            int8_t offset = static_cast<int8_t>(fetch());
            if ((f & 0x80) != 0) {
                pc = static_cast<uint16_t>(pc + offset);
                return 12;
            }
            return 8;
        }
        case 0x30: { // JR NC, e8: jumps if C is clear
            int8_t offset = static_cast<int8_t>(fetch());
            if ((f & 0x10) == 0) {
                pc = static_cast<uint16_t>(pc + offset);
                return 12;
            }
            return 8;
        }
        case 0x38: { // JR C, e8: jumps if C is set
            int8_t offset = static_cast<int8_t>(fetch());
            if ((f & 0x10) != 0) {
                pc = static_cast<uint16_t>(pc + offset);
                return 12;
            }
            return 8;
        }

        // --- Absolute jumps: the conditions of JP ----------------------------
        case 0xC2: { // JP NZ, a16
            uint16_t address = fetch16();
            if ((f & 0x80) == 0) {
                pc = address;
                return 16;
            }
            return 12;
        }
        case 0xCA: { // JP Z, a16
            uint16_t address = fetch16();
            if ((f & 0x80) != 0) {
                pc = address;
                return 16;
            }
            return 12;
        }
        case 0xD2: { // JP NC, a16
            uint16_t address = fetch16();
            if ((f & 0x10) == 0) {
                pc = address;
                return 16;
            }
            return 12;
        }
        case 0xDA: { // JP C, a16
            uint16_t address = fetch16();
            if ((f & 0x10) != 0) {
                pc = address;
                return 16;
            }
            return 12;
        }
        case 0xE9: // JP HL
            pc = hl();
            return 4;

        case 0xF3: // DI
            ime = false;
            ime_scheduled = false;
            return 4;
        case 0xE0: { // LDH [a8], A
            uint8_t low = fetch();
            uint16_t address = static_cast<uint16_t>(0xFF00 + low);
            bus.write(address, a);
            return 12;
        }

        // --- LDH family: I/O registers at FF00 + a small offset -------------
        case 0xF0: { // LDH A, [a8]
            uint8_t low = fetch();
            a = bus.read(static_cast<uint16_t>(0xFF00 + low));
            return 12;
        }
        case 0xE2: // LDH [C], A: the offset is in register C
            bus.write(static_cast<uint16_t>(0xFF00 + c), a);
            return 8;
        case 0xF2: // LDH A, [C]
            a = bus.read(static_cast<uint16_t>(0xFF00 + c));
            return 8;
        case 0xCD: { // CALL A16
            uint16_t address = fetch16();
            sp--;
            bus.write(sp, static_cast<uint8_t>(pc >> 8));
            sp--;
            bus.write(sp, static_cast<uint8_t>(pc & 0xFF));
            pc = address;
            return 24;
        }
        case 0xC9: { // RET
            uint8_t low = bus.read(sp);
            sp++;
            uint8_t high = bus.read(sp);
            sp++;
            pc = static_cast<uint16_t>((high << 8) | low);
            return 16;
        }

        // --- PUSH / POP: put a register pair on the stack, take it back ------
        case 0xC5: // PUSH BC
            push16(bc());
            return 16;
        case 0xD5: // PUSH DE
            push16(de());
            return 16;
        case 0xE5: // PUSH HL
            push16(hl());
            return 16;
        case 0xF5: // PUSH AF
            push16(af());
            return 16;
        case 0xC1: // POP BC
            set_bc(pop16());
            return 12;
        case 0xD1: // POP DE
            set_de(pop16());
            return 12;
        case 0xE1: // POP HL
            set_hl(pop16());
            return 12;
        case 0xF1: // POP AF: the low 4 bits of F stay 0
            set_af(pop16());
            return 12;

        // --- Conditional CALL: the conditions of JP, with the push of CALL --
        case 0xC4: { // CALL NZ, a16
            uint16_t address = fetch16();
            if ((f & 0x80) == 0) {
                push16(pc);
                pc = address;
                return 24;
            }
            return 12;
        }
        case 0xCC: { // CALL Z, a16
            uint16_t address = fetch16();
            if ((f & 0x80) != 0) {
                push16(pc);
                pc = address;
                return 24;
            }
            return 12;
        }
        case 0xD4: { // CALL NC, a16
            uint16_t address = fetch16();
            if ((f & 0x10) == 0) {
                push16(pc);
                pc = address;
                return 24;
            }
            return 12;
        }
        case 0xDC: { // CALL C, a16
            uint16_t address = fetch16();
            if ((f & 0x10) != 0) {
                push16(pc);
                pc = address;
                return 24;
            }
            return 12;
        }

        // --- Conditional RET -------------------------------------------------
        case 0xC0: // RET NZ
            if ((f & 0x80) == 0) {
                pc = pop16();
                return 20;
            }
            return 8;
        case 0xC8: // RET Z
            if ((f & 0x80) != 0) {
                pc = pop16();
                return 20;
            }
            return 8;
        case 0xD0: // RET NC
            if ((f & 0x10) == 0) {
                pc = pop16();
                return 20;
            }
            return 8;
        case 0xD8: // RET C
            if ((f & 0x10) != 0) {
                pc = pop16();
                return 20;
            }
            return 8;
        case 0xD9: // RETI: RET, then interrupts on again
            pc = pop16();
            ime = true;
            return 16;

        // --- RST: a 1-byte CALL to a fixed address ---------------------------
        case 0xC7: // RST $00
            push16(pc);
            pc = 0x0000;
            return 16;
        case 0xCF: // RST $08
            push16(pc);
            pc = 0x0008;
            return 16;
        case 0xD7: // RST $10
            push16(pc);
            pc = 0x0010;
            return 16;
        case 0xDF: // RST $18
            push16(pc);
            pc = 0x0018;
            return 16;
        case 0xE7: // RST $20
            push16(pc);
            pc = 0x0020;
            return 16;
        case 0xEF: // RST $28
            push16(pc);
            pc = 0x0028;
            return 16;
        case 0xF7: // RST $30
            push16(pc);
            pc = 0x0030;
            return 16;
        case 0xFF: // RST $38
            push16(pc);
            pc = 0x0038;
            return 16;

        // --- EI: the mirror of DI --------------------------------------------
        case 0xFB: // EI: interrupts on, after the next instruction.
            ime_scheduled = true;
            return 4;

        case 0xB1: // OR C
            a = a | c;
            f = 0;
            if (a == 0) {
                f = f | 0x80;
            }
            return 4;

        // --- OR: the other registers, same steps as OR C ---------------------
        case 0xB0: // OR A, B
            or_a(b);
            return 4;
        case 0xB2: // OR A, D
            or_a(d);
            return 4;
        case 0xB3: // OR A, E
            or_a(e);
            return 4;
        case 0xB4: // OR A, H
            or_a(h);
            return 4;
        case 0xB5: // OR A, L
            or_a(l);
            return 4;
        case 0xB6: // OR A, [HL]
            or_a(bus.read(hl()));
            return 8;
        case 0xB7: // OR A, A
            or_a(a);
            return 4;
        case 0xF6: // OR A, n8
            or_a(fetch());
            return 8;
        case 0xFE: { // CP A, n8
            uint8_t value = fetch();
            f = 0x40;
            if (a == value) {
                f = f | 0x80;
            }
            if ((a & 0x0F) < (value & 0x0F)) {
                f = f | 0x20;
            }
            if (a < value) {
                f = f | 0x10;
            }
            return 8;
        }
        case 0xE6: { // AND A, n8
            uint8_t value = fetch();
            a = a & value;
            f = 0x20;
            if (a == 0) {
                f = f | 0x80;
            }
            return 8;
        }

        // --- AND: the other operands, same steps as AND A, n8 ----------------
        case 0xA0: // AND A, B
            and_a(b);
            return 4;
        case 0xA1: // AND A, C
            and_a(c);
            return 4;
        case 0xA2: // AND A, D
            and_a(d);
            return 4;
        case 0xA3: // AND A, E
            and_a(e);
            return 4;
        case 0xA4: // AND A, H
            and_a(h);
            return 4;
        case 0xA5: // AND A, L
            and_a(l);
            return 4;
        case 0xA6: // AND A, [HL]
            and_a(bus.read(hl()));
            return 8;
        case 0xA7: // AND A, A
            and_a(a);
            return 4;

        // --- CP: the other operands, same steps as CP A, n8 ------------------
        case 0xB8: // CP A, B
            cp_a(b);
            return 4;
        case 0xB9: // CP A, C
            cp_a(c);
            return 4;
        case 0xBA: // CP A, D
            cp_a(d);
            return 4;
        case 0xBB: // CP A, E
            cp_a(e);
            return 4;
        case 0xBC: // CP A, H
            cp_a(h);
            return 4;
        case 0xBD: // CP A, L
            cp_a(l);
            return 4;
        case 0xBE: // CP A, [HL]
            cp_a(bus.read(hl()));
            return 8;
        case 0xBF: // CP A, A
            cp_a(a);
            return 4;
        case 0xA9: // XOR A, C
            a = a ^ c;
            f = 0;
            if (a == 0) {
                f = f | 0x80;
            }
            return 4;

        // --- XOR: the other operands, same steps as XOR A, C -----------------
        case 0xA8: // XOR A, B
            xor_a(b);
            return 4;
        case 0xAA: // XOR A, D
            xor_a(d);
            return 4;
        case 0xAB: // XOR A, E
            xor_a(e);
            return 4;
        case 0xAC: // XOR A, H
            xor_a(h);
            return 4;
        case 0xAD: // XOR A, L
            xor_a(l);
            return 4;
        case 0xAE: // XOR A, [HL]
            xor_a(bus.read(hl()));
            return 8;
        case 0xAF: // XOR A, A: always 0, a common way to clear A
            xor_a(a);
            return 4;
        case 0xEE: // XOR A, n8
            xor_a(fetch());
            return 8;

        case 0xC6: { // ADD A, n8
            uint8_t value = fetch();
            int result = a + value;
            f = 0;
            if ((result & 0xFF) == 0) {
                f = f | 0x80;
            }
            if ((a & 0x0F) + (value & 0x0F) > 0x0F) {
                f = f | 0x20;
            }
            if (result > 0xFF) {
                f = f | 0x10;
            }

            a = static_cast<uint8_t>(result);
            return 8;
        }

        // --- ADD: A = A + operand, flags Z 0 H C -------------------------------
        case 0x80: // ADD A, B
            add_a(b, false);
            return 4;
        case 0x81: // ADD A, C
            add_a(c, false);
            return 4;
        case 0x82: // ADD A, D
            add_a(d, false);
            return 4;
        case 0x83: // ADD A, E
            add_a(e, false);
            return 4;
        case 0x84: // ADD A, H
            add_a(h, false);
            return 4;
        case 0x85: // ADD A, L
            add_a(l, false);
            return 4;
        case 0x86: // ADD A, [HL]
            add_a(bus.read(hl()), false);
            return 8;
        case 0x87: // ADD A, A
            add_a(a, false);
            return 4;

        // --- ADC: ADD plus the carry flag --------------------------------------
        case 0x88: // ADC A, B
            add_a(b, (f & 0x10) != 0);
            return 4;
        case 0x89: // ADC A, C
            add_a(c, (f & 0x10) != 0);
            return 4;
        case 0x8A: // ADC A, D
            add_a(d, (f & 0x10) != 0);
            return 4;
        case 0x8B: // ADC A, E
            add_a(e, (f & 0x10) != 0);
            return 4;
        case 0x8C: // ADC A, H
            add_a(h, (f & 0x10) != 0);
            return 4;
        case 0x8D: // ADC A, L
            add_a(l, (f & 0x10) != 0);
            return 4;
        case 0x8E: // ADC A, [HL]
            add_a(bus.read(hl()), (f & 0x10) != 0);
            return 8;
        case 0x8F: // ADC A, A
            add_a(a, (f & 0x10) != 0);
            return 4;

        // --- SUB: A = A - operand, flags Z 1 H C -------------------------------
        case 0x90: // SUB A, B
            sub_a(b, false);
            return 4;
        case 0x91: // SUB A, C
            sub_a(c, false);
            return 4;
        case 0x92: // SUB A, D
            sub_a(d, false);
            return 4;
        case 0x93: // SUB A, E
            sub_a(e, false);
            return 4;
        case 0x94: // SUB A, H
            sub_a(h, false);
            return 4;
        case 0x95: // SUB A, L
            sub_a(l, false);
            return 4;
        case 0x96: // SUB A, [HL]
            sub_a(bus.read(hl()), false);
            return 8;
        case 0x97: // SUB A, A
            sub_a(a, false);
            return 4;

        // --- SBC: SUB minus the carry flag -------------------------------------
        case 0x98: // SBC A, B
            sub_a(b, (f & 0x10) != 0);
            return 4;
        case 0x99: // SBC A, C
            sub_a(c, (f & 0x10) != 0);
            return 4;
        case 0x9A: // SBC A, D
            sub_a(d, (f & 0x10) != 0);
            return 4;
        case 0x9B: // SBC A, E
            sub_a(e, (f & 0x10) != 0);
            return 4;
        case 0x9C: // SBC A, H
            sub_a(h, (f & 0x10) != 0);
            return 4;
        case 0x9D: // SBC A, L
            sub_a(l, (f & 0x10) != 0);
            return 4;
        case 0x9E: // SBC A, [HL]
            sub_a(bus.read(hl()), (f & 0x10) != 0);
            return 8;
        case 0x9F: // SBC A, A
            sub_a(a, (f & 0x10) != 0);
            return 4;

        // --- Arithmetic with an 8-bit value written after the opcode ------
        case 0xCE: // ADC A, n8
            add_a(fetch(), (f & 0x10) != 0);
            return 8;
        case 0xD6: // SUB A, n8
            sub_a(fetch(), false);
            return 8;
        case 0xDE: // SBC A, n8
            sub_a(fetch(), (f & 0x10) != 0);
            return 8;

        // --- ADD HL, rr: 16-bit addition, flags - 0 H C ---------------------
        case 0x09: // ADD HL, BC
            add_hl(bc());
            return 8;
        case 0x19: // ADD HL, DE
            add_hl(de());
            return 8;
        case 0x29: // ADD HL, HL
            add_hl(hl());
            return 8;
        case 0x39: // ADD HL, SP
            add_hl(sp);
            return 8;

        // --- SP plus a signed 8-bit offset, flags 0 0 H C ------------------
        case 0xE8: // ADD SP, e8
            sp = sp_plus_offset();
            return 16;
        case 0xF8: // LD HL, SP + e8
            set_hl(sp_plus_offset());
            return 12;

        case 0xCB: // prefix: the next byte is from the CB table
            return execute_cb(fetch());

        // --- Rotations of A: like the CB ones, but Z is always 0 -------------
        case 0x07: // RLCA
            a = rotate_shift(0, a);
            f = f & 0x10;
            return 4;
        case 0x0F: // RRCA
            a = rotate_shift(1, a);
            f = f & 0x10;
            return 4;
        case 0x17: // RLA
            a = rotate_shift(2, a);
            f = f & 0x10;
            return 4;
        case 0x1F: // RRA
            a = rotate_shift(3, a);
            f = f & 0x10;
            return 4;

        // --- Flag and A tricks -----------------------------------------------
        case 0x2F: // CPL: flip every bit of A, flags - 1 1 -
            a = static_cast<uint8_t>(~a);
            f = f | 0x60;
            return 4;
        case 0x37: // SCF: set the carry, flags - 0 0 1
            f = static_cast<uint8_t>((f & 0x80) | 0x10);
            return 4;
        case 0x3F: // CCF: flip the carry, flags - 0 0 C
            f = static_cast<uint8_t>((f & 0x80) | ((f & 0x10) ^ 0x10));
            return 4;
        case 0x27: // DAA: turns A back into a decimal (BCD) number after ADD or SUB
            daa();
            return 4;

        case 0x76: // HALT

            halted = true;
            return 4;

        default:
            std::cerr << std::format("Unknown opcode {:02X} at {:04X}\n", opcode, pc - 1);
            return 0;
    }
}

int Cpu::execute_cb(uint8_t opcode) {
    switch (opcode) {
        case 0x38: { // SRL B
            bool carry = (b & 0x01) != 0;
            b = b >> 1;
            f = 0;
            if (b == 0) {
                f = f | 0x80;
            }
            if (carry) {
                f = f | 0x10;
            }
            return 8;
        }

        case 0x19: { // RR C
            bool carry = (c & 0x01) != 0;
            c = c >> 1;
            if ((f & 0x10) != 0) {
                c = c | 0x80;
            }
            f = 0;
            if (c == 0) {
                f = f | 0x80;
            }
            if (carry) {
                f = f | 0x10;
            }
            return 8;
        }
        case 0x40: { // BIT 0, B
            f = f & 0x10;
            f = f | 0x20;
            if ((b & 0x01) == 0) {
                f = f | 0x80;
            }
            return 8;
        }

        default:
            break;
    }

    // The other CB instructions all follow the same layout, so they are decoded
    // from the bits of the opcode instead of one case each:
    //   bits 7-6: the group (0 = rotations and shifts, 1 = BIT, 2 = RES, 3 = SET)
    //   bits 5-3: which rotation or shift (group 0), or which bit (groups 1 to 3)
    //   bits 2-0: the operand (0=B 1=C 2=D 3=E 4=H 5=L 6=[HL] 7=A)
    int group = opcode >> 6;
    int y = (opcode >> 3) & 7;
    int operand = opcode & 7;
    int cycles = (operand == 6) ? 16 : 8; // [HL] needs a read and a write in memory

    if (group == 0) { // RLC, RRC, RL, RR, SLA, SRA, SWAP, SRL
        write_r8(operand, rotate_shift(y, read_r8(operand)));
        return cycles;
    }
    if (group == 2) { // RES y, r: clear bit y
        write_r8(operand, static_cast<uint8_t>(read_r8(operand) & ~(1 << y)));
        return cycles;
    }
    if (group == 3) { // SET y, r: set bit y
        write_r8(operand, static_cast<uint8_t>(read_r8(operand) | (1 << y)));
        return cycles;
    }

    // group 1: BIT y, r, same steps as BIT 0, B. It only reads, so [HL] takes 12 cycles.
    f = f & 0x10; // keep C
    f = f | 0x20; // H is always 1
    if ((read_r8(operand) & (1 << y)) == 0) {
        f = f | 0x80; // Z: the tested bit is 0
    }
    return (operand == 6) ? 12 : 8;
}

void Cpu::daa() {
    // In BCD, each 4-bit half holds one decimal digit (0 to 9). After an addition,
    // a half that went past 9 (or carried) needs 6 more to skip A to F.
    // After a subtraction, the same halves need 6 less.
    bool subtract = (f & 0x40) != 0;
    bool half_carry = (f & 0x20) != 0;
    bool carry = (f & 0x10) != 0;
    int correction = 0;
    if (!subtract) {
        if (half_carry || (a & 0x0F) > 0x09) {
            correction = correction | 0x06;
        }
        if (carry || a > 0x99) {
            correction = correction | 0x60;
            carry = true;
        }
        a = static_cast<uint8_t>(a + correction);
    } else {
        if (half_carry) {
            correction = correction | 0x06;
        }
        if (carry) {
            correction = correction | 0x60;
        }
        a = static_cast<uint8_t>(a - correction);
    }
    f = f & 0x40; // N is kept, H is always 0
    if (a == 0) {
        f = f | 0x80;
    }
    if (carry) {
        f = f | 0x10;
    }
}

uint8_t Cpu::read_r8(int index) const {
    switch (index) {
        case 0:
            return b;
        case 1:
            return c;
        case 2:
            return d;
        case 3:
            return e;
        case 4:
            return h;
        case 5:
            return l;
        case 6:
            return bus.read(hl());
        default:
            return a;
    }
}

void Cpu::write_r8(int index, uint8_t value) {
    switch (index) {
        case 0:
            b = value;
            break;
        case 1:
            c = value;
            break;
        case 2:
            d = value;
            break;
        case 3:
            e = value;
            break;
        case 4:
            h = value;
            break;
        case 5:
            l = value;
            break;
        case 6:
            bus.write(hl(), value);
            break;
        default:
            a = value;
            break;
    }
}

uint8_t Cpu::rotate_shift(int kind, uint8_t value) {
    bool old_carry = (f & 0x10) != 0;
    bool carry = false;
    uint8_t result = 0;
    switch (kind) {
        case 0: // RLC: rotate left, bit 7 goes to C and back into bit 0
            carry = (value & 0x80) != 0;
            result = static_cast<uint8_t>((value << 1) | (carry ? 1 : 0));
            break;
        case 1: // RRC: rotate right, bit 0 goes to C and back into bit 7
            carry = (value & 0x01) != 0;
            result = static_cast<uint8_t>((value >> 1) | (carry ? 0x80 : 0));
            break;
        case 2: // RL: rotate left through C (the old C enters bit 0)
            carry = (value & 0x80) != 0;
            result = static_cast<uint8_t>((value << 1) | (old_carry ? 1 : 0));
            break;
        case 3: // RR: rotate right through C (the old C enters bit 7), like RR C
            carry = (value & 0x01) != 0;
            result = static_cast<uint8_t>((value >> 1) | (old_carry ? 0x80 : 0));
            break;
        case 4: // SLA: shift left, a 0 enters bit 0
            carry = (value & 0x80) != 0;
            result = static_cast<uint8_t>(value << 1);
            break;
        case 5: // SRA: shift right, bit 7 keeps its value (the sign stays)
            carry = (value & 0x01) != 0;
            result = static_cast<uint8_t>((value >> 1) | (value & 0x80));
            break;
        case 6: // SWAP: exchange the high and low 4 bits, C is 0
            result = static_cast<uint8_t>((value << 4) | (value >> 4));
            break;
        default: // SRL: shift right, a 0 enters bit 7, like SRL B
            carry = (value & 0x01) != 0;
            result = static_cast<uint8_t>(value >> 1);
            break;
    }
    f = 0; // N and H are always 0
    if (result == 0) {
        f = f | 0x80;
    }
    if (carry) {
        f = f | 0x10;
    }
    return result;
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

uint8_t Cpu::dec8(uint8_t value) {
    uint8_t result = static_cast<uint8_t>(value - 1);
    f = f & 0x10; // clear Z, N, H; keep C
    if (result == 0) {
        f = f | 0x80; // Z: the result is 0
    }
    f = f | 0x40; // N: it is a subtraction
    if ((result & 0x0F) == 0x0F) {
        f = f | 0x20; // H: the low 4 bits borrowed (0 became F)
    }
    return result;
}

void Cpu::or_a(uint8_t value) {
    a = static_cast<uint8_t>(a | value);
    f = 0; // N, H and C are always 0
    if (a == 0) {
        f = f | 0x80; // Z: the result is 0
    }
}

void Cpu::and_a(uint8_t value) {
    a = static_cast<uint8_t>(a & value);
    f = 0x20; // H is always 1 for AND, N and C are 0
    if (a == 0) {
        f = f | 0x80; // Z: the result is 0
    }
}

void Cpu::xor_a(uint8_t value) {
    a = static_cast<uint8_t>(a ^ value);
    f = 0; // N, H and C are always 0
    if (a == 0) {
        f = f | 0x80; // Z: the result is 0
    }
}

void Cpu::add_a(uint8_t value, bool carry) {
    int carry_in = carry ? 1 : 0;
    int result = a + value + carry_in; // the full sum, can go past FF
    f = 0;                             // N: it is an addition
    if ((result & 0xFF) == 0) {
        f = f | 0x80; // Z: what A keeps is 0
    }
    if ((a & 0x0F) + (value & 0x0F) + carry_in > 0x0F) {
        f = f | 0x20; // H: carry out of the low 4 bits
    }
    if (result > 0xFF) {
        f = f | 0x10; // C: the sum does not fit in one byte
    }
    a = static_cast<uint8_t>(result);
}

void Cpu::sub_a(uint8_t value, bool carry) {
    int carry_in = carry ? 1 : 0;
    int result = a - value - carry_in; // can go below 0
    f = 0x40;                          // N: it is a subtraction
    if ((result & 0xFF) == 0) {
        f = f | 0x80; // Z: what A keeps is 0
    }
    if ((a & 0x0F) - (value & 0x0F) - carry_in < 0) {
        f = f | 0x20; // H: borrow on the low 4 bits
    }
    if (result < 0) {
        f = f | 0x10; // C: borrow, the result went below 0
    }
    a = static_cast<uint8_t>(result & 0xFF);
}

void Cpu::add_hl(uint16_t value) {
    int result = hl() + value;
    f = f & 0x80; // Z is not touched, N is 0
    if ((hl() & 0x0FFF) + (value & 0x0FFF) > 0x0FFF) {
        f = f | 0x20; // H: carry out of bit 11
    }
    if (result > 0xFFFF) {
        f = f | 0x10; // C: carry out of bit 15
    }
    set_hl(static_cast<uint16_t>(result & 0xFFFF));
}

uint16_t Cpu::sp_plus_offset() {
    uint8_t byte = fetch();
    int8_t offset = static_cast<int8_t>(byte);
    f = 0; // Z and N are 0; H and C come from the low byte, as an unsigned addition
    if ((sp & 0x0F) + (byte & 0x0F) > 0x0F) {
        f = f | 0x20;
    }
    if ((sp & 0xFF) + byte > 0xFF) {
        f = f | 0x10;
    }
    return static_cast<uint16_t>(sp + offset);
}

void Cpu::cp_a(uint8_t value) {
    f = 0x40; // N: it is a subtraction
    if (a == value) {
        f = f | 0x80; // Z: A equals value
    }
    if ((a & 0x0F) < (value & 0x0F)) {
        f = f | 0x20; // H: borrow on the low 4 bits
    }
    if (a < value) {
        f = f | 0x10; // C: A is smaller than value
    }
}

uint16_t Cpu::af() const { return static_cast<uint16_t>((a << 8) | f); }

void Cpu::set_af(uint16_t value) {
    a = static_cast<uint8_t>(value >> 8);
    f = static_cast<uint8_t>(value & 0xF0); // the low 4 bits of F do not exist
}

// Same steps as CALL: high byte first, at the lower address each time
void Cpu::push16(uint16_t value) {
    sp--;
    bus.write(sp, static_cast<uint8_t>(value >> 8));
    sp--;
    bus.write(sp, static_cast<uint8_t>(value & 0xFF));
}

// Same steps as RET: low byte first, SP goes back up
uint16_t Cpu::pop16() {
    uint8_t low = bus.read(sp);
    sp++;
    uint8_t high = bus.read(sp);
    sp++;
    return static_cast<uint16_t>((high << 8) | low);
}

uint16_t Cpu::program_counter() const { return pc; }
bool Cpu::is_halted() const { return halted; }

std::string Cpu::state() const {
    return std::format(
        "A:{:02X} F:{:02X} B:{:02X} C:{:02X} D:{:02X} E:{:02X} H:{:02X} L:{:02X} "
        "SP:{:04X} PC:{:04X} PCMEM:{:02X},{:02X},{:02X},{:02X}",
        a, f, b, c, d, e, h, l, sp, pc, bus.read(pc), bus.read(static_cast<uint16_t>(pc + 1)),
        bus.read(static_cast<uint16_t>(pc + 2)), bus.read(static_cast<uint16_t>(pc + 3)));
}
