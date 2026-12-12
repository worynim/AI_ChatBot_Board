#include "display.h"

#include <stdio.h>
#include <string.h>

#include <driver/i2c_master.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_ssd1306.h>
#include <esp_log.h>

#include "board_config.h"

static const char *TAG = "display";

#define WAVE_CENTER_Y 45  // 0..7 상태·시간, 10..23 효과 이름, 28..62 파형

static esp_lcd_panel_handle_t panel;
// SSD1306 페이지 형식: fb[page * WIDTH + x], 한 바이트 = 세로 8픽셀 (bit0이 위)
static uint8_t fb[DISPLAY_WIDTH * DISPLAY_HEIGHT / 8];

// 5x7 글꼴 (열 단위, bit0이 위). 숫자, 대문자 A-Z, '.', 's'만 담는다
static const struct {
    char ch;
    uint8_t cols[5];
} FONT[] = {
    {'0', {0x3E, 0x51, 0x49, 0x45, 0x3E}}, {'1', {0x00, 0x42, 0x7F, 0x40, 0x00}},
    {'2', {0x42, 0x61, 0x51, 0x49, 0x46}}, {'3', {0x21, 0x41, 0x45, 0x4B, 0x31}},
    {'4', {0x18, 0x14, 0x12, 0x7F, 0x10}}, {'5', {0x27, 0x45, 0x45, 0x45, 0x39}},
    {'6', {0x3C, 0x4A, 0x49, 0x49, 0x30}}, {'7', {0x01, 0x71, 0x09, 0x05, 0x03}},
    {'8', {0x36, 0x49, 0x49, 0x49, 0x36}}, {'9', {0x06, 0x49, 0x49, 0x29, 0x1E}},
    {'A', {0x7E, 0x11, 0x11, 0x11, 0x7E}}, {'B', {0x7F, 0x49, 0x49, 0x49, 0x36}},
    {'C', {0x3E, 0x41, 0x41, 0x41, 0x22}}, {'D', {0x7F, 0x41, 0x41, 0x22, 0x1C}},
    {'E', {0x7F, 0x49, 0x49, 0x49, 0x41}}, {'F', {0x7F, 0x09, 0x09, 0x09, 0x01}},
    {'G', {0x3E, 0x41, 0x49, 0x49, 0x7A}}, {'H', {0x7F, 0x08, 0x08, 0x08, 0x7F}},
    {'I', {0x00, 0x41, 0x7F, 0x41, 0x00}}, {'J', {0x20, 0x40, 0x41, 0x3F, 0x01}},
    {'K', {0x7F, 0x08, 0x14, 0x22, 0x41}}, {'L', {0x7F, 0x40, 0x40, 0x40, 0x40}},
    {'M', {0x7F, 0x02, 0x0C, 0x02, 0x7F}}, {'N', {0x7F, 0x04, 0x08, 0x10, 0x7F}},
    {'O', {0x3E, 0x41, 0x41, 0x41, 0x3E}}, {'P', {0x7F, 0x09, 0x09, 0x09, 0x06}},
    {'Q', {0x3E, 0x41, 0x51, 0x21, 0x5E}}, {'R', {0x7F, 0x09, 0x19, 0x29, 0x46}},
    {'S', {0x46, 0x49, 0x49, 0x49, 0x31}}, {'T', {0x01, 0x01, 0x7F, 0x01, 0x01}},
    {'U', {0x3F, 0x40, 0x40, 0x40, 0x3F}}, {'V', {0x1F, 0x20, 0x40, 0x20, 0x1F}},
    {'W', {0x3F, 0x40, 0x38, 0x40, 0x3F}}, {'X', {0x63, 0x14, 0x08, 0x14, 0x63}},
    {'Y', {0x07, 0x08, 0x70, 0x08, 0x07}}, {'Z', {0x61, 0x51, 0x49, 0x45, 0x43}},
    {'.', {0x00, 0x60, 0x60, 0x00, 0x00}}, {'s', {0x48, 0x54, 0x54, 0x54, 0x20}},
};

static void set_pixel(int x, int y)
{
    if (x >= 0 && x < DISPLAY_WIDTH && y >= 0 && y < DISPLAY_HEIGHT) {
        fb[(y / 8) * DISPLAY_WIDTH + x] |= (uint8_t)(1 << (y % 8));
    }
}

static void clear_pixel(int x, int y)
{
    if (x >= 0 && x < DISPLAY_WIDTH && y >= 0 && y < DISPLAY_HEIGHT) {
        fb[(y / 8) * DISPLAY_WIDTH + x] &= (uint8_t)~(1 << (y % 8));
    }
}

static void fill_circle(int cx, int cy, int r, bool on)
{
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            if (dx * dx + dy * dy > r * r) continue;
            if (on) set_pixel(cx + dx, cy + dy);
            else clear_pixel(cx + dx, cy + dy);
        }
    }
}

// 정수 브레젠험 직선
static void draw_line(int x0, int y0, int x1, int y1)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    for (int err = dx + dy;;) {
        set_pixel(x0, y0);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void toggle_pixel(int x, int y)
{
    if (x >= 0 && x < DISPLAY_WIDTH && y >= 0 && y < DISPLAY_HEIGHT) {
        fb[(y / 8) * DISPLAY_WIDTH + x] ^= (uint8_t)(1 << (y % 8));
    }
}

static const uint8_t *glyph(char ch)
{
    for (size_t i = 0; i < sizeof(FONT) / sizeof(FONT[0]); i++) {
        if (FONT[i].ch == ch) return FONT[i].cols;
    }
    return NULL;  // 공백 등은 그리지 않는다
}

// 글자 간격 1열 포함 (5+1)*scale 폭으로 그린다
static void draw_text(int x, int y, const char *s, int scale)
{
    for (; *s; s++, x += 6 * scale) {
        const uint8_t *cols = glyph(*s);
        if (!cols) continue;
        for (int cx = 0; cx < 5; cx++) {
            for (int cy = 0; cy < 7; cy++) {
                if (!(cols[cx] & (1 << cy))) continue;
                for (int dx = 0; dx < scale; dx++) {
                    for (int dy = 0; dy < scale; dy++) {
                        set_pixel(x + cx * scale + dx, y + cy * scale + dy);
                    }
                }
            }
        }
    }
}

esp_err_t display_init(void)
{
    i2c_master_bus_handle_t bus;
    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = DISPLAY_SDA_PIN,
        .scl_io_num = DISPLAY_SCL_PIN,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = 1,
    };
    esp_lcd_panel_io_handle_t io;
    esp_lcd_panel_io_i2c_config_t io_cfg = {
        .dev_addr = 0x3C,
        .scl_speed_hz = 1000 * 1000,
        .control_phase_bytes = 1,
        .dc_bit_offset = 6,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .transaction_timeout_ms = 100,  // 미연결 시 무한 대기 방지
    };
    esp_lcd_panel_ssd1306_config_t ssd_cfg = {.height = DISPLAY_HEIGHT};
    esp_lcd_panel_dev_config_t panel_cfg = {
        .reset_gpio_num = GPIO_NUM_NC,
        .bits_per_pixel = 1,
        .vendor_config = &ssd_cfg,
    };
    esp_lcd_panel_handle_t p = NULL;

    esp_err_t err;
    if ((err = i2c_new_master_bus(&bus_cfg, &bus)) != ESP_OK ||
        (err = esp_lcd_new_panel_io_i2c(bus, &io_cfg, &io)) != ESP_OK ||
        (err = esp_lcd_new_panel_ssd1306(io, &panel_cfg, &p)) != ESP_OK ||
        (err = esp_lcd_panel_reset(p)) != ESP_OK ||
        (err = esp_lcd_panel_init(p)) != ESP_OK ||
        (err = esp_lcd_panel_mirror(p, DISPLAY_MIRROR_X, DISPLAY_MIRROR_Y)) != ESP_OK ||
        (err = esp_lcd_panel_disp_on_off(p, true)) != ESP_OK) {
        ESP_LOGW(TAG, "OLED unavailable: %s", esp_err_to_name(err));
        return err;
    }
    panel = p;
    return ESP_OK;
}

static void flush(void)
{
    esp_err_t err = esp_lcd_panel_draw_bitmap(panel, 0, 0, DISPLAY_WIDTH, DISPLAY_HEIGHT, fb);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "draw failed: %s", esp_err_to_name(err));
    }
}

void display_show(const parrot_view_t *v)
{
    if (!panel) {
        return;
    }
    static const char *STATE_TEXT[] = {
        [PARROT_READY] = "READY",
        [PARROT_RECORDING] = "REC",
        [PARROT_PLAYING] = "PLAY",
    };

    memset(fb, 0, sizeof(fb));
    draw_text(0, 0, STATE_TEXT[v->state], 1);

    char time[8];
    snprintf(time, sizeof(time), "%u.%us", v->tenths / 10, v->tenths % 10);
    draw_text(DISPLAY_WIDTH - (int)strlen(time) * 6 + 1, 0, time, 1);

    const char *name = effect_name(v->effect);
    draw_text((DISPLAY_WIDTH - (int)strlen(name) * 12 + 2) / 2, 10, name, 2);

    for (int x = 0; x < WAVE_COLS && x < DISPLAY_WIDTH; x++) {
        if ((size_t)x < v->filled_cols) {
            int h = v->heights[x];
            for (int y = WAVE_CENTER_Y - h; y <= WAVE_CENTER_Y + h; y++) {
                set_pixel(x, y);
            }
        } else if (x % 4 == 0) {
            set_pixel(x, WAVE_CENTER_Y);  // 남은 녹음 시간
        }
    }
    if (v->cursor_col >= 0) {
        for (int y = WAVE_CENTER_Y - WAVE_HALF_HEIGHT; y <= WAVE_CENTER_Y + WAVE_HALF_HEIGHT; y += 2) {
            toggle_pixel(v->cursor_col, y);  // 파형 위에서도 보이게 반전
            toggle_pixel(v->cursor_col + 1, y);
        }
    }

    flush();
}

#define EYE_Y     28
#define EYE_DX    26  // 화면 가운데에서 눈까지 거리
#define EYE_R     13
#define PUPIL_R   5
#define BEAK_TOP  36
#define BEAK_LEN  20

void display_show_face(const parrot_face_t *f)
{
    if (!panel) {
        return;
    }
    const int cx = DISPLAY_WIDTH / 2;
    memset(fb, 0, sizeof(fb));
    draw_text(0, 0, effect_name(f->effect), 1);

    // 머리 깃털 세 가닥
    draw_line(cx - 4, 12, cx - 9, 2);
    draw_line(cx, 12, cx, 1);
    draw_line(cx + 4, 12, cx + 9, 2);

    for (int side = -1; side <= 1; side += 2) {
        int ex = cx + side * EYE_DX;
        if (f->eyes_closed) {
            for (int t = 0; t < 2; t++) {
                draw_line(ex - EYE_R, EYE_Y + t, ex + EYE_R, EYE_Y + t);  // 감은 눈
            }
        } else {
            fill_circle(ex, EYE_Y, EYE_R, true);
            fill_circle(ex + f->look * (EYE_R - PUPIL_R - 2), EYE_Y + 1, PUPIL_R, false);
        }
    }

    // 갈고리 부리: 아래로 갈수록 좁아지고 끝이 왼쪽으로 휜다. 가로 틈 한 줄이 위아래 부리를 나눈다
    for (int y = 0; y < BEAK_LEN; y++) {
        int half = 9 - y * 9 / BEAK_LEN;
        int shift = -(y * y) / 60;
        for (int x = -half; x <= half; x++) {
            if (y != 9) set_pixel(cx + shift + x, BEAK_TOP + y);
        }
    }
    flush();
}

void display_set_power(bool on)
{
    if (panel) {
        esp_lcd_panel_disp_on_off(panel, on);
    }
}
