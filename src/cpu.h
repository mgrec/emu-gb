#pragma once
#include "bus.h"
#include <cstdint>
#include <string>

class Cpu {
public:
    explicit Cpu(Bus& bus);
    int step();
    std::string state() const;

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

    // 16-bit register pairs, glued from two 8-bit registers (high, low)
    uint16_t bc() const;
    uint16_t de() const;
    uint16_t hl() const;
    void set_bc(uint16_t value);
    void set_de(uint16_t value);
    void set_hl(uint16_t value);

    // INC on an 8-bit value: returns value + 1 and sets the flags (Z 0 H -)
    uint8_t inc8(uint8_t value);
};
