#include "display.h"

#include <string.h>

#include <driver/i2c_master.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_ssd1306.h>
#include <esp_log.h>

#include "board_config.h"

static const char *TAG = "display";

static esp_lcd_panel_handle_t panel;
// SSD1306 페이지 형식: fb[page * WIDTH + x], 한 바이트 = 세로 8픽셀 (bit0이 위)
static uint8_t fb[DISPLAY_WIDTH * DISPLAY_HEIGHT / 8];

// 5x7 글꼴 (열 단위, bit0이 위). 화면에 쓰는 문자만 담는다
static const struct {
    char ch;
    uint8_t cols[5];
} FONT[] = {
    {'0', {0x3E, 0x51, 0x49, 0x45, 0x3E}}, {'1', {0x00, 0x42, 0x7F, 0x40, 0x00}},
    {'2', {0x42, 0x61, 0x51, 0x49, 0x46}}, {'3', {0x21, 0x41, 0x45, 0x4B, 0x31}},
    {'4', {0x18, 0x14, 0x12, 0x7F, 0x10}}, {'5', {0x27, 0x45, 0x45, 0x45, 0x39}},
    {'6', {0x3C, 0x4A, 0x49, 0x49, 0x30}}, {'7', {0x01, 0x71, 0x09, 0x05, 0x03}},
    {'8', {0x36, 0x49, 0x49, 0x49, 0x36}}, {'9', {0x06, 0x49, 0x49, 0x29, 0x1E}},
    {'C', {0x3E, 0x41, 0x41, 0x41, 0x22}}, {'D', {0x7F, 0x41, 0x41, 0x22, 0x1C}},
    {'E', {0x7F, 0x49, 0x49, 0x49, 0x41}}, {'H', {0x7F, 0x08, 0x08, 0x08, 0x7F}},
    {'I', {0x00, 0x41, 0x7F, 0x41, 0x00}}, {'L', {0x7F, 0x40, 0x40, 0x40, 0x40}},
    {'R', {0x7F, 0x09, 0x19, 0x29, 0x46}}, {'T', {0x01, 0x01, 0x7F, 0x01, 0x01}},
    {'X', {0x63, 0x14, 0x08, 0x14, 0x63}},
};

static void set_pixel(int x, int y)
{
    if (x >= 0 && x < DISPLAY_WIDTH && y >= 0 && y < DISPLAY_HEIGHT) {
        fb[(y / 8) * DISPLAY_WIDTH + x] |= (uint8_t)(1 << (y % 8));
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

void display_show(uint8_t group, walkie_state_t state)
{
    if (!panel) {
        return;
    }
    static const char *STATE_TEXT[] = {
        [WALKIE_IDLE] = "IDLE",
        [WALKIE_TX] = "TX",
        [WALKIE_RX] = "RX",
    };
    char num[2] = {(char)('1' + group), '\0'};

    memset(fb, 0, sizeof(fb));
    draw_text(4, 10, "CH", 3);
    draw_text(64, 2, num, 6);
    draw_text(4, 48, STATE_TEXT[state], 2);
    esp_err_t err = esp_lcd_panel_draw_bitmap(panel, 0, 0, DISPLAY_WIDTH, DISPLAY_HEIGHT, fb);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "draw failed: %s", esp_err_to_name(err));
    }
}
