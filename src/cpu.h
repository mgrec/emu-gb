#pragma once
#include "bus.h"
#include <cstdint>
#include <string>

class Cpu {
public:
    explicit Cpu(Bus& bus);
    int step();
    std::string state() const;
    uint16_t program_counter() const;
    bool is_halted() const;

private:
    uint8_t a = 0x01;
    uint8_t f = 0xB0;
    uint8_t b = 0x00;
    uint8_t c = 0x13;
    uint8_t d = 0x00;
    uint8_t e = 0xD8;
    uint8_t h = 0x01;
    uint8_t l = 0x4D;
    uint16_t sp = 0xFFFE;
    uint16_t pc = 0x0100;
    Bus& bus;
    uint8_t fetch();
    uint16_t fetch16();
    bool ime = false;
    bool ime_scheduled = false;
    bool halted = false;

    // 16-bit register pairs, glued from two 8-bit registers (high, low)
    uint16_t bc() const;
    uint16_t de() const;
    uint16_t hl() const;
    void set_bc(uint16_t value);
    void set_de(uint16_t value);
    void set_hl(uint16_t value);

    // INC on an 8-bit value: returns value + 1 and sets the flags (Z 0 H -)
    uint8_t inc8(uint8_t value);
    // DEC on an 8-bit value: returns value - 1 and sets the flags (Z 1 H -)
    uint8_t dec8(uint8_t value);
    // OR on A: A = A | value, flags Z 0 0 0 (same steps as OR C)
    void or_a(uint8_t value);
    // AND on A: A = A & value, flags Z 0 1 0 (same steps as AND A, n8)
    void and_a(uint8_t value);
    // XOR on A: A = A ^ value, flags Z 0 0 0 (same steps as XOR A, C)
    void xor_a(uint8_t value);
    // ADD / ADC on A: A = A + value (+ 1 if carry), flags Z 0 H C (same steps as ADD A, n8)
    void add_a(uint8_t value, bool carry);
    // SUB / SBC on A: A = A - value (- 1 if carry), flags Z 1 H C
    void sub_a(uint8_t value, bool carry);
    // ADD HL, rr: 16-bit addition, flags - 0 H C (H and C from bits 11 and 15)
    void add_hl(uint16_t value);
    // SP + a signed 8-bit offset read after the opcode, flags 0 0 H C
    uint16_t sp_plus_offset();
    // CP on A: compares A with value (A - value, result thrown away), flags Z 1 H C
    void cp_a(uint8_t value);

    // AF pair: A is the high byte, F the low byte (its low 4 bits are always 0)
    uint16_t af() const;
    void set_af(uint16_t value);

    // The stack: push16 puts a 16-bit value on top (SP goes down by 2),
    // pop16 takes the value on top back (SP goes up by 2)
    void push16(uint16_t value);
    uint16_t pop16();
    int execute_cb(uint8_t opcode);

    // The operand of a CB instruction, by index: 0=B 1=C 2=D 3=E 4=H 5=L 6=[HL] 7=A
    uint8_t read_r8(int index) const;
    void write_r8(int index, uint8_t value);
    // The 8 rotations and shifts of the CB table (kind 0 to 7), flags Z 0 0 C
    uint8_t rotate_shift(int kind, uint8_t value);
    // DAA: fixes A after an addition or subtraction of two BCD numbers (00 to 99)
    void daa();
};
