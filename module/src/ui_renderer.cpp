// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui_renderer.h"
#include "dktf_stage_coords.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace dktf::ui {

namespace {

using theme::Rgba;

constexpr float kPi = 3.14159265358979323846f;

inline uint8_t clamp_u8(int v) {
    return static_cast<uint8_t>(std::clamp(v, 0, 255));
}

inline Rgba lerp_rgba(Rgba a, Rgba b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return Rgba{
        clamp_u8(static_cast<int>(a.r + (b.r - a.r) * t)),
        clamp_u8(static_cast<int>(a.g + (b.g - a.g) * t)),
        clamp_u8(static_cast<int>(a.b + (b.b - a.b) * t)),
        clamp_u8(static_cast<int>(a.a + (b.a - a.a) * t)),
    };
}

inline void blend_pixel(Canvas& c, int x, int y, Rgba src) {
    if (x < 0 || y < 0 || x >= c.width || y >= c.height || src.a == 0)
        return;
    if (c.clip_enabled && (x < c.clip_x0 || y < c.clip_y0 || x >= c.clip_x1 || y >= c.clip_y1))
        return;
    const size_t idx = (static_cast<size_t>(y) * static_cast<size_t>(c.width) + static_cast<size_t>(x)) * 4u;
    if (src.a == 255) {
        c.rgba[idx + 0] = src.r;
        c.rgba[idx + 1] = src.g;
        c.rgba[idx + 2] = src.b;
        c.rgba[idx + 3] = 255;
        return;
    }
    const float sa = src.a / 255.0f;
    const float da = 1.0f - sa;
    c.rgba[idx + 0] = clamp_u8(static_cast<int>(src.r * sa + c.rgba[idx + 0] * da));
    c.rgba[idx + 1] = clamp_u8(static_cast<int>(src.g * sa + c.rgba[idx + 1] * da));
    c.rgba[idx + 2] = clamp_u8(static_cast<int>(src.b * sa + c.rgba[idx + 2] * da));
    c.rgba[idx + 3] = clamp_u8(static_cast<int>(255.0f * (sa + (c.rgba[idx + 3] / 255.0f) * da)));
}

void fill_rect(Canvas& c, int x, int y, int w, int h, Rgba col) {
    const int x0 = std::max(0, x);
    const int y0 = std::max(0, y);
    const int x1 = std::min(c.width, x + w);
    const int y1 = std::min(c.height, y + h);
    for (int py = y0; py < y1; ++py) {
        for (int px = x0; px < x1; ++px) {
            blend_pixel(c, px, py, col);
        }
    }
}

float sd_round_rect(float px, float py, float cx, float cy, float hw, float hh, float r) {
    const float qx = std::abs(px - cx) - (hw - r);
    const float qy = std::abs(py - cy) - (hh - r);
    const float ox = std::max(qx, 0.0f);
    const float oy = std::max(qy, 0.0f);
    return std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - r;
}

void fill_round_rect(Canvas& c, int x, int y, int w, int h, int radius, Rgba fill) {
    if (w <= 0 || h <= 0)
        return;
    const float r = static_cast<float>(std::min({radius, w / 2, h / 2}));
    const float cx = x + w * 0.5f;
    const float cy = y + h * 0.5f;
    const float hw = w * 0.5f;
    const float hh = h * 0.5f;
    const int x0 = std::max(0, x - 1);
    const int y0 = std::max(0, y - 1);
    const int x1 = std::min(c.width, x + w + 1);
    const int y1 = std::min(c.height, y + h + 1);
    const int ir = static_cast<int>(std::ceil(r)) + 1;
    const int ix0 = std::max(x0, x + ir);
    const int ix1 = std::min(x1, x + w - ir);
    const int iy0 = std::max(y0, y + ir);
    const int iy1 = std::min(y1, y + h - ir);
    for (int py = y0; py < y1; ++py) {
        const bool mid_y = (py >= iy0 && py < iy1);
        for (int px = x0; px < x1; ++px) {
            if (mid_y && px >= ix0 && px < ix1) {
                const int run_end = ix1;
                if (fill.a == 255) {
                    const size_t row_off = static_cast<size_t>(py) * static_cast<size_t>(c.width);
                    for (int rx = px; rx < run_end; ++rx) {
                        const size_t idx = (row_off + static_cast<size_t>(rx)) * 4u;
                        c.rgba[idx + 0] = fill.r;
                        c.rgba[idx + 1] = fill.g;
                        c.rgba[idx + 2] = fill.b;
                        c.rgba[idx + 3] = 255;
                    }
                } else {
                    for (int rx = px; rx < run_end; ++rx) {
                        blend_pixel(c, rx, py, fill);
                    }
                }
                px = run_end - 1;
                continue;
            }
            const float d = sd_round_rect(px + 0.5f, py + 0.5f, cx, cy, hw, hh, r);
            if (d <= 0.7f) {
                const float cov = std::clamp(0.7f - d, 0.0f, 1.0f);
                Rgba p = fill;
                p.a = clamp_u8(static_cast<int>(fill.a * cov));
                blend_pixel(c, px, py, p);
            }
        }
    }
}

void stroke_round_rect(Canvas& c, int x, int y, int w, int h, int radius, int thickness, Rgba col) {
    if (w <= 0 || h <= 0 || thickness <= 0)
        return;
    const float r = static_cast<float>(std::min({radius, w / 2, h / 2}));
    const float cx = x + w * 0.5f;
    const float cy = y + h * 0.5f;
    const float hw = w * 0.5f;
    const float hh = h * 0.5f;
    const float t = static_cast<float>(thickness);
    const int x0 = std::max(0, x - 1);
    const int y0 = std::max(0, y - 1);
    const int x1 = std::min(c.width, x + w + 1);
    const int y1 = std::min(c.height, y + h + 1);
    const int ir = static_cast<int>(std::ceil(r)) + thickness + 2;
    const int ix0 = std::max(x0, x + ir);
    const int ix1 = std::min(x1, x + w - ir);
    const int iy0 = std::max(y0, y + ir);
    const int iy1 = std::min(y1, y + h - ir);
    for (int py = y0; py < y1; ++py) {
        const bool mid_y = (py >= iy0 && py < iy1);
        for (int px = x0; px < x1; ++px) {
            if (mid_y && px >= ix0 && px < ix1) {
                px = ix1 - 1;
                continue;
            }
            const float d = sd_round_rect(px + 0.5f, py + 0.5f, cx, cy, hw, hh, r);
            if (d <= 0.6f && d >= -t - 0.6f) {
                const float cov_out = std::clamp(0.6f - d, 0.0f, 1.0f);
                const float cov_in = std::clamp(d + t + 0.6f, 0.0f, 1.0f);
                const float cov = std::min(cov_out, cov_in);
                Rgba p = col;
                p.a = clamp_u8(static_cast<int>(col.a * cov));
                blend_pixel(c, px, py, p);
            }
        }
    }
}

void fill_circle(Canvas& c, float cx, float cy, float r, Rgba col) {
    const int x0 = std::max(0, static_cast<int>(std::floor(cx - r - 1.5f)));
    const int y0 = std::max(0, static_cast<int>(std::floor(cy - r - 1.5f)));
    const int x1 = std::min(c.width, static_cast<int>(std::ceil(cx + r + 1.5f)));
    const int y1 = std::min(c.height, static_cast<int>(std::ceil(cy + r + 1.5f)));
    for (int py = y0; py < y1; ++py) {
        for (int px = x0; px < x1; ++px) {
            const float dx = (px + 0.5f) - cx;
            const float dy = (py + 0.5f) - cy;
            const float d = std::sqrt(dx * dx + dy * dy) - r;
            if (d <= 0.75f) {
                const float cov = std::clamp(0.75f - d, 0.0f, 1.0f);
                Rgba p = col;
                p.a = clamp_u8(static_cast<int>(col.a * cov));
                blend_pixel(c, px, py, p);
            }
        }
    }
}

// ---- Clean-Room 5x7 (+2px descender) Bitmap Font (ASCII 32..126) ----
struct Glyph5x9 {
    uint16_t cols[5];
};

constexpr Glyph5x9 kFont5x9[95] = {
    {{0x00,0x00,0x00,0x00,0x00}}, // ' '
    {{0x00,0x00,0x5F,0x00,0x00}}, // '!'
    {{0x00,0x07,0x00,0x07,0x00}}, // '"'
    {{0x14,0x7F,0x14,0x7F,0x14}}, // '#'
    {{0x24,0x2A,0x7F,0x2A,0x12}}, // '$'
    {{0x23,0x13,0x08,0x64,0x62}}, // '%'
    {{0x36,0x49,0x55,0x22,0x50}}, // '&'
    {{0x00,0x05,0x03,0x00,0x00}}, // '''
    {{0x00,0x1C,0x22,0x41,0x00}}, // '('
    {{0x00,0x41,0x22,0x1C,0x00}}, // ')'
    {{0x14,0x08,0x3E,0x08,0x14}}, // '*'
    {{0x08,0x08,0x3E,0x08,0x08}}, // '+'
    {{0x00,0x50,0x30,0x00,0x00}}, // ','
    {{0x08,0x08,0x08,0x08,0x08}}, // '-'
    {{0x00,0x60,0x60,0x00,0x00}}, // '.'
    {{0x20,0x10,0x08,0x04,0x02}}, // '/'
    {{0x3E,0x51,0x49,0x45,0x3E}}, // '0'
    {{0x00,0x42,0x7F,0x40,0x00}}, // '1'
    {{0x42,0x61,0x51,0x49,0x46}}, // '2'
    {{0x21,0x41,0x45,0x4B,0x31}}, // '3'
    {{0x18,0x14,0x12,0x7F,0x10}}, // '4'
    {{0x27,0x45,0x45,0x45,0x39}}, // '5'
    {{0x3C,0x4A,0x49,0x49,0x30}}, // '6'
    {{0x01,0x71,0x09,0x05,0x03}}, // '7'
    {{0x36,0x49,0x49,0x49,0x36}}, // '8'
    {{0x06,0x49,0x49,0x29,0x1E}}, // '9'
    {{0x00,0x36,0x36,0x00,0x00}}, // ':'
    {{0x00,0x56,0x36,0x00,0x00}}, // ';'
    {{0x08,0x14,0x22,0x41,0x00}}, // '<'
    {{0x14,0x14,0x14,0x14,0x14}}, // '='
    {{0x00,0x41,0x22,0x14,0x08}}, // '>'
    {{0x02,0x01,0x51,0x09,0x06}}, // '?'
    {{0x32,0x49,0x79,0x41,0x3E}}, // '@'
    {{0x7E,0x11,0x11,0x11,0x7E}}, // 'A'
    {{0x7F,0x49,0x49,0x49,0x36}}, // 'B'
    {{0x3E,0x41,0x41,0x41,0x22}}, // 'C'
    {{0x7F,0x41,0x41,0x22,0x1C}}, // 'D'
    {{0x7F,0x49,0x49,0x49,0x41}}, // 'E'
    {{0x7F,0x09,0x09,0x09,0x01}}, // 'F'
    {{0x3E,0x41,0x49,0x49,0x7A}}, // 'G'
    {{0x7F,0x08,0x08,0x08,0x7F}}, // 'H'
    {{0x00,0x41,0x7F,0x41,0x00}}, // 'I'
    {{0x20,0x40,0x41,0x3F,0x01}}, // 'J'
    {{0x7F,0x08,0x14,0x22,0x41}}, // 'K'
    {{0x7F,0x40,0x40,0x40,0x40}}, // 'L'
    {{0x7F,0x02,0x0C,0x02,0x7F}}, // 'M'
    {{0x7F,0x04,0x08,0x10,0x7F}}, // 'N'
    {{0x3E,0x41,0x41,0x41,0x3E}}, // 'O'
    {{0x7F,0x09,0x09,0x09,0x06}}, // 'P'
    {{0x3E,0x41,0x51,0x21,0x5E}}, // 'Q'
    {{0x7F,0x09,0x19,0x29,0x46}}, // 'R'
    {{0x46,0x49,0x49,0x49,0x31}}, // 'S'
    {{0x01,0x01,0x7F,0x01,0x01}}, // 'T'
    {{0x3F,0x40,0x40,0x40,0x3F}}, // 'U'
    {{0x1F,0x20,0x40,0x20,0x1F}}, // 'V'
    {{0x3F,0x40,0x38,0x40,0x3F}}, // 'W'
    {{0x63,0x14,0x08,0x14,0x63}}, // 'X'
    {{0x07,0x08,0x70,0x08,0x07}}, // 'Y'
    {{0x61,0x51,0x49,0x45,0x43}}, // 'Z'
    {{0x00,0x7F,0x41,0x41,0x00}}, // '['
    {{0x02,0x04,0x08,0x10,0x20}}, // '\'
    {{0x00,0x41,0x41,0x7F,0x00}}, // ']'
    {{0x04,0x02,0x01,0x02,0x04}}, // '^'
    {{0x40,0x40,0x40,0x40,0x40}}, // '_'
    {{0x00,0x01,0x02,0x04,0x00}}, // '`'
    {{0x20,0x54,0x54,0x54,0x78}}, // 'a'
    {{0x7F,0x48,0x44,0x44,0x38}}, // 'b'
    {{0x38,0x44,0x44,0x44,0x20}}, // 'c'
    {{0x38,0x44,0x44,0x48,0x7F}}, // 'd'
    {{0x38,0x54,0x54,0x54,0x18}}, // 'e'
    {{0x08,0x7E,0x09,0x01,0x02}}, // 'f'
    {{0x018,0x124,0x124,0x124,0x0FC}}, // 'g' (descender)
    {{0x7F,0x08,0x04,0x04,0x78}}, // 'h'
    {{0x00,0x44,0x7D,0x40,0x00}}, // 'i'
    {{0x080,0x100,0x104,0x0FD,0x000}}, // 'j' (descender)
    {{0x7F,0x10,0x28,0x44,0x00}}, // 'k'
    {{0x00,0x41,0x7F,0x40,0x00}}, // 'l'
    {{0x7C,0x04,0x18,0x04,0x78}}, // 'm'
    {{0x7C,0x08,0x04,0x04,0x78}}, // 'n'
    {{0x38,0x44,0x44,0x44,0x38}}, // 'o'
    {{0x1FC,0x024,0x024,0x024,0x018}}, // 'p' (descender)
    {{0x018,0x024,0x024,0x024,0x1FC}}, // 'q' (descender)
    {{0x7C,0x08,0x04,0x04,0x08}}, // 'r'
    {{0x48,0x54,0x54,0x54,0x20}}, // 's'
    {{0x04,0x3F,0x44,0x40,0x20}}, // 't'
    {{0x3C,0x40,0x40,0x20,0x7C}}, // 'u'
    {{0x1C,0x20,0x40,0x20,0x1C}}, // 'v'
    {{0x3C,0x40,0x30,0x40,0x3C}}, // 'w'
    {{0x44,0x28,0x10,0x28,0x44}}, // 'x'
    {{0x01C,0x120,0x120,0x120,0x0FC}}, // 'y' (descender)
    {{0x44,0x64,0x54,0x4C,0x44}}, // 'z'
    {{0x00,0x08,0x36,0x41,0x00}}, // '{'
    {{0x00,0x00,0x7F,0x00,0x00}}, // '|'
    {{0x00,0x41,0x36,0x08,0x00}}, // '}'
    {{0x10,0x08,0x08,0x10,0x08}}, // '~'
};

int measure_text_w(std::string_view s, int scale) {
    if (s.empty())
        return 0;
    return static_cast<int>(s.size()) * 6 * scale - scale;
}

void draw_text(Canvas& c, int x, int y, std::string_view s, int scale, Rgba col, bool shadow = true) {
    int cx = x;
    for (char ch : s) {
        if (ch >= 32 && ch <= 126) {
            const auto& g = kFont5x9[ch - 32];
            for (int col_i = 0; col_i < 5; ++col_i) {
                const uint16_t bits = g.cols[col_i];
                for (int row_i = 0; row_i < 9; ++row_i) {
                    if (bits & (1u << row_i)) {
                        if (shadow) {
                            fill_rect(c, cx + col_i * scale + std::max(1, scale / 2),
                                      y + row_i * scale + std::max(1, scale / 2),
                                      scale, scale, Rgba{8, 10, 12, 180});
                        }
                        fill_rect(c, cx + col_i * scale, y + row_i * scale, scale, scale, col);
                    }
                }
            }
        }
        cx += 6 * scale;
    }
}

void draw_text_centered(Canvas& c, int cx, int y, std::string_view s, int scale, Rgba col, bool shadow = true) {
    const int w = measure_text_w(s, scale);
    draw_text(c, cx - w / 2, y, s, scale, col, shadow);
}

std::vector<std::string> wrap_text_lines(std::string_view s, int scale, int max_w, int max_lines = 2) {
    std::vector<std::string> lines;
    if (s.empty() || max_w <= 0 || max_lines <= 0)
        return lines;
    const int char_adv = 6 * scale;
    const int max_chars = std::max(1, (max_w + scale) / char_adv);

    size_t pos = 0;
    while (pos < s.size() && static_cast<int>(lines.size()) < max_lines) {
        // Skip leading spaces
        while (pos < s.size() && s[pos] == ' ')
            ++pos;
        if (pos >= s.size())
            break;

        // Handle explicit newline segment
        size_t nl = s.find('\n', pos);
        std::string_view seg = (nl == std::string_view::npos) ? s.substr(pos) : s.substr(pos, nl - pos);

        std::string cur;
        size_t i = 0;
        while (i < seg.size()) {
            while (i < seg.size() && seg[i] == ' ')
                ++i;
            if (i >= seg.size())
                break;
            size_t j = i;
            while (j < seg.size() && seg[j] != ' ')
                ++j;
            std::string_view word = seg.substr(i, j - i);

            std::string cand = cur.empty() ? std::string(word) : (cur + " " + std::string(word));
            if (measure_text_w(cand, scale) <= max_w) {
                cur = std::move(cand);
                i = j;
            } else if (cur.empty()) {
                // Single word wider than max_w: slice by max_chars
                const size_t take = std::min<size_t>(word.size(), static_cast<size_t>(max_chars));
                cur = std::string(word.substr(0, take));
                i += take;
                lines.push_back(std::move(cur));
                cur.clear();
                if (static_cast<int>(lines.size()) >= max_lines)
                    break;
            } else {
                lines.push_back(std::move(cur));
                cur.clear();
                if (static_cast<int>(lines.size()) >= max_lines)
                    break;
            }
        }
        if (!cur.empty() && static_cast<int>(lines.size()) < max_lines) {
            lines.push_back(std::move(cur));
        }

        if (nl == std::string_view::npos)
            break;
        pos = nl + 1;
    }
    return lines;
}

int draw_text_wrapped(Canvas& c, int x, int y, int max_w, int box_h, std::string_view s, int scale, Rgba col,
                      bool centered = false, int max_lines = 2, bool shadow = true) {
    auto lines = wrap_text_lines(s, scale, max_w, max_lines);
    if (lines.empty())
        return 0;
    const int line_h = 7 * scale;
    const int gap = std::max(4, scale * 2);
    const int total_h = static_cast<int>(lines.size()) * line_h +
                        static_cast<int>(lines.size() - 1) * gap;
    int cy = (box_h > 0) ? (y + (box_h - total_h) / 2) : y;
    for (const auto& line : lines) {
        if (centered)
            draw_text_centered(c, x + max_w / 2, cy, line, scale, col, shadow);
        else
            draw_text(c, x, cy, line, scale, col, shadow);
        cy += line_h + gap;
    }
    return total_h;
}

void draw_chevron_arrow(Canvas& c, int cx, int cy, int half_w, int half_h, bool up, Rgba col) {
    const int thick = 4;
    for (int i = -half_w; i <= half_w; ++i) {
        const float t = 1.0f - (std::abs(i) / static_cast<float>(std::max(1, half_w)));
        const int dy = static_cast<int>(std::lround(t * half_h));
        const int py = up ? (cy + half_h / 2 - dy) : (cy - half_h / 2 + dy);
        fill_rect(c, cx + i, py - thick / 2, 2, thick, col);
    }
}

// ---- Tiki Timber & DK Gold Panel Primitives ----
void draw_volcanic_background(Canvas& c) {
    c.clear(theme::VolcanicSlate);
    // Subtle carved-stone horizontal texture bands (#182024)
    for (int y = 0; y < c.height; y += 24) {
        fill_rect(c, 0, y, c.width, 10, theme::CarvedStoneBand);
    }
}

void draw_driftwood_card(Canvas& c, int x, int y, int w, int h, bool elevated = false) {
    // Drop shadow
    fill_round_rect(c, x + 4, y + 6, w, h, 14, Rgba{8, 10, 12, 160});
    // Base teak/driftwood fill
    fill_round_rect(c, x, y, w, h, 14, elevated ? theme::DriftwoodElevated : theme::DriftwoodPanel);
    // Subtle wood-plank horizontal grain lines
    for (int py = y + 22; py < y + h - 14; py += 26) {
        fill_rect(c, x + 12, py, w - 24, 2, Rgba{20, 15, 11, 90});
    }
    // Inner top bevel highlight
    fill_rect(c, x + 16, y + 3, w - 32, 2, Rgba{140, 106, 67, 75});
    // Bronze barrel-hoop border
    stroke_round_rect(c, x, y, w, h, 14, 3, theme::BronzeBorder);

    // Corner wood-grain notches
    const int notch = 9;
    fill_rect(c, x + 8, y + 8, notch, 3, theme::WoodGrainNotch);
    fill_rect(c, x + 8, y + 8, 3, notch, theme::WoodGrainNotch);
    fill_rect(c, x + w - 8 - notch, y + 8, notch, 3, theme::WoodGrainNotch);
    fill_rect(c, x + w - 11, y + 8, 3, notch, theme::WoodGrainNotch);
    fill_rect(c, x + 8, y + h - 11, notch, 3, theme::WoodGrainNotch);
    fill_rect(c, x + 8, y + h - 8 - notch, 3, notch, theme::WoodGrainNotch);
    fill_rect(c, x + w - 8 - notch, y + h - 11, notch, 3, theme::WoodGrainNotch);
    fill_rect(c, x + w - 11, y + h - 8 - notch, 3, notch, theme::WoodGrainNotch);
}

void draw_banana_coin_icon(Canvas& c, int cx, int cy, int r) {
    fill_circle(c, cx + 1.5f, cy + 2.0f, static_cast<float>(r), Rgba{8, 10, 12, 180});
    fill_circle(c, static_cast<float>(cx), static_cast<float>(cy), static_cast<float>(r), theme::BananaAmber);
    fill_circle(c, static_cast<float>(cx), static_cast<float>(cy), static_cast<float>(r - 3), theme::DkGoldShadow);
    fill_circle(c, static_cast<float>(cx), static_cast<float>(cy), static_cast<float>(r - 5), theme::BananaAmber);
    // Crescent banana motif in center
    fill_circle(c, cx - 1.0f, cy, static_cast<float>(r) * 0.42f, theme::TeakPanel);
    fill_circle(c, cx + 2.5f, cy - 1.5f, static_cast<float>(r) * 0.36f, theme::BananaAmber);
}

void draw_red_balloon_icon(Canvas& c, int cx, int cy, int r) {
    fill_circle(c, cx + 1.5f, cy + 2.0f, static_cast<float>(r), Rgba{8, 10, 12, 180});
    fill_circle(c, static_cast<float>(cx), static_cast<float>(cy - 2), static_cast<float>(r), theme::BarrelCrimson);
    fill_circle(c, static_cast<float>(cx - r / 3), static_cast<float>(cy - r / 3 - 2), static_cast<float>(r) * 0.28f,
                Rgba{255, 190, 180, 170});
    // Knot & string
    fill_rect(c, cx - 2, cy + r - 3, 5, 4, theme::BarrelCrimsonDark);
    fill_rect(c, cx, cy + r + 1, 2, 7, theme::TextMuted);
}

void draw_gear_icon(Canvas& c, int cx, int cy, int r, Rgba col) {
    for (int i = 0; i < 8; ++i) {
        const float a = i * (kPi / 4.0f);
        const float tx = cx + std::cos(a) * (r * 0.85f);
        const float ty = cy + std::sin(a) * (r * 0.85f);
        fill_circle(c, tx, ty, r * 0.24f, col);
    }
    fill_circle(c, static_cast<float>(cx), static_cast<float>(cy), r * 0.72f, col);
    fill_circle(c, static_cast<float>(cx), static_cast<float>(cy), r * 0.32f, theme::TeakPanel);
}

void draw_dk_barrel_emblem(Canvas& c, int cx, int cy, int w, int h) {
    const int x = cx - w / 2;
    const int y = cy - h / 2;
    fill_round_rect(c, x + 5, y + 7, w, h, 26, Rgba{6, 8, 10, 200});
    fill_round_rect(c, x, y, w, h, 26, Rgba{0x5A, 0x3A, 0x22, 255});
    // Vertical wood staves
    for (int sx = x + 18; sx < x + w - 12; sx += 22) {
        fill_rect(c, sx, y + 8, 3, h - 16, Rgba{0x38, 0x22, 0x12, 160});
    }
    // Twin iron/brass barrel hoops
    fill_rect(c, x + 4, y + 20, w - 8, 12, theme::BronzeBorder);
    fill_rect(c, x + 4, y + 20, w - 8, 3, theme::BrassHighlight);
    fill_rect(c, x + 4, y + h - 32, w - 8, 12, theme::BronzeBorder);
    fill_rect(c, x + 4, y + h - 32, w - 8, 3, theme::BrassHighlight);
    stroke_round_rect(c, x, y, w, h, 26, 4, theme::WoodGrainNotch);

    // "DK" badge inside barrel
    fill_round_rect(c, cx - 44, cy - 22, 88, 44, 10, theme::BananaAmber);
    stroke_round_rect(c, cx - 44, cy - 22, 88, 44, 10, 3, theme::BarrelCrimson);
    draw_text_centered(c, cx, cy - 14, "DK", 4, theme::BarrelCrimson, false);
}

void draw_mini_dk_barrel(Canvas& c, int cx, int cy, int w, int h, bool active = true) {
    const int x = cx - w / 2;
    const int y = cy - h / 2;
    fill_round_rect(c, x + 2, y + 3, w, h, 8, Rgba{8, 10, 12, 170});
    fill_round_rect(c, x, y, w, h, 8, active ? Rgba{0x6E, 0x45, 0x25, 255} : theme::RecessedStone);
    fill_rect(c, x + 3, y + 6, w - 6, 4, active ? theme::BronzeBorder : theme::RecessedStoneEdge);
    fill_rect(c, x + 3, y + h - 10, w - 6, 4, active ? theme::BronzeBorder : theme::RecessedStoneEdge);
    stroke_round_rect(c, x, y, w, h, 8, 2, active ? theme::BrassHighlight : theme::BronzeBorder);
    draw_text_centered(c, cx, cy - 4, "DK", 1, active ? theme::BarrelCrimson : theme::TextDim, false);
}

void draw_corner_rivets(Canvas& c, int x, int y, int w, int h, int inset, float r, Rgba col) {
    fill_circle(c, static_cast<float>(x + inset), static_cast<float>(y + inset), r, col);
    fill_circle(c, static_cast<float>(x + w - inset), static_cast<float>(y + inset), r, col);
    fill_circle(c, static_cast<float>(x + inset), static_cast<float>(y + h - inset), r, col);
    fill_circle(c, static_cast<float>(x + w - inset), static_cast<float>(y + h - inset), r, col);
}

void draw_dashed_line_h(Canvas& c, int x0, int x1, int y, int thickness, int dash_len, int gap_len, Rgba col) {
    const int a = std::min(x0, x1);
    const int b = std::max(x0, x1);
    const int step = std::max(2, dash_len + gap_len);
    for (int x = a; x <= b; x += step) {
        const int seg_w = std::min(dash_len, b - x + 1);
        if (seg_w > 0)
            fill_rect(c, x, y - thickness / 2, seg_w, thickness, col);
    }
}

void draw_dashed_line_v(Canvas& c, int x, int y0, int y1, int thickness, int dash_len, int gap_len, Rgba col) {
    const int a = std::min(y0, y1);
    const int b = std::max(y0, y1);
    const int step = std::max(2, dash_len + gap_len);
    for (int y = a; y <= b; y += step) {
        const int seg_h = std::min(dash_len, b - y + 1);
        if (seg_h > 0)
            fill_rect(c, x - thickness / 2, y, thickness, seg_h, col);
    }
}

void draw_puzzle_icon_mini(Canvas& c, int cx, int cy, int size, Rgba fill, Rgba border) {
    const float hw = size * 0.36f;
    const float hh = size * 0.36f;
    const float tab_r = size * 0.14f;
    const int bound = static_cast<int>(size * 0.65f);
    const int x0 = std::max(0, cx - bound);
    const int y0 = std::max(0, cy - bound);
    const int x1 = std::min(c.width, cx + bound);
    const int y1 = std::min(c.height, cy + bound);
    const float border_w = std::max(1.8f, size * 0.08f);

    for (int py = y0; py < y1; ++py) {
        for (int px = x0; px < x1; ++px) {
            const float lx = (px + 0.5f) - cx;
            const float ly = (py + 0.5f) - cy;
            float d = sd_round_rect(lx, ly, 0.0f, 0.0f, hw, hh, size * 0.08f);
            const float d_top = std::sqrt(lx * lx + (ly + hh) * (ly + hh)) - tab_r;
            const float d_right = std::sqrt((lx - hw) * (lx - hw) + ly * ly) - tab_r;
            d = std::min(d, std::min(d_top, d_right));
            if (d <= 0.75f) {
                const float cov = std::clamp(0.75f - d, 0.0f, 1.0f);
                Rgba col = (d > -border_w) ? border : fill;
                col.a = clamp_u8(static_cast<int>(col.a * cov));
                blend_pixel(c, px, py, col);
            }
        }
    }
}

void draw_medal_icon(Canvas& c, int cx, int cy, int r, TimeMedal medal) {
    if (medal == TimeMedal::None) {
        stroke_round_rect(c, cx - r, cy - r, r * 2, r * 2, r, 2, theme::RecessedStoneEdge);
        return;
    }
    Rgba fill = theme::BronzeBorder;
    Rgba rim = theme::BrassHighlight;
    if (medal == TimeMedal::Bronze) {
        fill = Rgba{0xB8, 0x6B, 0x35, 255};
        rim = Rgba{0xE0, 0x9A, 0x62, 255};
    } else if (medal == TimeMedal::Silver) {
        fill = Rgba{0xB8, 0xC6, 0xD1, 255};
        rim = Rgba{0xEE, 0xF5, 0xFA, 255};
    } else if (medal == TimeMedal::Gold) {
        fill = theme::BananaAmber;
        rim = Rgba{0xFF, 0xE6, 0x8A, 255};
    } else if (medal == TimeMedal::ShinyGold) {
        fill = Rgba{0xFF, 0xF4, 0xB8, 255};
        rim = theme::BananaAmber;
    }
    fill_circle(c, static_cast<float>(cx), static_cast<float>(cy), static_cast<float>(r), rim);
    fill_circle(c, static_cast<float>(cx), static_cast<float>(cy), static_cast<float>(r - 3), fill);
}

void format_time_cs(uint32_t cs, char* buf, size_t len) {
    if (cs == 0) {
        std::snprintf(buf, len, "--:--.--");
        return;
    }
    const uint32_t total_sec = cs / 100u;
    const uint32_t rem_cs = cs % 100u;
    const uint32_t mins = total_sec / 60u;
    const uint32_t secs = total_sec % 60u;
    std::snprintf(buf, len, "%02u:%02u.%02u", mins, secs, rem_cs);
}

void format_time_sec(uint16_t sec, char* buf, size_t len) {
    const uint16_t mins = sec / 60u;
    const uint16_t secs = sec % 60u;
    std::snprintf(buf, len, "%u:%02u", mins, secs);
}

const char* buddy_name(BuddyKong b) {
    switch (b) {
    case BuddyKong::Diddy:  return "DIDDY KONG";
    case BuddyKong::Dixie:  return "DIXIE KONG";
    case BuddyKong::Cranky: return "CRANKY KONG";
    default:                return "SOLO DK";
    }
}

const char* shop_item_name(ShopItem item) {
    switch (item) {
    case ShopItem::BananaJuice:  return "BANANA JUICE";
    case ShopItem::HeartBoost:   return "HEART BOOST";
    case ShopItem::Squawks:      return "SQUAWKS";
    case ShopItem::CrashGuard:   return "CRASH GUARD";
    case ShopItem::ExtraBalloon: return "EXTRA BALLOON";
    default:                     return "NONE EQUIPPED";
    }
}

} // namespace

void Canvas::clear(theme::Rgba c) {
    for (size_t i = 0; i < rgba.size(); i += 4) {
        rgba[i + 0] = c.r;
        rgba[i + 1] = c.g;
        rgba[i + 2] = c.b;
        rgba[i + 3] = c.a;
    }
}

void draw_barrel_hoop_divider(Canvas& c, int x, int y, int w) {
    fill_rect(c, x, y, w, 4, theme::BronzeBorder);
    fill_rect(c, x, y, w, 1, theme::BrassHighlight);
    // Twin brass rivets on ends
    fill_circle(c, static_cast<float>(x + 8), static_cast<float>(y + 2), 3.0f, theme::BrassHighlight);
    fill_circle(c, static_cast<float>(x + w - 8), static_cast<float>(y + 2), 3.0f, theme::BrassHighlight);
}

void draw_kong_tile(Canvas& c, int cx, int cy, int size, char letter, float angle_deg, KongTileState st) {
    const float rad = angle_deg * (kPi / 180.0f);
    const float cs = std::cos(rad);
    const float sn = std::sin(rad);
    const float hw = size * 0.5f;
    const float hh = size * 0.5f;
    const float r = size * 0.14f;

    Rgba face = theme::RecessedStone;
    Rgba bevel = theme::RecessedStoneEdge;
    Rgba glyph = theme::TextDim;
    Rgba glow{0, 0, 0, 0};

    switch (st) {
    case KongTileState::Uncollected:
        face = theme::RecessedStone;
        bevel = theme::RecessedStoneEdge;
        glyph = Rgba{0x4A, 0x56, 0x5E, 255};
        break;
    case KongTileState::LiveRunEmerald:
        face = theme::CanopyEmerald;
        bevel = theme::CanopyEmeraldDark;
        glyph = theme::TextPrimary;
        glow = Rgba{0x38, 0xA8, 0x56, 90};
        break;
    case KongTileState::BankedNormalGold:
        face = theme::BananaAmber;
        bevel = theme::DkGoldShadow;
        glyph = theme::TeakPanel;
        glow = Rgba{0xF5, 0xB8, 0x2E, 65};
        break;
    }

    const int bound = static_cast<int>(size * 0.85f);
    const int x0 = std::max(0, cx - bound);
    const int y0 = std::max(0, cy - bound);
    const int x1 = std::min(c.width, cx + bound);
    const int y1 = std::min(c.height, cy + bound);

    // Optional outer glow + thick drop-shadow + rotated beveled tile
    for (int py = y0; py < y1; ++py) {
        for (int px = x0; px < x1; ++px) {
            const float dx = (px + 0.5f) - cx;
            const float dy = (py + 0.5f) - cy;

            // Shadow offset (+6, +9)
            const float sdx = dx - 6.0f;
            const float sdy = dy - 9.0f;
            const float slx = sdx * cs + sdy * sn;
            const float sly = -sdx * sn + sdy * cs;
            const float sd_shad = sd_round_rect(slx, sly, 0.0f, 0.0f, hw, hh, r);
            if (sd_shad <= 1.0f) {
                const float cov = std::clamp(1.0f - sd_shad, 0.0f, 1.0f);
                blend_pixel(c, px, py, Rgba{6, 8, 10, clamp_u8(static_cast<int>(190 * cov))});
            }

            // Tile local coords
            const float lx = dx * cs + dy * sn;
            const float ly = -dx * sn + dy * cs;
            const float d = sd_round_rect(lx, ly, 0.0f, 0.0f, hw, hh, r);

            if (glow.a > 0 && d > 0.0f && d < 12.0f) {
                const float gt = 1.0f - (d / 12.0f);
                Rgba gp = glow;
                gp.a = clamp_u8(static_cast<int>(glow.a * gt * gt));
                blend_pixel(c, px, py, gp);
            }

            if (d <= 0.7f) {
                const float cov = std::clamp(0.7f - d, 0.0f, 1.0f);
                Rgba col = face;
                if (d > -7.0f) {
                    col = bevel;
                } else if (ly < -hh * 0.45f) {
                    col = lerp_rgba(face, Rgba{255, 255, 255, 255}, 0.16f);
                }
                col.a = clamp_u8(static_cast<int>(255 * cov));
                blend_pixel(c, px, py, col);
            }
        }
    }

    // Draw bold centered letter inside tile
    const int scale = std::max(2, size / 16);
    const int lw = 5 * scale;
    const int lh = 7 * scale;
    char str[2] = {letter, '\0'};
    draw_text(c, cx - lw / 2, cy - lh / 2, str, scale, glyph, st != KongTileState::Uncollected);
}

void draw_puzzle_piece(Canvas& c, int cx, int cy, int size, int index_1based, PuzzleSlotState st, bool show_number) {
    const float hw = size * 0.38f;
    const float hh = size * 0.38f;
    const float tab_r = size * 0.13f;

    Rgba fill = theme::RecessedStone;
    Rgba border = theme::BronzeBorder;
    Rgba num_col = theme::TextMuted;

    if (st == PuzzleSlotState::LiveRunEmerald) {
        fill = theme::CanopyEmerald;
        border = theme::CanopyEmeraldDark;
        num_col = theme::TextPrimary;
    } else if (st == PuzzleSlotState::BankedGold) {
        fill = theme::BananaAmber;
        border = theme::DkGoldShadow;
        num_col = theme::TeakPanel;
    }

    const int bound = static_cast<int>(size * 0.65f);
    const int x0 = std::max(0, cx - bound);
    const int y0 = std::max(0, cy - bound);
    const int x1 = std::min(c.width, cx + bound);
    const int y1 = std::min(c.height, cy + bound);

    // Interlocking tabs: alternating per index so adjacent pieces feel like a real jigsaw strip
    const bool top_tab = (index_1based % 2 == 1);
    const bool right_tab = true;
    const bool left_blank = (index_1based > 1);

    for (int py = y0; py < y1; ++py) {
        for (int px = x0; px < x1; ++px) {
            const float lx = (px + 0.5f) - cx;
            const float ly = (py + 0.5f) - cy;

            float d = sd_round_rect(lx, ly, 0.0f, 0.0f, hw, hh, size * 0.07f);
            // Top tab or blank
            const float d_top = std::sqrt(lx * lx + (ly + hh) * (ly + hh)) - tab_r;
            if (top_tab)
                d = std::min(d, d_top);
            else
                d = std::max(d, -d_top);

            // Right interlocking tab
            if (right_tab) {
                const float d_right = std::sqrt((lx - hw) * (lx - hw) + ly * ly) - tab_r;
                d = std::min(d, d_right);
            }
            // Left interlocking blank
            if (left_blank) {
                const float d_left = std::sqrt((lx + hw) * (lx + hw) + ly * ly) - (tab_r * 0.95f);
                d = std::max(d, -d_left);
            }

            if (d <= 0.8f) {
                const float cov = std::clamp(0.8f - d, 0.0f, 1.0f);
                Rgba col = (d > -3.2f) ? border : fill;
                if (st == PuzzleSlotState::LiveRunEmerald && d > -5.0f && d <= -3.2f) {
                    col = Rgba{0x7C, 0xEB, 0x9B, 255};
                }
                col.a = clamp_u8(static_cast<int>(255 * cov));
                blend_pixel(c, px, py, col);
            }
        }
    }

    if (st != PuzzleSlotState::Missing || show_number) {
        char buf[4];
        std::snprintf(buf, sizeof(buf), "%d", index_1based);
        const int scale = std::max(2, size / 26);
        draw_text_centered(c, cx, cy - (7 * scale) / 2, buf, scale, num_col, st != PuzzleSlotState::Missing);
    }
}

void draw_heart_pip(Canvas& c, int cx, int cy, int size, bool filled, bool is_buddy_heart, BuddyKong buddy) {
    Rgba fill = filled ? theme::BarrelCrimson : theme::RecessedStone;
    Rgba rim = theme::BronzeBorder;
    if (is_buddy_heart) {
        switch (buddy) {
        case BuddyKong::Diddy:  rim = theme::DiddyCrimson; break;
        case BuddyKong::Dixie:  rim = theme::DixiePink;    break;
        case BuddyKong::Cranky: rim = theme::CrankyTeal;   break;
        default:                rim = theme::BronzeBorder; break;
        }
        if (filled && buddy == BuddyKong::Dixie) {
            fill = theme::DixieGold;
        } else if (filled && buddy == BuddyKong::Cranky) {
            fill = theme::CrankyAmber;
        }
    }

    const float s = size * 0.45f;
    const int bound = static_cast<int>(size * 0.65f);
    for (int py = std::max(0, cy - bound); py < std::min(c.height, cy + bound); ++py) {
        for (int px = std::max(0, cx - bound); px < std::min(c.width, cx + bound); ++px) {
            // Classic implicit heart curve normalized to [-1.25, 1.25]
            const float nx = ((px + 0.5f) - cx) / s;
            const float ny = -((py + 0.5f) - (cy + s * 0.12f)) / s;
            const float a = nx * nx + ny * ny - 0.85f;
            const float v = a * a * a - nx * nx * ny * ny * ny;
            if (v <= 0.04f) {
                const float cov = std::clamp((0.04f - v) * 14.0f, 0.0f, 1.0f);
                Rgba col = (v > -0.14f) ? rim : fill;
                col.a = clamp_u8(static_cast<int>(255 * cov));
                blend_pixel(c, px, py, col);
            }
        }
    }
}

// ---- Screen Sections ----
namespace {

bool is_hard_layer(const DktfLiveState& state, const DktfUiState& ui) {
    return ui.settings.view_layer == SaveModeLayer::HardMode || state.slot.hard_mode_active;
}

void draw_title_card(Canvas& c, const char* pill_text) {
    // Center atmospheric Tiki Timber & DK Gold title card
    draw_driftwood_card(c, 120, 140, 1000, 780, false);
    draw_barrel_hoop_divider(c, 160, 210, 920);

    // Custom DK Barrel + 4 K-O-N-G emblem tiles
    draw_dk_barrel_emblem(c, 620, 355, 220, 170);

    const float angles[4] = {-3.0f, 2.0f, -2.0f, 3.0f};
    const char letters[4] = {'K', 'O', 'N', 'G'};
    for (int i = 0; i < 4; ++i) {
        draw_kong_tile(c, 365 + i * 170, 520, 88, letters[i], angles[i], KongTileState::BankedNormalGold);
    }

    draw_text_centered(c, 620, 620, "DONKEY KONG COUNTRY", 5, theme::TextPrimary);
    draw_text_centered(c, 620, 675, "TROPICAL FREEZE", 6, theme::BananaAmber);

    draw_barrel_hoop_divider(c, 220, 748, 800);

    // Status pill
    fill_round_rect(c, 210, 782, 820, 64, 14, theme::TeakPanel);
    stroke_round_rect(c, 210, 782, 820, 64, 14, 2, theme::BronzeBorder);
    draw_text_centered(c, 620, 804, pill_text, 3, theme::TextMuted);
}

void draw_title_screen(Canvas& c) {
    draw_volcanic_background(c);
    draw_title_card(c, "v0.4.0  -  WAITING FOR ACTIVE SAVE SLOT...");
}

void draw_header(Canvas& c, const DktfLiveState& state) {
    fill_rect(c, 0, 0, theme::CanvasW, theme::HeaderH, theme::TeakPanel);
    fill_rect(c, 0, theme::HeaderH - 3, theme::CanvasW, 3, theme::BronzeBorder);

    // Left Stage / World Map pill (NO pipe dividers)
    fill_round_rect(c, 24, 12, 560, 52, 12, theme::DriftwoodPanel);
    stroke_round_rect(c, 24, 12, 560, 52, 12, 2, theme::BronzeBorder);
    if (!state.in_save_slot) {
        draw_text(c, 46, 28, "--", 3, theme::TextMuted);
    } else if (state.active_stage_idx < 0 || state.active_stage_idx >= static_cast<int>(kStageCount)) {
        draw_text(c, 46, 28, "WORLD", 3, theme::BananaAmber);
    } else {
        const auto& st = kStages[state.active_stage_idx];
        fill_round_rect(c, 36, 20, 98, 36, 8, theme::BronzeBorder);
        draw_text_centered(c, 85, 28, st.code, 3, theme::BananaAmber);
        draw_text_wrapped(c, 148, 12, 424, 52, st.name, 3, theme::TextPrimary, false, 2);
    }

    // Right: Banana Coin badge
    fill_round_rect(c, 868, 12, 164, 52, 12, theme::DriftwoodPanel);
    stroke_round_rect(c, 868, 12, 164, 52, 12, 2, theme::BronzeBorder);
    draw_banana_coin_icon(c, 898, 38, 16);
    char coin_buf[16];
    if (state.in_save_slot)
        std::snprintf(coin_buf, sizeof(coin_buf), "%u", state.slot.banana_coins);
    else
        std::snprintf(coin_buf, sizeof(coin_buf), "--");
    draw_text(c, 928, 24, coin_buf, 4, theme::BananaAmber);

    // Red Balloon badge
    fill_round_rect(c, 1048, 12, 164, 52, 12, theme::DriftwoodPanel);
    stroke_round_rect(c, 1048, 12, 164, 52, 12, 2, theme::BronzeBorder);
    draw_red_balloon_icon(c, 1078, 38, 15);
    char bal_buf[16];
    if (state.in_save_slot)
        std::snprintf(bal_buf, sizeof(bal_buf), "%u", state.slot.red_balloons);
    else
        std::snprintf(bal_buf, sizeof(bal_buf), "--");
    draw_text(c, 1108, 24, bal_buf, 4, theme::TextPrimary);
}

void draw_navbar(Canvas& c, const DktfUiState& ui) {
    const int y0 = theme::CanvasH - theme::NavBarH;
    fill_rect(c, 0, y0, theme::CanvasW, theme::NavBarH, theme::TeakPanel);
    fill_rect(c, 0, y0, theme::CanvasW, 3, theme::BronzeBorder);

    const char* labels[2] = {"LEVEL", "WORLD"};
    for (int i = 0; i < 2; ++i) {
        const int bx = 28 + i * 540;
        const int bw = 524;
        const int by = y0 + 14;
        const int bh = 64;
        const bool active = static_cast<int>(ui.active_tab) == i;
        fill_round_rect(c, bx, by, bw, bh, 12, active ? theme::DriftwoodElevated : theme::DriftwoodPanel);
        stroke_round_rect(c, bx, by, bw, bh, 12, active ? 3 : 2,
                          active ? theme::BananaAmber : theme::BronzeBorder);
        draw_text_centered(c, bx + bw / 2, by + 21, labels[i], 3,
                           active ? theme::TextPrimary : theme::TextMuted);
        if (active) {
            fill_round_rect(c, bx + 64, by + bh - 8, bw - 128, 5, 2, theme::BananaAmber);
        }
    }

    // Bottom-right Settings Gear button ([1108, 1002, 104, 64]) matching nav bar height & spacing
    fill_round_rect(c, 1108, y0 + 14, 104, 64, 12,
                    ui.modal_open ? theme::DriftwoodElevated : theme::DriftwoodPanel);
    stroke_round_rect(c, 1108, y0 + 14, 104, 64, 12, 3, theme::BrassHighlight);
    draw_gear_icon(c, 1160, y0 + 46, 18, theme::BananaAmber);
}

void draw_exit_and_bonus_cards(Canvas& c, int y, int h, const StageMeta& meta, const StageSaveRecord& rec,
                               const DktfLiveState& state, bool show_ta_targets) {
    draw_driftwood_card(c, 28, y, 580, h, false);
    draw_text(c, 52, y + 14, "EXIT STATUS", 4, theme::BananaAmber);
    draw_barrel_hoop_divider(c, 48, y + 54, 540);
    if (show_ta_targets) {
        if (meta.has_secret_exit) {
            const bool found = rec.secret_exit_found || state.live_secret_exit_triggered;
            char sec_buf[32];
            std::snprintf(sec_buf, sizeof(sec_buf), "SECRET -> %s", meta.secret_unlocks);
            draw_text(c, 52, y + 74, sec_buf, 3, found ? theme::CanopyEmerald : theme::TextPrimary);
            fill_round_rect(c, 396, y + 66, 188, 40, 8, found ? theme::CanopyEmeraldDark : theme::TeakPanel);
            stroke_round_rect(c, 396, y + 66, 188, 40, 8, 2, found ? theme::CanopyEmerald : theme::BronzeBorder);
            draw_text_centered(c, 490, y + 76, found ? "UNLOCKED" : "LOCKED", 3,
                               found ? theme::CanopyEmerald : theme::TextMuted);
        } else {
            draw_text_centered(c, 318, y + 74, "STANDARD GOAL ONLY", 3, theme::TextMuted);
        }
        char b_t[16], s_t[16], g_t[16];
        format_time_sec(meta.ta.bronze_sec, b_t, sizeof(b_t));
        format_time_sec(meta.ta.silver_sec, s_t, sizeof(s_t));
        format_time_sec(meta.ta.gold_sec, g_t, sizeof(g_t));
        char ta_line[64];
        std::snprintf(ta_line, sizeof(ta_line), "B %s   S %s   G %s", b_t, s_t, g_t);
        fill_round_rect(c, 52, y + 120, 532, 54, 10, theme::TeakPanel);
        stroke_round_rect(c, 52, y + 120, 532, 54, 10, 2, theme::BronzeBorder);
        draw_text_centered(c, 318, y + 137, ta_line, 3, theme::TextPrimary);
    } else if (meta.has_secret_exit) {
        const bool found = rec.secret_exit_found || state.live_secret_exit_triggered;
        char sec_buf[48];
        std::snprintf(sec_buf, sizeof(sec_buf), "SECRET EXIT -> %s", meta.secret_unlocks);
        draw_text(c, 52, y + 76, sec_buf, 3, found ? theme::CanopyEmerald : theme::TextPrimary);
        fill_round_rect(c, 52, y + 124, 240, 48, 10, found ? theme::CanopyEmeraldDark : theme::TeakPanel);
        stroke_round_rect(c, 52, y + 124, 240, 48, 10, 2, found ? theme::CanopyEmerald : theme::BronzeBorder);
        draw_text_centered(c, 172, y + 138, found ? "UNLOCKED" : "LOCKED", 3,
                           found ? theme::CanopyEmerald : theme::TextMuted);
    } else {
        draw_text(c, 52, y + 78, "STANDARD GOAL ONLY", 3, theme::TextPrimary);
        draw_text(c, 52, y + 124, "No hidden branch", 3, theme::TextMuted);
    }

    draw_driftwood_card(c, 632, y, 580, h, false);
    draw_text(c, 656, y + 14, "BONUS ROOMS", 4, theme::BananaAmber);
    draw_barrel_hoop_divider(c, 652, y + 54, 540);
    if (meta.bonus_rooms == 0) {
        draw_text(c, 656, y + 84, "NONE IN THIS STAGE", 3, theme::TextMuted);
    } else {
        char b_buf[32];
        std::snprintf(b_buf, sizeof(b_buf), "%u BONUS ROOM%s",
                      meta.bonus_rooms, meta.bonus_rooms == 1 ? "" : "S");
        draw_text(c, 656, y + 78, b_buf, 4, theme::TextPrimary);
        if (state.live_bonus_cleared > 0) {
            char live_b[32];
            std::snprintf(live_b, sizeof(live_b), "%u / %u THIS RUN",
                          state.live_bonus_cleared, meta.bonus_rooms);
            draw_text(c, 656, y + 128, live_b, 3, theme::CanopyEmerald);
        }
    }
}

void draw_stage_tab(Canvas& c, const DktfLiveState& state, const DktfUiState& ui) {
    if (state.active_stage_idx < 0 || state.active_stage_idx >= static_cast<int>(kStageCount)) {
        draw_title_card(c, "Choose a level to show it's collectables");
        return;
    }

    const bool hard_data = is_hard_layer(state, ui);
    const int st_idx = state.active_stage_idx;
    const StageMeta& meta = kStages[st_idx];
    const StageSaveRecord& rec = hard_data ? state.slot.hard_stages[st_idx] : state.slot.normal_stages[st_idx];

    // 1. K-O-N-G Letters Card (y=88..364, h=276)
    draw_driftwood_card(c, 28, 88, 1184, 276, false);
    fill_round_rect(c, 48, 100, 396, 44, 10, theme::TeakPanel);
    draw_text(c, 66, 109, "K-O-N-G LETTERS", 4, theme::BananaAmber);
    const char* mode_lbl = hard_data ? "HARD MODE" : "NORMAL MODE";
    const int mode_w = measure_text_w(mode_lbl, 3);
    draw_text(c, 1192 - mode_w, 112, mode_lbl, 3, theme::TextMuted);
    draw_barrel_hoop_divider(c, 48, 156, 1144);

    if (!meta.has_kong_letters) {
        draw_text_centered(c, 620, 248, "NO K-O-N-G LETTERS IN THIS STAGE", 3, theme::TextMuted);
    } else {
        const float angles[4] = {-3.0f, 2.0f, -2.0f, 3.0f};
        const char letters[4] = {'K', 'O', 'N', 'G'};
        for (int i = 0; i < 4; ++i) {
            const uint8_t bit = static_cast<uint8_t>(1u << i);
            KongTileState kst = KongTileState::Uncollected;
            if (rec.kong_mask & bit) {
                kst = KongTileState::BankedNormalGold;
            } else if (state.live_kong_mask & bit) {
                kst = KongTileState::LiveRunEmerald;
            }
            draw_kong_tile(c, 236 + i * 256, 260, 144, letters[i], angles[i], kst);
        }
    }

    // 2. Puzzle Pieces Card (y=380..622, h=242)
    draw_driftwood_card(c, 28, 380, 1184, 242, false);
    const uint16_t combined_puz = rec.puzzle_mask | state.live_puzzle_mask;
    int puz_got = 0;
    for (int i = 0; i < meta.puzzle_pieces; ++i) {
        if (combined_puz & (1u << i))
            ++puz_got;
    }
    char puz_hdr[48];
    std::snprintf(puz_hdr, sizeof(puz_hdr), "PUZZLE PIECES (%d/%u)", puz_got, meta.puzzle_pieces);
    fill_round_rect(c, 48, 392, 512, 44, 10, theme::TeakPanel);
    draw_text(c, 66, 401, puz_hdr, 4, theme::BananaAmber);

    fill_round_rect(c, 716, 396, 134, 36, 8, theme::BananaAmber);
    draw_text_centered(c, 783, 404, "BANKED", 3, theme::TeakPanel, false);
    fill_round_rect(c, 860, 396, 166, 36, 8, theme::CanopyEmerald);
    draw_text_centered(c, 943, 404, "LIVE RUN", 3, theme::TextPrimary, false);
    fill_round_rect(c, 1036, 396, 156, 36, 8, theme::RecessedStone);
    draw_text_centered(c, 1114, 404, "MISSING", 3, theme::TextMuted, false);
    draw_barrel_hoop_divider(c, 48, 448, 1144);

    if (meta.puzzle_pieces == 0) {
        draw_text_centered(c, 620, 526, "BOSS STAGE - NO PUZZLE PIECES", 4, theme::TextMuted);
    } else {
        const int count = meta.puzzle_pieces;
        const int slot_sz = (count <= 5) ? 104 : (count <= 7 ? 96 : 88);
        const int spacing = (count <= 5) ? 176 : (count <= 7 ? 148 : 122);
        const int start_x = 620 - ((count - 1) * spacing) / 2;
        for (int i = 0; i < count; ++i) {
            const uint16_t bit = static_cast<uint16_t>(1u << i);
            PuzzleSlotState pst = PuzzleSlotState::Missing;
            if (rec.puzzle_mask & bit)
                pst = PuzzleSlotState::BankedGold;
            else if (state.live_puzzle_mask & bit)
                pst = PuzzleSlotState::LiveRunEmerald;
            draw_puzzle_piece(c, start_x + i * spacing, 536, slot_sz, i + 1, pst,
                              ui.settings.highlight_missing_puzzle_numbers);
        }
    }

    // 3. Stage Secrets Row: EXIT STATUS (left) & BONUS ROOMS (right) (y=638..858, h=220)
    draw_exit_and_bonus_cards(c, 638, 220, meta, rec, state, ui.settings.show_ta_targets_in_stage);

    // 4. Full-width Launcher Plank Button (50% taller: y=874..976, h=102; enabled for any playable stage)
    const bool tracker_available = state.active_stage_idx >= 0 &&
                                   state.active_stage_idx < static_cast<int>(kStageCount);
    const int btn_x = 28;
    const int btn_y = 874;
    const int btn_w = 1184;
    const int btn_h = 102;
    fill_round_rect(c, btn_x + 2, btn_y + 4, btn_w, btn_h, 14, Rgba{8, 10, 12, 160});
    fill_round_rect(c, btn_x, btn_y, btn_w, btn_h, 14,
                    tracker_available ? Rgba{0x4E, 0x35, 0x22, 255} : theme::TeakPanel);
    fill_rect(c, btn_x + 14, btn_y + 24, btn_w - 28, 2, Rgba{0x3A, 0x26, 0x16, 140});
    fill_rect(c, btn_x + 14, btn_y + 74, btn_w - 28, 2, Rgba{0x3A, 0x26, 0x16, 140});
    stroke_round_rect(c, btn_x, btn_y, btn_w, btn_h, 14, 3,
                      tracker_available ? theme::BrassHighlight : theme::BronzeBorder);
    draw_corner_rivets(c, btn_x, btn_y, btn_w, btn_h, 16, 4.0f,
                       tracker_available ? theme::BrassHighlight : theme::BronzeBorder);
    const char* tracker_lbl = "SHOW LIVE PROGRESS (EXPERIMENTAL)";
    constexpr int kBarrelW = 38;
    constexpr int kBarrelH = 46;
    constexpr int kBarrelGap = 20;
    const int total_w = kBarrelW + kBarrelGap + measure_text_w(tracker_lbl, 4);
    const int gx = 620 - total_w / 2;
    draw_mini_dk_barrel(c, gx + kBarrelW / 2, btn_y + btn_h / 2, kBarrelW, kBarrelH, tracker_available);
    draw_text(c, gx + kBarrelW + kBarrelGap, btn_y + 37, tracker_lbl, 4,
              tracker_available ? theme::TextPrimary : theme::TextDim);
}

void draw_live_tracker_overlay(Canvas& c, const DktfLiveState& state, const DktfUiState& ui) {
    const bool hard_data = is_hard_layer(state, ui);
    const int st_idx = (state.active_stage_idx >= 0 && state.active_stage_idx < static_cast<int>(kStageCount))
                           ? state.active_stage_idx
                           : 0;
    const StageMeta& meta = kStages[st_idx];
    const StageSaveRecord& rec = hard_data ? state.slot.hard_stages[st_idx] : state.slot.normal_stages[st_idx];
    const StageTrackCoords& coords = kStageCoords[st_idx];

    // Opaque VolcanicSlate backdrop between Header and NavBar so the underlying LEVEL layer never peeks through
    fill_rect(c, 0, theme::HeaderH, theme::CanvasW, theme::CanvasH - theme::HeaderH - theme::NavBarH,
              theme::VolcanicSlate);

    // Full-width, taller driftwood/bronze overlay panel (x=12..1228, y=80..984, w=1216, h=904)
    const int px = 12;
    const int py = 80;
    const int pw = 1216;
    const int ph = 904;
    draw_driftwood_card(c, px, py, pw, ph, false);
    draw_corner_rivets(c, px, py, pw, ph, 16, 4.0f, theme::BrassHighlight);

    // Telemetry coordinate validity & live DK position
    const float span = coords.goal_coord - coords.start_coord;
    const bool valid_span = (std::abs(span) > 1.0f) &&
                            (std::abs(coords.start_coord) < 1e9f) &&
                            (std::abs(coords.goal_coord) < 1e9f);
    const bool has_live_coord = state.has_live_dk_coord && valid_span;

    float raw_t = 0.0f;
    const bool in_bonus = state.in_bonus_room;
    if (has_live_coord) {
        raw_t = (state.dk_world_coord - coords.start_coord) / span;
    }
    const float dk_t = std::clamp(raw_t, 0.0f, 1.0f);
    const int dk_pct = static_cast<int>(std::lround(dk_t * 100.0f));

    // Header Row (y=80..152, 1-line title + +/- 5% position note in top-row level name style)
    draw_text(c, 44, 104, "LIVE PROGRESS TRACKER", 3, theme::BananaAmber);
    draw_text(c, 452, 104, "note, position percentages are +/- 5%", 3, theme::TextPrimary);

    // Square bronze/terracotta X close button (x=1144, y=90, 56x56)
    fill_round_rect(c, 1144, 90, 56, 56, 10, Rgba{0x7A, 0x2A, 0x22, 255});
    stroke_round_rect(c, 1144, 90, 56, 56, 10, 2, theme::BrassHighlight);
    draw_text_centered(c, 1172, 107, "X", 3, theme::TextPrimary);

    draw_barrel_hoop_divider(c, 36, 152, 1168);

    // Pinned top-left DK percentage rectangle (under top header line, same scale-3 text size as header)
    char dk_badge[24];
    if (!has_live_coord)
        std::snprintf(dk_badge, sizeof(dk_badge), "DK: --%%");
    else if (in_bonus && state.active_bonus_idx >= 0)
        std::snprintf(dk_badge, sizeof(dk_badge), "DK: B%d (%d%%)",
                      static_cast<int>(state.active_bonus_idx) + 1, dk_pct);
    else if (in_bonus)
        std::snprintf(dk_badge, sizeof(dk_badge), "DK: BONUS");
    else
        std::snprintf(dk_badge, sizeof(dk_badge), "DK: %d%%", dk_pct);
    fill_round_rect(c, 44, 166, 224, 52, 10, theme::TeakPanel);
    stroke_round_rect(c, 44, 166, 224, 52, 10, 2, has_live_coord ? theme::BananaAmber : theme::BronzeBorder);
    draw_text_centered(c, 156, 182, dk_badge, 3, has_live_coord ? theme::BananaAmber : theme::TextMuted);

    // Top-right [ FIT | FOLLOW ] segmented mode toggle (x=956..1200, y=166..218) — hidden when outside a stage / no live coords
    const bool show_view_toggle = !state.on_world_map && has_live_coord;
    const bool follow_selected = show_view_toggle && (ui.tracker_view_mode == TrackerViewMode::Follow);
    const bool follow_active = follow_selected;
    if (show_view_toggle) {
        fill_round_rect(c, 956, 166, 244, 52, 10, theme::TeakPanel);
        stroke_round_rect(c, 956, 166, 244, 52, 10, 2, theme::BronzeBorder);
        if (!follow_selected) {
            fill_round_rect(c, 958, 168, 120, 48, 8, theme::DriftwoodElevated);
            stroke_round_rect(c, 958, 168, 120, 48, 8, 2, theme::BananaAmber);
        } else {
            fill_round_rect(c, 1078, 168, 120, 48, 8, theme::DriftwoodElevated);
            stroke_round_rect(c, 1078, 168, 120, 48, 8, 2, theme::BananaAmber);
        }
        draw_text_centered(c, 1017, 183, "FIT", 2, !follow_selected ? theme::BananaAmber : theme::TextMuted);
        draw_text_centered(c, 1139, 183, "FOLLOW", 2, follow_selected ? theme::BananaAmber : theme::TextMuted);
    }

    // Viewport & Camera Window Math
    constexpr float kBehindSpan = 0.12f;
    constexpr float kWindowSpan = 0.40f; // 12% behind + 28% ahead (2.5x zoom)
    const float cam_t = ui.has_tracker_cam_t ? ui.tracker_cam_t : dk_t;
    const float view_t0 = follow_active ? std::clamp(cam_t - kBehindSpan, 0.0f, 1.0f - kWindowSpan) : 0.0f;
    const float view_t1 = follow_active ? (view_t0 + kWindowSpan) : 1.0f;
    const int view_x = 166;
    const int view_w = 908;
    const int track_y = 426;

    auto t_to_x = [&](float t) -> int {
        return view_x + static_cast<int>(std::lround(((t - view_t0) / (view_t1 - view_t0)) * view_w));
    };

    if (follow_active) {
        char win_buf[32];
        const int p0 = static_cast<int>(std::lround(view_t0 * 100.0f));
        const int p1 = static_cast<int>(std::lround(view_t1 * 100.0f));
        std::snprintf(win_buf, sizeof(win_buf), "VIEW: %d%% - %d%%", p0, p1);
        fill_round_rect(c, 284, 166, 256, 52, 10, theme::TeakPanel);
        stroke_round_rect(c, 284, 166, 256, 52, 10, 2, theme::BronzeBorder);
        draw_text_centered(c, 412, 184, win_buf, 2, theme::TextMuted);
    }

    if (follow_active) {
        // Clip scrolling track/collectibles strictly between top controls (y=226) and bottom cards (y=734)
        c.set_clip(44, 226, 1156, 508);
    }

    // Track bar & identical 108x60 START/GOAL anchor boxes in both FIT and FOLLOW
    if (!follow_active) {
        fill_round_rect(c, 48, track_y - 23, 108, 60, 10, theme::TeakPanel);
        stroke_round_rect(c, 48, track_y - 23, 108, 60, 10, 2, theme::BrassHighlight);
        draw_text_centered(c, 102, track_y - 10, "START", 2, theme::TextPrimary);
        draw_text_centered(c, 102, track_y + 12, "(0%)", 2, theme::TextMuted);

        fill_round_rect(c, 1084, track_y - 23, 108, 60, 10, theme::TeakPanel);
        stroke_round_rect(c, 1084, track_y - 23, 108, 60, 10, 2, theme::BrassHighlight);
        draw_text_centered(c, 1138, track_y - 10, "GOAL", 2, theme::BananaAmber);
        draw_text_centered(c, 1138, track_y + 12, "(100%)", 2, theme::TextMuted);

        fill_round_rect(c, view_x, track_y, view_w, 14, 7, theme::RecessedStone);
        stroke_round_rect(c, view_x, track_y, view_w, 14, 7, 2, theme::BronzeBorder);
        if (has_live_coord) {
            const int fill_w = std::max(10, static_cast<int>(dk_t * view_w));
            fill_round_rect(c, view_x + 2, track_y + 2, fill_w - 4, 10, 5, theme::BananaAmber);
        }
    } else {
        const int x0 = t_to_x(0.0f);
        const int x1 = t_to_x(1.0f);
        const int bar_x = std::max(44, x0);
        const int bar_r = std::min(1200, x1);
        if (bar_r > bar_x) {
            fill_round_rect(c, bar_x, track_y, bar_r - bar_x, 14, 7, theme::RecessedStone);
            stroke_round_rect(c, bar_x, track_y, bar_r - bar_x, 14, 7, 2, theme::BronzeBorder);
        }
        if (has_live_coord) {
            const int x_dk = t_to_x(dk_t);
            const int fill_l = std::max(46, x0 + 2);
            const int fill_r = std::min(1198, x_dk);
            if (fill_r > fill_l) {
                fill_round_rect(c, fill_l, track_y + 2, fill_r - fill_l, 10, 5, theme::BananaAmber);
            }
        }
        // Subtle 5% ruler ticks inside the track bar
        for (int p = 5; p <= 95; p += 5) {
            const float pt = static_cast<float>(p) / 100.0f;
            const int tx = t_to_x(pt);
            if (tx >= 46 && tx <= 1198) {
                const bool major = (p % 10 == 0);
                fill_rect(c, tx - 1, track_y + (major ? 1 : 3), 2, major ? 12 : 8,
                          major ? Rgba{0x8E, 0x7A, 0x62, 190} : Rgba{0x6E, 0x5C, 0x48, 140});
            }
        }
        // Identical 108x60 START (0%) & GOAL (100%) anchor boxes scrolling at the ends of the track
        const int sx_box = x0 - 118;
        if (sx_box + 108 >= 44 && sx_box <= 1200) {
            fill_round_rect(c, sx_box, track_y - 23, 108, 60, 10, theme::TeakPanel);
            stroke_round_rect(c, sx_box, track_y - 23, 108, 60, 10, 2, theme::BrassHighlight);
            draw_text_centered(c, sx_box + 54, track_y - 10, "START", 2, theme::TextPrimary);
            draw_text_centered(c, sx_box + 54, track_y + 12, "(0%)", 2, theme::TextMuted);
        }
        const int gx_box = x1 + 10;
        if (gx_box + 108 >= 44 && gx_box <= 1200) {
            fill_round_rect(c, gx_box, track_y - 23, 108, 60, 10, theme::TeakPanel);
            stroke_round_rect(c, gx_box, track_y - 23, 108, 60, 10, 2, theme::BrassHighlight);
            draw_text_centered(c, gx_box + 54, track_y - 10, "GOAL", 2, theme::BananaAmber);
            draw_text_centered(c, gx_box + 54, track_y + 12, "(100%)", 2, theme::TextMuted);
        }
    }

    // Above track: K-O-N-G letter tiles (y=256, below controls row y=166..218) with non-overlapping doglegs
    int kong_pin_x[4]{};
    int kong_pin_n = 0;
    const char letters[4] = {'K', 'O', 'N', 'G'};
    if (!meta.has_kong_letters) {
        if (follow_active) c.clear_clip();
        draw_text_centered(c, 620, 276,
                           meta.is_boss ? "BOSS STAGE - NO K-O-N-G LETTERS"
                                        : (meta.is_k_stage ? "SECRET K-STAGE - NO K-O-N-G LETTERS"
                                                           : "NO K-O-N-G LETTERS IN THIS STAGE"),
                           3, theme::TextMuted);
        if (follow_active) c.set_clip(44, 226, 1156, 508);
    } else {
        int tile_x[4]{};
        for (int i = 0; i < 4; ++i) {
            const float kt = std::clamp(coords.kong_t[i], 0.02f, 0.98f);
            kong_pin_x[i] = t_to_x(kt);
            tile_x[i] = kong_pin_x[i];
        }
        kong_pin_n = 4;
        for (int i = 1; i < 4; ++i) {
            if (tile_x[i] - tile_x[i - 1] < 96) {
                tile_x[i] = tile_x[i - 1] + 96;
            }
        }
        if (!follow_active && tile_x[3] > view_x + view_w - 42) {
            tile_x[3] = view_x + view_w - 42;
            for (int i = 2; i >= 0; --i) {
                if (tile_x[i + 1] - tile_x[i] < 96)
                    tile_x[i] = tile_x[i + 1] - 96;
            }
        }

        for (int i = 0; i < 4; ++i) {
            const float kt = std::clamp(coords.kong_t[i], 0.02f, 0.98f);
            if (follow_active && (tile_x[i] < -10 || tile_x[i] > 1250) && (kong_pin_x[i] < -10 || kong_pin_x[i] > 1250)) {
                continue;
            }
            const int pct = static_cast<int>(std::lround(kt * 100.0f));
            const uint8_t bit = static_cast<uint8_t>(1u << i);
            KongTileState kst = KongTileState::Uncollected;
            if (rec.kong_mask & bit)
                kst = KongTileState::BankedNormalGold;
            else if (state.live_kong_mask & bit)
                kst = KongTileState::LiveRunEmerald;

            const bool collected = (kst != KongTileState::Uncollected);
            const bool missed = (!collected && has_live_coord && kt < dk_t);
            const Rgba line_col = collected ? theme::BananaAmber
                                            : (missed ? theme::BarrelCrimson : theme::TextDim);

            if (tile_x[i] == kong_pin_x[i]) {
                draw_dashed_line_v(c, kong_pin_x[i], 328, track_y - 4, 2, 5, 4, line_col);
            } else {
                const int mid_y = 336 + i * 7;
                draw_dashed_line_v(c, tile_x[i], 328, mid_y, 2, 5, 4, line_col);
                draw_dashed_line_h(c, tile_x[i], kong_pin_x[i], mid_y, 2, 5, 4, line_col);
                draw_dashed_line_v(c, kong_pin_x[i], mid_y, track_y - 4, 2, 5, 4, line_col);
            }
            fill_circle(c, static_cast<float>(kong_pin_x[i]), static_cast<float>(track_y - 4), 5.0f, line_col);

            draw_kong_tile(c, tile_x[i], 268, 68, letters[i], 0.0f, kst);
            char pct_buf[12];
            std::snprintf(pct_buf, sizeof(pct_buf), "%d%%", pct);
            draw_text_centered(c, tile_x[i], 308, pct_buf, 2,
                               collected ? theme::BananaAmber : theme::TextMuted);
        }
    }

    // Bonus Room entrance markers (B1, B2, ...) — shifted up above DK barrel, white text, avoid KONG lines
    const int b_done_trk = std::max<int>(rec.bonus_cleared, state.live_bonus_cleared);
    struct MarkerBox { int x0; int x1; };
    MarkerBox placed_boxes[4]{};
    int placed_n = 0;
    const int clamp_l = follow_active ? 36 : view_x;
    const int clamp_r = follow_active ? 1204 : (view_x + view_w);

    auto nudge_away_from_pins = [&](int cx, int w) -> int {
        int bx = std::clamp(cx - w / 2, clamp_l, clamp_r - w);
        for (int pass = 0; pass < 3; ++pass) {
            for (int k = 0; k < kong_pin_n; ++k) {
                if (kong_pin_x[k] >= bx - 6 && kong_pin_x[k] <= bx + w + 6) {
                    const int left_cand = kong_pin_x[k] - w - 8;
                    const int right_cand = kong_pin_x[k] + 8;
                    if (std::abs(left_cand + w / 2 - cx) <= std::abs(right_cand + w / 2 - cx) &&
                        left_cand >= clamp_l) {
                        bx = left_cand;
                    } else if (right_cand + w <= clamp_r) {
                        bx = right_cand;
                    }
                }
            }
            for (int p = 0; p < placed_n; ++p) {
                if (bx < placed_boxes[p].x1 + 6 && bx + w > placed_boxes[p].x0 - 6) {
                    if (placed_boxes[p].x0 - w - 6 >= clamp_l)
                        bx = placed_boxes[p].x0 - w - 6;
                    else if (placed_boxes[p].x1 + 6 + w <= clamp_r)
                        bx = placed_boxes[p].x1 + 6;
                }
            }
        }
        return std::clamp(bx, clamp_l, clamp_r - w);
    };

    for (uint8_t bi = 0; bi < coords.bonus_count && bi < 3; ++bi) {
        const float bt = std::clamp(coords.bonus_t[bi], 0.03f, 0.97f);
        const int bx = t_to_x(bt);
        if (follow_active && (bx < -40 || bx > 1280))
            continue;
        const bool b_cleared = (static_cast<int>(bi) < b_done_trk);
        const Rgba b_bg = b_cleared ? theme::CanopyEmeraldDark : theme::TeakPanel;
        const Rgba b_rim = b_cleared ? theme::CanopyEmerald : theme::BronzeBorder;

        const int bw = 46;
        const int box_x = nudge_away_from_pins(bx, bw);
        placed_boxes[placed_n++] = {box_x, box_x + bw};

        fill_rect(c, bx - 1, track_y - 26, 2, 26, b_rim);
        fill_circle(c, static_cast<float>(bx), static_cast<float>(track_y - 2), 4.0f, b_rim);
        fill_round_rect(c, box_x, track_y - 56, bw, 30, 7, b_bg);
        stroke_round_rect(c, box_x, track_y - 56, bw, 30, 7, 2, b_rim);
        char b_lbl[4];
        std::snprintf(b_lbl, sizeof(b_lbl), "B%u", static_cast<unsigned>(bi + 1));
        draw_text_centered(c, box_x + bw / 2, track_y - 48, b_lbl, 2, theme::TextPrimary);
    }

    // Secret Exit flag pin — says "EXIT", scale 2, always white text, shifted up above DK barrel
    if (meta.has_secret_exit && coords.secret_exit_t > 0.01f) {
        const float st = std::clamp(coords.secret_exit_t, 0.05f, 0.95f);
        const int sx = t_to_x(st);
        if (!follow_active || (sx >= -40 && sx <= 1280)) {
            const bool sec_found = rec.secret_exit_found || state.live_secret_exit_triggered;
            const Rgba s_bg = sec_found ? theme::CanopyEmeraldDark : theme::TeakPanel;
            const Rgba s_rim = sec_found ? theme::CanopyEmerald : theme::BronzeBorder;

            const int sw = 72;
            const int sbox_x = nudge_away_from_pins(sx, sw);
            fill_rect(c, sx - 1, track_y - 26, 2, 26, s_rim);
            fill_circle(c, static_cast<float>(sx), static_cast<float>(track_y + 7), 5.0f, s_rim);
            fill_round_rect(c, sbox_x, track_y - 56, sw, 30, 7, s_bg);
            stroke_round_rect(c, sbox_x, track_y - 56, sw, 30, 7, 2, s_rim);
            draw_text_centered(c, sbox_x + sw / 2, track_y - 48, "EXIT", 2, theme::TextPrimary);
        }
    }

    // Below track: Larger 76px Puzzle Pieces #1..#N with dedicated non-overlapping dogleg lanes
    if (meta.puzzle_pieces == 0) {
        if (follow_active) c.clear_clip();
        draw_text_centered(c, 620, 560, "BOSS STAGE - NO PUZZLE PIECES", 4, theme::TextMuted);
        if (follow_active) c.set_clip(44, 226, 1156, 508);
    } else {
        const int count = meta.puzzle_pieces;
        const int spacing = (count <= 5) ? 184 : (count <= 7 ? 148 : 118);
        const int start_x = 620 - ((count - 1) * spacing) / 2;
        const int piece_cy = 636;
        const int piece_sz = 76;

        int piece_x_arr[9]{};
        int pin_x_arr[9]{};
        for (int i = 0; i < count; ++i) {
            const float pt = std::clamp(coords.puzzle_t[i], 0.02f, 0.98f);
            pin_x_arr[i] = t_to_x(pt);
            piece_x_arr[i] = follow_active ? pin_x_arr[i] : (start_x + i * spacing);
        }
        if (follow_active) {
            // Keep pieces centered on their true track positions unless closer than 98px
            for (int i = 1; i < count; ++i) {
                if (piece_x_arr[i] - piece_x_arr[i - 1] < 98) {
                    piece_x_arr[i] = piece_x_arr[i - 1] + 98;
                }
            }
        }

        int left_rank = 0;
        int right_total = 0;
        for (int i = 0; i < count; ++i) {
            if (piece_x_arr[i] >= pin_x_arr[i])
                ++right_total;
        }
        int right_seen = 0;

        for (int i = 0; i < count; ++i) {
            const float pt = std::clamp(coords.puzzle_t[i], 0.02f, 0.98f);
            const int pct = static_cast<int>(std::lround(pt * 100.0f));
            const int pin_x = pin_x_arr[i];
            const int piece_x = piece_x_arr[i];

            // Advance monotone lane indices consistently before culling off-screen items
            int lane_idx = 0;
            if (piece_x >= pin_x) {
                lane_idx = (right_total - 1) - right_seen;
                ++right_seen;
            } else {
                lane_idx = left_rank;
                ++left_rank;
            }
            if (follow_active && (piece_x < -10 || piece_x > 1250) && (pin_x < -10 || pin_x > 1250)) {
                continue;
            }

            const uint16_t bit = static_cast<uint16_t>(1u << i);
            PuzzleSlotState pst = PuzzleSlotState::Missing;
            if (rec.puzzle_mask & bit)
                pst = PuzzleSlotState::BankedGold;
            else if (state.live_puzzle_mask & bit)
                pst = PuzzleSlotState::LiveRunEmerald;

            const bool collected = (pst != PuzzleSlotState::Missing);
            const bool missed = (!collected && has_live_coord && pt < dk_t);
            const Rgba conn_col = (pst == PuzzleSlotState::LiveRunEmerald)
                                      ? theme::CanopyEmerald
                                      : (pst == PuzzleSlotState::BankedGold
                                             ? theme::BananaAmber
                                             : (missed ? theme::BarrelCrimson : theme::TextDim));

            if (follow_active && piece_x == pin_x) {
                draw_dashed_line_v(c, pin_x, track_y + 18, piece_cy - 40, 2, 5, 4, conn_col);
            } else {
                const int jog_y = 446 + lane_idx * 14;
                draw_dashed_line_v(c, pin_x, track_y + 18, jog_y, 2, 5, 4, conn_col);
                draw_dashed_line_h(c, pin_x, piece_x, jog_y, 2, 5, 4, conn_col);
                draw_dashed_line_v(c, piece_x, jog_y, piece_cy - 40, 2, 5, 4, conn_col);
            }
            fill_circle(c, static_cast<float>(pin_x), static_cast<float>(track_y + 18), 5.0f, conn_col);

            draw_puzzle_piece(c, piece_x, piece_cy, piece_sz, i + 1, pst, true);
            char pct_buf[12];
            std::snprintf(pct_buf, sizeof(pct_buf), "%d%%", pct);
            draw_text_centered(c, piece_x, 684, pct_buf, 2,
                               collected ? (pst == PuzzleSlotState::LiveRunEmerald ? theme::CanopyEmerald : theme::BananaAmber)
                                         : theme::TextMuted);
            if (!collected) {
                draw_text_centered(c, piece_x, 708, "MISSING", 2,
                                   missed ? theme::BarrelCrimson : theme::TextDim);
            }
        }
    }

    // Live DK Barrel cursor (drawn last on track; percentage is pinned top-left)
    if (has_live_coord) {
        const int dk_px = t_to_x(dk_t);
        const int dk_cy = track_y + 7;
        fill_circle(c, static_cast<float>(dk_px), static_cast<float>(dk_cy), 24.0f,
                    Rgba{0xF5, 0xB8, 0x2E, 80});
        draw_mini_dk_barrel(c, dk_px, dk_cy, 32, 38);
    }

    if (follow_active) {
        c.clear_clip();
    }

    // Bottom Row: Identical EXIT STATUS & BONUS ROOMS cards from the LEVEL tab (y=746..958, h=212)
    draw_exit_and_bonus_cards(c, 746, 212, meta, rec, state, ui.settings.show_ta_targets_in_stage);
}

void draw_world_map_tab(Canvas& c, const DktfLiveState& state, const DktfUiState& ui) {
    const bool hard_data = is_hard_layer(state, ui);
    const int sel_w = std::clamp<int>(state.selected_world, 1, 7);
    const auto& stages = hard_data ? state.slot.hard_stages : state.slot.normal_stages;
    const Rgba focus_accent = theme::BananaAmber;

    // 1. Top 4-Stat Summary Strip (y=88..196, h=108) — 1-line headers + scale-5 values
    int total_kong = 0, max_kong = 0;
    int total_puz = 0, max_puz = 0;
    int total_gold = 0;
    for (size_t i = 0; i < kStageCount; ++i) {
        const auto& meta = kStages[i];
        const auto& rec = stages[i];
        if (meta.has_kong_letters) {
            max_kong += 4;
            for (int k = 0; k < 4; ++k) {
                if (rec.kong_mask & (1u << k))
                    ++total_kong;
            }
        }
        max_puz += meta.puzzle_pieces;
        for (int p = 0; p < meta.puzzle_pieces; ++p) {
            if (rec.puzzle_mask & (1u << p))
                ++total_puz;
        }
        if (rec.medal == TimeMedal::Gold || rec.medal == TimeMedal::ShinyGold)
            ++total_gold;
    }

    const int pct = std::clamp<int>(state.slot.game_progress, 0, 200);
    const char* stat_titles[4] = {"COMPLETION", "K-O-N-G", "PUZZLE PIECES", "TIME ATTACK"};
    char stat_vals[4][32];
    std::snprintf(stat_vals[0], 32, "%d%%", pct);
    std::snprintf(stat_vals[1], 32, "%d/%d", total_kong, max_kong);
    std::snprintf(stat_vals[2], 32, "%d/%d", total_puz, max_puz);
    std::snprintf(stat_vals[3], 32, "%d/%zu", total_gold, kStageCount);

    for (int i = 0; i < 4; ++i) {
        const int sx = 28 + i * 300;
        draw_driftwood_card(c, sx, 88, 284, 108, false);
        draw_text_centered(c, sx + 142, 100, stat_titles[i], 3, theme::TextMuted);
        draw_barrel_hoop_divider(c, sx + 22, 130, 240);
        draw_text_centered(c, sx + 142, 146, stat_vals[i], 5, theme::BananaAmber);
    }

    // 2. Left vertical rail: Island Tabs (W1..W7), hidden if locked & show_all_levels_in_world == false
    //    Rects match manifest.json btn_select_world_1..7: [28, 212 + w * 110, 276, 102]
    bool world_visible[7]{};
    for (int w = 0; w < 7; ++w) {
        if (ui.settings.show_all_levels_in_world || w == 0) {
            world_visible[w] = true;
            continue;
        }
        for (size_t i = 0; i < kStageCount; ++i) {
            if (kStages[i].world == w + 1 && (stages[i].unlocked || stages[i].cleared)) {
                world_visible[w] = true;
                break;
            }
        }
    }
    const int eff_w = world_visible[sel_w - 1] ? sel_w : 1;

    for (int w = 0; w < 7; ++w) {
        if (!world_visible[w])
            continue;
        const int tx = 28;
        const int ty = 212 + w * 110;
        const int tw = 276;
        const int th = 102;
        const bool active = (w + 1 == eff_w);

        fill_round_rect(c, tx, ty, tw, th, 12, active ? theme::DriftwoodElevated : theme::DriftwoodPanel);
        stroke_round_rect(c, tx, ty, tw, th, 12, active ? 3 : 2,
                          active ? focus_accent : theme::BronzeBorder);

        char full_label[64];
        std::snprintf(full_label, sizeof(full_label), "%s %s", kWorlds[w].short_code, kWorlds[w].name);
        const int text_x = tx + 16;
        const int max_w = tw - 32; // 244px -> all 7 names wrap cleanly onto 2 lines at scale 3
        auto lines = wrap_text_lines(full_label, 3, max_w, 2);
        const int line_h = 7 * 3;
        const int gap = 6;
        const int total_h = static_cast<int>(lines.size()) * line_h +
                            std::max(0, static_cast<int>(lines.size()) - 1) * gap;
        int cy = ty + (th - total_h) / 2;
        const Rgba name_col = active ? theme::TextPrimary : theme::TextMuted;

        for (size_t li = 0; li < lines.size(); ++li) {
            const std::string& line = lines[li];
            if (li == 0 && line.size() >= 2 && line[0] == 'W') {
                draw_text(c, text_x, cy, std::string_view(line).substr(0, 2), 3,
                          active ? focus_accent : theme::BrassHighlight);
                if (line.size() > 2) {
                    draw_text(c, text_x + 2 * 6 * 3, cy, std::string_view(line).substr(2), 3, name_col);
                }
            } else {
                draw_text(c, text_x, cy, line, 3, name_col);
            }
            cy += line_h + gap;
        }
    }

    // 3. Right: Main stage list panel (x=320..1212, y=212..976, h=764)
    draw_driftwood_card(c, 320, 212, 892, 764, false);
    const auto& wmeta = kWorlds[eff_w - 1];

    // Collect stages for selected world (total for X/Y CLEARED, filtered for visible list)
    int world_stages[16]{};
    int visible_count = 0;
    int world_total = 0;
    int world_cleared = 0;
    for (size_t i = 0; i < kStageCount && visible_count < 16; ++i) {
        if (kStages[i].world == eff_w) {
            ++world_total;
            if (stages[i].cleared)
                ++world_cleared;
            if (ui.settings.show_all_levels_in_world || stages[i].unlocked || stages[i].cleared) {
                world_stages[visible_count++] = static_cast<int>(i);
            }
        }
    }
    const bool all_world_cleared = (world_total > 0 && world_cleared >= world_total);

    // World Title Header (y=226..294, h=68)
    fill_round_rect(c, 336, 226, 860, 68, 10, theme::TeakPanel);
    stroke_round_rect(c, 336, 226, 860, 68, 10, 2, theme::BronzeBorder);
    draw_text(c, 356, 242, wmeta.name, 5, theme::TextPrimary);

    char clr_buf[24];
    std::snprintf(clr_buf, sizeof(clr_buf), "%d/%d CLEARED", world_cleared, world_total);
    fill_round_rect(c, 924, 236, 256, 48, 10,
                    all_world_cleared ? theme::CanopyEmeraldDark : theme::DriftwoodPanel);
    stroke_round_rect(c, 924, 236, 256, 48, 10, 2,
                      all_world_cleared ? theme::CanopyEmerald : theme::BronzeBorder);
    draw_text_centered(c, 1052, 250, clr_buf, 3,
                       all_world_cleared ? theme::CanopyEmerald : theme::TextPrimary);

    // 4. Scrollable Double-Height Two-Line Stage Cards (4 visible rows, Viewport y=308..958)
    constexpr int kVisibleRows = 4;
    const int max_scroll = std::max(0, visible_count - kVisibleRows);
    const int scroll = std::clamp(ui.world_map_scroll, 0, max_scroll);

    const int card_x = 336;
    const int card_w = 788;
    const int row_h = 152;
    const int row_pitch = 162;
    const int view_top = 310;

    c.set_clip(332, 306, 796, 654);
    for (int slot_i = 0; slot_i < kVisibleRows; ++slot_i) {
        const int list_idx = scroll + slot_i;
        if (list_idx >= visible_count)
            break;

        const int st_idx = world_stages[list_idx];
        const auto& st = kStages[st_idx];
        const StageSaveRecord& rec = stages[st_idx];
        const bool is_cur = (st_idx == state.active_stage_idx);
        const int ry = view_top + slot_i * row_pitch;

        fill_round_rect(c, card_x, ry, card_w, row_h, 12,
                        is_cur ? theme::DriftwoodElevated : theme::TeakPanel);
        stroke_round_rect(c, card_x, ry, card_w, row_h, 12, is_cur ? 3 : 2,
                          is_cur ? focus_accent : theme::BronzeBorder);

        // ---- Line 1 (Top): Stage code pill + large Stage Title ----
        fill_round_rect(c, card_x + 16, ry + 16, 128, 44, 8,
                        rec.cleared ? theme::CanopyEmeraldDark : theme::RecessedStone);
        stroke_round_rect(c, card_x + 16, ry + 16, 128, 44, 8, 2,
                          rec.cleared ? theme::CanopyEmerald : theme::BronzeBorder);
        draw_text_centered(c, card_x + 80, ry + 28, st.code, 3,
                           rec.cleared ? theme::CanopyEmerald : theme::TextPrimary);

        const Rgba title_col = rec.unlocked ? theme::TextPrimary : theme::TextDim;
        if (measure_text_w(st.name, 4) <= 616) {
            draw_text(c, card_x + 160, ry + 24, st.name, 4, title_col);
        } else {
            draw_text_wrapped(c, card_x + 160, ry + 12, 616, 52, st.name, 3, title_col, false, 2);
        }

        // Subtle inner divider between Line 1 and Line 2
        fill_rect(c, card_x + 16, ry + 72, card_w - 32, 2, Rgba{0x3E, 0x2F, 0x22, 180});

        // ---- Line 2 (Bottom): Self-explanatory collectibles & timer ----
        const int cy2 = ry + 112;

        // Col 1: K-O-N-G pips (or aligned "- - - -" blank spacing when stage has no K-O-N-G letters)
        if (st.has_kong_letters) {
            const float ma[4] = {-3.0f, 2.0f, -2.0f, 3.0f};
            const char ml[4] = {'K', 'O', 'N', 'G'};
            for (int k = 0; k < 4; ++k) {
                const bool has_k = (rec.kong_mask & (1u << k)) != 0;
                draw_kong_tile(c, 376 + k * 44, cy2, 38, ml[k], ma[k],
                               has_k ? KongTileState::BankedNormalGold : KongTileState::Uncollected);
            }
        } else {
            for (int k = 0; k < 4; ++k) {
                draw_text_centered(c, 376 + k * 44, cy2 - 10, "-", 3, theme::TextDim, false);
            }
        }

        // Col 2: Prominent procedural puzzle piece icon (42px) + larger scale-4 count
        int pgot = 0;
        for (int p = 0; p < st.puzzle_pieces; ++p) {
            if (rec.puzzle_mask & (1u << p))
                ++pgot;
        }
        const bool all_puz = (st.puzzle_pieces > 0 && pgot >= st.puzzle_pieces);
        const bool some_puz = (st.puzzle_pieces > 0 && pgot > 0);
        draw_puzzle_icon_mini(c, 574, cy2, 42,
                              all_puz ? theme::BananaAmber
                                      : (some_puz ? theme::DkGoldShadow : theme::RecessedStone),
                              all_puz ? theme::DkGoldShadow
                                      : (some_puz ? theme::BananaAmber : theme::BronzeBorder));
        char pbuf[16];
        if (st.puzzle_pieces > 0)
            std::snprintf(pbuf, sizeof(pbuf), "%d/%u", pgot, st.puzzle_pieces);
        else
            std::snprintf(pbuf, sizeof(pbuf), "--");
        draw_text(c, 606, ry + 98, pbuf, 4,
                  all_puz ? theme::BananaAmber : (st.puzzle_pieces > 0 ? theme::TextPrimary : theme::TextDim));

        // Col 3: Explicit "EXIT 1-A" pill (omit "EXIT " when there are 2 exits like "6-A, 6-B")
        if (st.has_secret_exit) {
            char sbuf[24];
            const bool two_exits = (std::strchr(st.secret_unlocks, ',') != nullptr);
            if (two_exits)
                std::snprintf(sbuf, sizeof(sbuf), "%s", st.secret_unlocks);
            else
                std::snprintf(sbuf, sizeof(sbuf), "EXIT %s", st.secret_unlocks);
            fill_round_rect(c, 704, ry + 92, 168, 40, 8,
                            rec.secret_exit_found ? theme::CanopyEmeraldDark : theme::RecessedStone);
            stroke_round_rect(c, 704, ry + 92, 168, 40, 8, 2,
                              rec.secret_exit_found ? theme::CanopyEmerald : theme::BronzeBorder);
            draw_text_centered(c, 788, ry + 102, sbuf, 3,
                               rec.secret_exit_found ? theme::CanopyEmerald : theme::TextMuted);
        } else {
            draw_text_centered(c, 788, ry + 105, "--", 2, Rgba{0x4E, 0x47, 0x3F, 255}, false);
        }

        // Col 4: Time Attack medal ring + best time
        draw_medal_icon(c, 904, cy2, 16, rec.medal);
        char tbuf[16];
        format_time_cs(rec.best_time_cs, tbuf, sizeof(tbuf));
        draw_text(c, 932, ry + 102, tbuf, 3, rec.best_time_cs ? theme::TextPrimary : theme::TextDim);
    }
    c.clear_clip();

    // 5. Right-Edge Scroll Controls & Subtle Scrollbar Thumb (x=1136..1204, y=308..958)
    //    Larger touch targets matching manifest.json: UP [1136, 308, 68, 136], DOWN [1136, 822, 68, 136]
    const bool can_up = (scroll > 0);
    const bool can_dn = (scroll < max_scroll);

    fill_round_rect(c, 1136, 308, 68, 136, 12, can_up ? theme::DriftwoodElevated : theme::TeakPanel);
    stroke_round_rect(c, 1136, 308, 68, 136, 12, 2, can_up ? focus_accent : theme::BronzeBorder);
    draw_chevron_arrow(c, 1170, 376, 18, 12, true, can_up ? focus_accent : theme::TextDim);

    const int trk_x = 1162;
    const int trk_y = 456;
    const int trk_w = 16;
    const int trk_h = 354;
    fill_round_rect(c, trk_x, trk_y, trk_w, trk_h, 8, theme::RecessedStone);
    stroke_round_rect(c, trk_x, trk_y, trk_w, trk_h, 8, 2, theme::BronzeBorder);
    if (max_scroll > 0) {
        const int thumb_h = std::max(52, (trk_h * kVisibleRows) / visible_count);
        const int thumb_y = trk_y + ((trk_h - thumb_h) * scroll) / max_scroll;
        fill_round_rect(c, trk_x + 2, thumb_y + 2, trk_w - 4, thumb_h - 4, 6, focus_accent);
    } else {
        fill_round_rect(c, trk_x + 2, trk_y + 2, trk_w - 4, trk_h - 4, 6, theme::BronzeBorder);
    }

    fill_round_rect(c, 1136, 822, 68, 136, 12, can_dn ? theme::DriftwoodElevated : theme::TeakPanel);
    stroke_round_rect(c, 1136, 822, 68, 136, 12, 2, can_dn ? focus_accent : theme::BronzeBorder);
    draw_chevron_arrow(c, 1170, 890, 18, 12, false, can_dn ? focus_accent : theme::TextDim);
}

void draw_modal(Canvas& c, const DktfUiState& ui) {
    // Full-screen backdrop & elevated driftwood modal ([20, 20, 1200, 1040])
    fill_rect(c, 0, 0, theme::CanvasW, theme::CanvasH, Rgba{8, 10, 12, 215});

    const Rgba focus_accent = theme::BananaAmber;
    draw_driftwood_card(c, 20, 20, 1200, 1040, true);

    // Two-tab header: SETTINGS | CHEATS + Close X (y=40..112, h=72)
    const bool is_set = (ui.modal_tab == ModalTab::Settings);
    fill_round_rect(c, 48, 40, 320, 72, 12, is_set ? theme::DriftwoodElevated : theme::TeakPanel);
    stroke_round_rect(c, 48, 40, 320, 72, 12, is_set ? 3 : 2,
                      is_set ? focus_accent : theme::BronzeBorder);
    draw_text_centered(c, 208, 62, "SETTINGS", 4, is_set ? focus_accent : theme::TextMuted);

    fill_round_rect(c, 388, 40, 320, 72, 12, !is_set ? theme::DriftwoodElevated : theme::TeakPanel);
    stroke_round_rect(c, 388, 40, 320, 72, 12, !is_set ? 3 : 2,
                      !is_set ? theme::BarrelCrimson : theme::BronzeBorder);
    draw_text_centered(c, 548, 62, "CHEATS", 4, !is_set ? theme::BarrelCrimson : theme::TextMuted);

    fill_round_rect(c, 1120, 40, 72, 72, 12, theme::TeakPanel);
    stroke_round_rect(c, 1120, 40, 72, 72, 12, 2, theme::BronzeBorder);
    draw_text_centered(c, 1156, 62, "X", 4, theme::TextPrimary);

    draw_barrel_hoop_divider(c, 48, 128, 1144);

    // Full-screen comfortable rows (6 slots fit cleanly without scrolling: y=148..1020)
    auto draw_row = [&](int idx, const char* title, const char* desc, const char* pill,
                        Rgba pill_bg, Rgba pill_border, Rgba pill_txt) {
        const int ry = 148 + idx * 148;
        fill_round_rect(c, 48, ry, 1144, 132, 14, theme::TeakPanel);
        stroke_round_rect(c, 48, ry, 1144, 132, 14, 2, theme::BronzeBorder);
        draw_text(c, 76, ry + 22, title, 4, theme::TextPrimary);
        draw_text(c, 76, ry + 74, desc, 3, theme::TextMuted);

        fill_round_rect(c, 936, ry + 32, 232, 68, 12, pill_bg);
        stroke_round_rect(c, 936, ry + 32, 232, 68, 12, 2, pill_border);
        draw_text_centered(c, 1052, ry + 56, pill, 3, pill_txt);
    };

    if (is_set) {
        draw_row(0, "All Levels Visible on World List",
                 "Show locked stages in World list",
                 ui.settings.show_all_levels_in_world ? "SHOW" : "HIDE",
                 ui.settings.show_all_levels_in_world ? theme::CanopyEmeraldDark : theme::RecessedStone,
                 ui.settings.show_all_levels_in_world ? theme::CanopyEmerald : theme::BronzeBorder,
                 ui.settings.show_all_levels_in_world ? theme::CanopyEmerald : theme::TextMuted);
        draw_row(1, "Highlight Missing Puzzle Numbers",
                 "Show slot numbers (#1-#9) on missing pieces",
                 ui.settings.highlight_missing_puzzle_numbers ? "ON" : "OFF",
                 ui.settings.highlight_missing_puzzle_numbers ? theme::CanopyEmeraldDark : theme::RecessedStone,
                 ui.settings.highlight_missing_puzzle_numbers ? theme::CanopyEmerald : theme::BronzeBorder,
                 ui.settings.highlight_missing_puzzle_numbers ? theme::CanopyEmerald : theme::TextMuted);
        draw_row(2, "Time Attack Targets in Level Tab",
                 "Show Bronze, Silver & Gold times in Exit",
                 ui.settings.show_ta_targets_in_stage ? "ON" : "OFF",
                 ui.settings.show_ta_targets_in_stage ? theme::CanopyEmeraldDark : theme::RecessedStone,
                 ui.settings.show_ta_targets_in_stage ? theme::CanopyEmerald : theme::BronzeBorder,
                 ui.settings.show_ta_targets_in_stage ? theme::CanopyEmerald : theme::TextMuted);
    } else {
        auto on_off = [](bool v) { return v ? "ACTIVE" : "OFF"; };
        auto pbg = [](bool v) { return v ? theme::BarrelCrimsonDark : theme::RecessedStone; };
        auto pbrd = [](bool v) { return v ? theme::BarrelCrimson : theme::BronzeBorder; };
        auto ptxt = [](bool v) { return v ? theme::TextPrimary : theme::TextMuted; };
        draw_row(0, "Infinite Hearts", "Refill and lock DK & Buddy hearts at max",
                 on_off(ui.cheats.infinite_hearts), pbg(ui.cheats.infinite_hearts),
                 pbrd(ui.cheats.infinite_hearts), ptxt(ui.cheats.infinite_hearts));
        draw_row(1, "Infinite Red Balloons", "Lock Red Balloon stockpile at 99",
                 on_off(ui.cheats.infinite_balloons), pbg(ui.cheats.infinite_balloons),
                 pbrd(ui.cheats.infinite_balloons), ptxt(ui.cheats.infinite_balloons));
        draw_row(2, "Infinite Banana Coins", "Lock Banana Coin balance at 999",
                 on_off(ui.cheats.infinite_banana_coins), pbg(ui.cheats.infinite_banana_coins),
                 pbrd(ui.cheats.infinite_banana_coins), ptxt(ui.cheats.infinite_banana_coins));
        draw_row(3, "Infinite Underwater Air", "Prevent oxygen depletion while swimming",
                 on_off(ui.cheats.infinite_underwater_air), pbg(ui.cheats.infinite_underwater_air),
                 pbrd(ui.cheats.infinite_underwater_air), ptxt(ui.cheats.infinite_underwater_air));
        draw_row(4, "Infinite Vehicle Shield", "Keep Minecart & Rocket Barrel shields full",
                 on_off(ui.cheats.infinite_vehicle_shield), pbg(ui.cheats.infinite_vehicle_shield),
                 pbrd(ui.cheats.infinite_vehicle_shield), ptxt(ui.cheats.infinite_vehicle_shield));
        draw_row(5, "Infinite Banana Juice", "Keep equipped Banana Juice charges full",
                 on_off(ui.cheats.infinite_banana_juice), pbg(ui.cheats.infinite_banana_juice),
                 pbrd(ui.cheats.infinite_banana_juice), ptxt(ui.cheats.infinite_banana_juice));
    }
}

} // namespace

void render_full_screen(Canvas& canvas, const DktfLiveState& state, const DktfUiState& ui) {
    if (canvas.width != theme::CanvasW || canvas.height != theme::CanvasH) {
        canvas.resize(theme::CanvasW, theme::CanvasH);
    }

    if (!state.in_save_slot) {
        draw_title_screen(canvas);
        return;
    }

    draw_volcanic_background(canvas);
    draw_header(canvas, state);

    switch (ui.active_tab) {
    case UiTab::Stage:
        draw_stage_tab(canvas, state, ui);
        if (ui.show_live_tracker_overlay &&
            state.active_stage_idx >= 0 && state.active_stage_idx < static_cast<int>(kStageCount)) {
            draw_live_tracker_overlay(canvas, state, ui);
        }
        break;
    case UiTab::WorldMap: draw_world_map_tab(canvas, state, ui); break;
    }

    draw_navbar(canvas, ui);

    if (ui.modal_open) {
        draw_modal(canvas, ui);
    }
}

bool render_module_image(std::string_view key, Canvas& out) {
    if (key == "module:dktf:ui/title_emblem") {
        out.resize(320, 220);
        out.clear(Rgba{0, 0, 0, 0});
        draw_dk_barrel_emblem(out, 160, 110, 220, 170);
        return true;
    }
    if (key == "module:dktf:ui/kong_k_gold") {
        out.resize(128, 128);
        out.clear(Rgba{0, 0, 0, 0});
        draw_kong_tile(out, 64, 64, 96, 'K', -3.0f, KongTileState::BankedNormalGold);
        return true;
    }
    if (key == "module:dktf:ui/puzzle_gold") {
        out.resize(96, 96);
        out.clear(Rgba{0, 0, 0, 0});
        draw_puzzle_piece(out, 48, 48, 76, 1, PuzzleSlotState::BankedGold, true);
        return true;
    }
    if (key == "module:dktf:ui/heart_dk") {
        out.resize(64, 64);
        out.clear(Rgba{0, 0, 0, 0});
        draw_heart_pip(out, 32, 32, 48, true, false, BuddyKong::SoloDK);
        return true;
    }
    if (key == "module:dktf:ui/coin") {
        out.resize(48, 48);
        out.clear(Rgba{0, 0, 0, 0});
        draw_banana_coin_icon(out, 24, 24, 18);
        return true;
    }
    if (key == "module:dktf:ui/balloon") {
        out.resize(48, 48);
        out.clear(Rgba{0, 0, 0, 0});
        draw_red_balloon_icon(out, 24, 24, 16);
        return true;
    }
    if (key == "module:dktf:ui/gear") {
        out.resize(48, 48);
        out.clear(Rgba{0, 0, 0, 0});
        draw_gear_icon(out, 24, 24, 18, theme::BananaAmber);
        return true;
    }
    return false;
}

} // namespace dktf::ui
