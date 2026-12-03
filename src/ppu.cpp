#include "ppu.h"

uint8_t Ppu::tick(int cycles) {
    if ((lcdc & 0x80) == 0) {
        line = 0;
        line_cycles = 0;
        window_line = 0;
        return 0;
    }
    uint8_t requests = 0;
    line_cycles = line_cycles + cycles;
    while (line_cycles >= 456) {
        line_cycles = line_cycles - 456;
        if (line < 144) {
            draw_line();
            draw_sprites();
        }
        line++;
        if (line == 144) {
            requests = requests | 0x01;
        }
        if (line == 154) {
            line = 0;
            window_line = 0;
        }
        if (line == lyc && (stat & 0x40) != 0) {
            requests = requests | 0x02;
        }
    }
    return requests;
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
        case 0xFF4A:
            return wy;
        case 0xFF4B:
            return wx;
        case 0xFF48:
            return obp0;
        case 0xFF49:
            return obp1;
        case 0xFF45:
            return lyc;
        case 0xFF41:
            if (line == lyc) {
                return 0x80 | stat | 0x04;
            }
            return 0x80 | stat;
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
        case 0xFF4A:
            wy = value;
            break;
        case 0xFF4B:
            wx = value;
            break;
        case 0xFF48:
            obp0 = value;
            break;
        case 0xFF49:
            obp1 = value;
            break;
        case 0xFF45:
            lyc = value;
            break;
        case 0xFF41:
            stat = value & 0x78;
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
    if ((lcdc & 0x01) == 0) {
        for (int x = 0; x <= 159; x++) {
            framebuffer[line * 160 + x] = shades[0];
            bg_colors[x] = 0;
        }
        return;
    }

    uint16_t bg_map = 0x9800;
    if ((lcdc & 0x08) != 0) {
        bg_map = 0x9C00;
    }
    uint16_t window_map = 0x9800;
    if ((lcdc & 0x40) != 0) {
        window_map = 0x9C00;
    }
    bool window_on_line = (lcdc & 0x20) != 0 && line >= wy;
    bool window_drawn = false;
    for (int x = 0; x <= 159; x++) {
        uint8_t bg_x = x + scx;
        uint8_t bg_y = line + scy;
        uint16_t map = bg_map;
        if (window_on_line && x + 7 >= wx) {
            bg_x = x + 7 - wx;
            bg_y = window_line;
            map = window_map;
            window_drawn = true;
        }
        uint16_t map_address = map + (bg_y / 8) * 32 + bg_x / 8;
        uint8_t tile_number = read_vram(map_address);
        uint16_t tile_address = tile_data_address(tile_number);
        uint8_t color = tile_color(tile_address, bg_x % 8, bg_y % 8);
        bg_colors[x] = color;
        uint32_t shade = shades[(bgp >> (color * 2)) & 3];
        framebuffer[line * 160 + x] = shade;
    }
    if (window_drawn) {
        window_line++;
    }
}

uint16_t Ppu::tile_data_address(uint8_t tile_number) const {
    if ((lcdc & 0x10) != 0) {
        return 0x8000 + tile_number * 16;
    } else {
        return 0x9000 + static_cast<int8_t>(tile_number) * 16;
    }
}

uint8_t Ppu::read_oam(uint16_t address) const { return oam[address - 0xFE00]; }

void Ppu::write_oam(uint16_t address, uint8_t value) { oam[address - 0xFE00] = value; }

void Ppu::draw_sprites() {
    const uint32_t shades[4] = {0xFF9BBC0F, 0xFF8BAC0F, 0xFF306230,
                                0xFF0F380F}; // lightest to darkest
    if ((lcdc & 0x02) == 0) {
        return;
    }
    int height = 8;
    if (lcdc & 0x04) {
        height = 16;
    }
    std::array<int, 10> found{};
    int count = 0;
    for (int i = 0; i <= 39; i++) {
        int sprite_y = oam[i * 4] - 16;
        if (line >= sprite_y && line < sprite_y + height) {
            found[count] = i;
            count++;
            if (count == 10) {
                break;
            }
        }
    }
    for (int x = 0; x <= 159; x++) {
        int best = -1;
        int best_x = 0;
        uint8_t best_color = 0;
        for (int n = 0; n < count; n++) {
            int i = found[n];
            int sprite_x = oam[i * 4 + 1] - 8;
            if (x < sprite_x || x >= sprite_x + 8) {
                continue;
            }
            uint8_t attributes = oam[i * 4 + 3];
            int px = x - sprite_x;
            int py = line - (oam[i * 4] - 16);
            if ((attributes & 0x20) != 0) {
                px = 7 - px;
            }
            if ((attributes & 0x40) != 0) {
                py = height - 1 - py;
            }
            uint8_t tile = oam[i * 4 + 2];
            if (height == 16) {
                tile = tile & 0xFE;
            }
            uint8_t color = tile_color(0x8000 + tile * 16, px, py);
            if (color == 0) {
                continue;
            }
            if (best == -1 || sprite_x < best_x) {
                best = i;
                best_x = sprite_x;
                best_color = color;
            }
        }
        if (best == -1) {
            continue;
        }
        uint8_t best_attributes = oam[best * 4 + 3];
        if ((best_attributes & 0x80) != 0 && bg_colors[x] != 0) {
            continue;
        }
        uint8_t palette = obp0;
        if ((best_attributes & 0x10) != 0) {
            palette = obp1;
        }
        framebuffer[line * 160 + x] = shades[(palette >> (best_color * 2)) & 3];
    }
}
