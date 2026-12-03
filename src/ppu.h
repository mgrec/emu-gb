#pragma once
#include <cstdint>
#include <array>

class Ppu {
public:
    uint8_t tick(int cycles); // interrupts to request: bit 0 VBlank, bit 1 STAT
    uint8_t ly() const;
    uint8_t read_vram(uint16_t address) const;
    void write_vram(uint16_t address, uint8_t value);
    uint8_t read_oam(uint16_t address) const;
    void write_oam(uint16_t address, uint8_t value);
    uint8_t read(uint16_t address) const;        // the screen registers, FF40 to FF4B
    void write(uint16_t address, uint8_t value); // the screen registers, FF40 to FF4B
    const uint32_t* frame() const; // the finished image: 160 x 144 colors, row after row

private:
    uint8_t line = 0;
    int line_cycles = 0;
    std::array<uint8_t, 0x2000> vram{};
    std::array<uint8_t, 0xA0> oam{};
    uint8_t lcdc = 0x91;
    uint8_t scy = 0;
    uint8_t scx = 0;
    uint8_t bgp = 0xFC;
    uint8_t wy = 0;
    uint8_t wx = 0;
    uint8_t obp0 = 0xFF;
    uint8_t obp1 = 0xFF;
    uint8_t lyc = 0;         // FF45: the line that rings the STAT interrupt
    uint8_t stat = 0;        // FF41: bit 6 = ring when LY = LYC (bits 3-6 writable)
    uint8_t window_line = 0; // the window's own line counter
    uint8_t tile_color(uint16_t tile_address, int x, int y) const; // color number 0-3 of one pixel
    uint16_t
    tile_data_address(uint8_t tile_number) const;  // where a background or window tile starts
    std::array<uint32_t, 160 * 144> framebuffer{}; // the image being drawn
    void draw_line();                     // draws line LY of the background into the framebuffer
    void draw_sprites();                  // draws the sprites of line LY over the background
    std::array<uint8_t, 160> bg_colors{}; // color number (0-3) of the background at each pixel
};
