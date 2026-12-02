#include "ppu.h"

bool Ppu::tick(int cycles) {
    bool vblank = false;
    line_cycles = line_cycles + cycles;
    while (line_cycles >= 456) {
        line_cycles = line_cycles - 456;
        if (line < 144) {
            draw_line();
        }
        line++;
        if (line == 144) {
            vblank = true;
        }
        if (line == 154) {
            line = 0;
        }
    }
    return vblank;
}

uint8_t Ppu::ly() const { return line; }

uint8_t Ppu::read_vram(uint16_t address) const { return vram[address - 0x8000]; }

void Ppu::write_vram(uint16_t address, uint8_t value) { vram[address - 0x8000] = value; }

uint8_t Ppu::read(uint16_t address) const {
    switch (address) {
        case 0xFF40:
            return lcdc;
        case 0xFF42:
            return scy;
        case 0xFF43:
            return scx;
        default:
            return bgp;
    }
}

void Ppu::write(uint16_t address, uint8_t value) {
    switch (address) {
        case 0xFF40:
            lcdc = value;
            break;
        case 0xFF42:
            scy = value;
            break;
        case 0xFF43:
            scx = value;
            break;
        default:
            bgp = value;
            break;
    }
}

uint8_t Ppu::tile_color(uint16_t tile_address, int x, int y) const {
    uint16_t low_address = tile_address + y * 2;
    uint8_t low = read_vram(low_address);

    uint16_t high_address = low_address + 1;
    uint8_t high = read_vram(high_address);

    int low_bit = (low >> (7 - x)) & 1;
    int high_bit = (high >> (7 - x)) & 1;

    return high_bit * 2 + low_bit;
}

const uint32_t* Ppu::frame() const { return framebuffer.data(); }

void Ppu::draw_line() {
    const uint32_t shades[4] = {0xFF9BBC0F, 0xFF8BAC0F, 0xFF306230,
                                0xFF0F380F}; // lightest to darkest

    for (int x = 0; x <= 159; x++) {
        uint8_t bg_x = x + scx;
        uint8_t bg_y = line + scy;
        uint16_t map_address = 0x9800 + (bg_y / 8) * 32 + bg_x / 8;
        uint8_t tile_number = read_vram(map_address);
        uint16_t tile_address = 0x8000 + tile_number * 16;
        uint8_t color = tile_color(tile_address, bg_x % 8, bg_y % 8);
        uint32_t shade = shades[(bgp >> (color * 2)) & 3];
        framebuffer[line * 160 + x] = shade;
    }
}
