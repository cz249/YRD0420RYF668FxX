#include "YRD0420RYF668FxX.h"
#include "esp_rom_gpio.h"  // For esp_rom_delay_us

static const char *TAG = "EPAPER_YRD0420";

// 延迟函数
static inline void delay_us(uint32_t us) {
    if (us == 0) return;
    esp_rom_delay_us(us);
}

static inline void delay_ms(uint32_t ms) {
    if (ms == 0) return;
    vTaskDelay(pdMS_TO_TICKS(ms));
}

// SPI IO 初始化 (输出模式)
static void SPI_DATA_IO_Init(void) {
    gpio_set_direction(EPAPER_SDA_GPIO, GPIO_MODE_OUTPUT);
}

// GPIO 电平设置/读取
static inline void epaper_set_level(gpio_num_t pin, int level) {
    gpio_set_level(pin, level);
}

static inline int epaper_get_level(gpio_num_t pin) {
    return gpio_get_level(pin);
}

static inline int epaper_override_pressed(void) {
    return gpio_get_level(EPAPER_OVERRIDE_BTN_GPIO) == 0;  // 低为按下
}

// X/Y 结束计算 (全屏: X 字节=100, Y 行=299)
// 注意：4 色屏是 2bpp，每字节 4 像素，所以 400 像素 = 100 字节/行
static inline uint8_t epaper_x_end_byte(void) {
    // 400 像素 / 4 像素每字节 = 100 字节/行，X end = 99 (0x63)
    return 99;  // 0x63
}

static inline uint16_t epaper_y_end_line(void) {
    return (uint16_t)(EPAPER_HEIGHT - 1U);
}

// FITI/FT 初始化命令序列（按规格: 0x4D, R00, R06, 0x30, R50, R61, 0xAE, 0xB0, 0xBD, 0xBE, 0xE9）
static void epaper_enter_fiti_command(void) {
    // Enter FITI Command
    Epaper_Write_Command(0x4D);
    Epaper_Write_Data(0x78);

    // R00 PSR
    Epaper_Write_Command(0x00);
    Epaper_Write_Data(0x0F);
    Epaper_Write_Data(0x29);

    // R06 BTST (7 bytes)
    Epaper_Write_Command(0x06);
    Epaper_Write_Data(0x0d);
    Epaper_Write_Data(0x12);
    Epaper_Write_Data(0x24);
    Epaper_Write_Data(0x25);
    Epaper_Write_Data(0x12);
    Epaper_Write_Data(0x29);
    Epaper_Write_Data(0x10);

    // 0x30
    Epaper_Write_Command(0x30);
    Epaper_Write_Data(0x08);

    // R50 CDL
    Epaper_Write_Command(0x50);
    Epaper_Write_Data(0x37);

    // R61 TRES (resolution 400x300)
    Epaper_Write_Command(0x61);
    Epaper_Write_Data(0x01);
    Epaper_Write_Data(0x90);
    Epaper_Write_Data(0x01);
    Epaper_Write_Data(0x2C);

    // 0xAE
    Epaper_Write_Command(0xAE);
    Epaper_Write_Data(0xCF);

    // 0xB0
    Epaper_Write_Command(0xB0);
    Epaper_Write_Data(0x13);

    // 0xBD
    Epaper_Write_Command(0xBD);
    Epaper_Write_Data(0x07);

    // 0xBE
    Epaper_Write_Command(0xBE);
    Epaper_Write_Data(0xFE);

    // 0xE9
    Epaper_Write_Command(0xE9);
    Epaper_Write_Data(0x01);
}

// GPIO 初始化 (PDF 页 7-8: BS1=0 for 4-wire SPI, RESE/GDR=1)
void EpaperIO_Init(void) {
    gpio_config_t out_conf = {
        .pin_bit_mask = (1ULL << EPAPER_BS_GPIO) |
                        (1ULL << EPAPER_RES_GPIO) |
                        (1ULL << EPAPER_DC_GPIO) |
                        (1ULL << EPAPER_CS_GPIO) |
                        (1ULL << EPAPER_SCL_GPIO) |
                        (1ULL << EPAPER_SDA_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&out_conf);

    gpio_config_t busy_conf = {
        .pin_bit_mask = (1ULL << EPAPER_BUSY_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&busy_conf);

    gpio_config_t inputs_conf = {
        .pin_bit_mask = (1ULL << EPAPER_GDR_GPIO) | (1ULL << EPAPER_RESE_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&inputs_conf);

    // 忽略 BUSY 的按钮: 输入上拉，按下为低
    gpio_config_t btn_conf = {
        .pin_bit_mask = (1ULL << EPAPER_OVERRIDE_BTN_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&btn_conf);

    // 初始电平 (PDF 页 8: CS=1, DC=0, SCL/SDA=0, RES=1, BS1=0, GDR/RESE=1)
    epaper_set_level(EPAPER_CS_GPIO, 1);
    epaper_set_level(EPAPER_DC_GPIO, 0);
    epaper_set_level(EPAPER_SCL_GPIO, 0);
    epaper_set_level(EPAPER_SDA_GPIO, 0);
    epaper_set_level(EPAPER_RES_GPIO, 1);
    epaper_set_level(EPAPER_BS_GPIO, 0);  // 4-wire SPI

    // 诊断：读取 GDR/BUSY 初始状态
    int gdr_init = epaper_get_level(EPAPER_GDR_GPIO);
    int busy_init = epaper_get_level(EPAPER_BUSY_GPIO);
    ESP_LOGI(TAG, "GPIO initialised: GDR=%d (GPIO%d, input) BUSY=%d (GPIO%d, input pullup)", 
             gdr_init, EPAPER_GDR_GPIO, busy_init, EPAPER_BUSY_GPIO);
    if (gdr_init == 0) {
        ESP_LOGW(TAG, "GDR is LOW at init - normal if EPD not powered yet");
    }
}

// 位 banging SPI 写字节 (PDF 页 11-13: 4-wire SPI, SCL 高/低 5us ~10MHz)
void Epaper_Spi_WriteByte(uint8_t tx_data) {
    SPI_DATA_IO_Init();
    epaper_set_level(EPAPER_SCL_GPIO, 0);
    for (uint8_t bit = 0; bit < 8; ++bit) {
        int level = (tx_data & 0x80) ? 1 : 0;
        epaper_set_level(EPAPER_SDA_GPIO, level);
        epaper_set_level(EPAPER_SCL_GPIO, 1);
        delay_us(5);  // SCL 高
        epaper_set_level(EPAPER_SCL_GPIO, 0);
        tx_data <<= 1;
        delay_us(5);  // SCL 低
    }
}

// 写命令 (DC=0)
void Epaper_Write_Command(uint8_t cmd) {
    epaper_set_level(EPAPER_CS_GPIO, 1);
    epaper_set_level(EPAPER_CS_GPIO, 0);
    epaper_set_level(EPAPER_DC_GPIO, 0);
    delay_us(5);
    Epaper_Spi_WriteByte(cmd);
    delay_us(5);
    epaper_set_level(EPAPER_CS_GPIO, 1);
}

// 写数据 (DC=1)
void Epaper_Write_Data(uint8_t data) {
    epaper_set_level(EPAPER_CS_GPIO, 1);
    epaper_set_level(EPAPER_CS_GPIO, 0);
    epaper_set_level(EPAPER_DC_GPIO, 1);
    delay_us(5);
    Epaper_Spi_WriteByte(data);
    delay_us(5);
    epaper_set_level(EPAPER_CS_GPIO, 1);
}

// BUSY 等待 (PDF 页 8: Low=busy, 超时 30s 安全)
void Epaper_READBUSY(void) {
    const TickType_t start = xTaskGetTickCount();
    const TickType_t timeout_ticks = pdMS_TO_TICKS(30000);  // 30s (PDF 6.2: ~20s full)
    while (epaper_get_level(EPAPER_BUSY_GPIO) == 0) {
        if (epaper_override_pressed()) {
            ESP_LOGW(TAG, "BUSY override button pressed, skipping wait");
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
        if ((xTaskGetTickCount() - start) > timeout_ticks) {
            ESP_LOGW(TAG, "BUSY pin timeout");
            break;
        }
    }
    delay_us(100);
}

// 设置全屏 RAM 窗口 (PDF 页 10: 0x44 X:0x00-0x63 (100 bytes); 0x45 Y:0x0000-0x012B (300 lines))
static void epaper_set_memory_window_full(void) {
    const uint8_t x_end = epaper_x_end_byte();  // 99 (0x63)
    const uint16_t y_end = epaper_y_end_line();  // 299 = 0x012B
    ESP_LOGI(TAG, "Setting RAM window: X=0x00-0x%02X (%u bytes), Y=0x0000-0x%04X (%u lines)", 
             x_end, (unsigned)(x_end + 1), y_end, (unsigned)(y_end + 1));
    Epaper_Write_Command(CMD_SET_RAM_X_WINDOW);
    Epaper_Write_Data(0x00);  // X start
    Epaper_Write_Data(x_end);  // X end (0x63 = 99)
    Epaper_Write_Command(CMD_SET_RAM_Y_WINDOW);
    Epaper_Write_Data(0x00);  // Y start high
    Epaper_Write_Data(0x00);  // Y start low
    Epaper_Write_Data((uint8_t)(y_end >> 8));  // Y end high (0x01)
    Epaper_Write_Data((uint8_t)(y_end & 0xFF));  // Y end low (0x2B)
}

// 重置 RAM 光标 (可选, PDF 未明确, 但标准用于连续写)
static void epaper_reset_cursor(void) {
    Epaper_Write_Command(CMD_SET_RAM_X_COUNTER);
    Epaper_Write_Data(0x00);
    Epaper_Write_Command(CMD_SET_RAM_Y_COUNTER);
    Epaper_Write_Data(0x00);
    Epaper_Write_Data(0x00);
}

// 初始化 (PDF 页 50: Reset → Power On → Soft Start → VCOM → Window → Update Ctrl1)
void Epaper_Initial(void) {
    // 硬件 Reset (PDF 页 8: Active Low, 10ms)
    epaper_set_level(EPAPER_RES_GPIO, 0);
    delay_ms(10);
    epaper_set_level(EPAPER_RES_GPIO, 1);
    delay_ms(10);
    Epaper_READBUSY();  // 初始 BUSY 高

    // Software Reset (可选, 确保状态)
    Epaper_Write_Command(CMD_SWRESET);
    Epaper_READBUSY();

    // FITI/FT 命令序列（规格定义）
    epaper_enter_fiti_command();

    // Power On (PDF 页 9: 启动 Booster/oscillator)
    ESP_LOGI(TAG, "Power On: GDR before=%d BUSY=%d", 
             epaper_get_level(EPAPER_GDR_GPIO), epaper_get_level(EPAPER_BUSY_GPIO));
    Epaper_Write_Command(CMD_POWER_ON);
    Epaper_READBUSY();

    // GDR 检查 (PDF 页 7-8: ~50ms 高, Booster 稳定)
    ESP_LOGI(TAG, "After Power On: GDR=%d BUSY=%d", 
             epaper_get_level(EPAPER_GDR_GPIO), epaper_get_level(EPAPER_BUSY_GPIO));
    const TickType_t gdr_start = xTaskGetTickCount();
    int gdr_count = 0;
    while (epaper_get_level(EPAPER_GDR_GPIO) == 0) {
        vTaskDelay(pdMS_TO_TICKS(10));
        gdr_count++;
        if (gdr_count % 10 == 0) {
            ESP_LOGI(TAG, "Waiting GDR: elapsed=%lu ms, GDR=%d BUSY=%d", 
                     (unsigned long)((xTaskGetTickCount() - gdr_start) * portTICK_PERIOD_MS),
                     epaper_get_level(EPAPER_GDR_GPIO), epaper_get_level(EPAPER_BUSY_GPIO));
        }
        if ((xTaskGetTickCount() - gdr_start) > pdMS_TO_TICKS(100)) {
            ESP_LOGW(TAG, "GDR timeout after %lu ms - GDR=%d (check wiring GPIO%d)", 
                     (unsigned long)((xTaskGetTickCount() - gdr_start) * portTICK_PERIOD_MS),
                     epaper_get_level(EPAPER_GDR_GPIO), EPAPER_GDR_GPIO);
            break;
        }
    }
    if (epaper_get_level(EPAPER_GDR_GPIO)) {
        ESP_LOGI(TAG, "GDR high, Booster ready (waited %lu ms)", 
                 (unsigned long)((xTaskGetTickCount() - gdr_start) * portTICK_PERIOD_MS));
    }

    // VCOM Setting (PDF 页 9: 0x40 neutral AC)
    Epaper_Write_Command(CMD_VCOM_SETTING);
    Epaper_Write_Data(0x40);

    // Data Entry Mode: X+, Y+ (0x03)
    Epaper_Write_Command(CMD_DATA_ENTRY_MODE);
    Epaper_Write_Data(0x03);

    // Set Memory Window (全屏)
    epaper_set_memory_window_full();

    // Reset Cursor
    epaper_reset_cursor();

    // Display Update Control 1 (PDF 页 10: 0x00 full)
    Epaper_Write_Command(CMD_DISPLAY_UPDATE_CONTROL1);
    Epaper_Write_Data(0x00);  // Full update

    ESP_LOGI(TAG, "Epaper initial complete");
}

// 加载图像 (PDF 页 50: Load image data to 0x24 B/W + 0x26 R/Y)
void Epaper_load_E5_image_new(const uint8_t *image_bytes) {
    if (image_bytes == NULL) {
        ESP_LOGW(TAG, "Image buffer is NULL");
        return;
    }
#if EPD_USE_LEGACY_FLOW
    // Legacy: 单通道 DTM1 写 30000 字节 (100 bytes/row × 300 rows)
    // 重新设置窗口和光标，确保地址正确
    epaper_set_memory_window_full();
    epaper_reset_cursor();  // 确保从 (0,0) 开始
    ESP_LOGI(TAG, "Legacy mode: Writing %u bytes (expect 100 bytes/row × 300 rows)", 
             (unsigned)EPAPER_IMAGE_BYTES);
    Epaper_Write_Command(CMD_DATA_START_TRANSMISSION);
    delay_us(5);
    for (size_t i = 0; i < EPAPER_IMAGE_BYTES; ++i) {
        Epaper_Write_Data(image_bytes[i]);
        if ((i & 0x00FFU) == 0U) {
            vTaskDelay(1);
        }
    }
    delay_ms(2);
    ESP_LOGI(TAG, "Legacy data write complete");
    ESP_LOGI(TAG, "Legacy image loaded: 30000 bytes via DTM1");
#else
    epaper_reset_cursor();
    const uint8_t *const bw_plane = image_bytes;  // 前 30KB: B/W
    const uint8_t *const ry_plane = image_bytes + EPAPER_PLANE_BYTES;  // 后 30KB: R/Y

    // Write B/W RAM (PDF 页 4: 2-bit outputs)
    Epaper_Write_Command(CMD_DATA_START_TRANSMISSION1);
    delay_us(5);
    for (size_t i = 0; i < EPAPER_PLANE_BYTES; ++i) {
        Epaper_Write_Data(bw_plane[i]);
        if ((i & 0x00FFU) == 0U) {  // 每 256 字节让出一个 tick，避免喂死 Idle
            vTaskDelay(1);
        }
    }
    delay_ms(2);

    // Write R/Y RAM
    Epaper_Write_Command(CMD_DATA_START_TRANSMISSION2);
    delay_us(5);
    for (size_t i = 0; i < EPAPER_PLANE_BYTES; ++i) {
        Epaper_Write_Data(ry_plane[i]);
        if ((i & 0x00FFU) == 0U) {
            vTaskDelay(1);
        }
    }
    delay_ms(2);

    ESP_LOGI(TAG, "Image loaded: B/W + R/Y planes");
#endif
}

// 填充平面 (用于固色)
static void epaper_fill_planes(uint8_t bw_value, uint8_t ry_value) {
#if EPD_USE_LEGACY_FLOW
    // Legacy: 单通道 DTM1 写入整幅 30000 字节，按调用方传入的模式字节填充
    // 重新设置窗口和光标，确保地址正确
    epaper_set_memory_window_full();
    epaper_reset_cursor();  // 确保从 (0,0) 开始
    uint8_t pattern = (ry_value == 0xFF) ? bw_value : ry_value;
    ESP_LOGI(TAG, "Legacy fill: pattern=0x%02X, %u bytes", pattern, (unsigned)EPAPER_IMAGE_BYTES);
    Epaper_Write_Command(CMD_DATA_START_TRANSMISSION);
    delay_us(5);
    for (size_t i = 0; i < EPAPER_IMAGE_BYTES; ++i) {
        Epaper_Write_Data(pattern);
        if ((i & 0x00FFU) == 0U) {
            vTaskDelay(1);
        }
    }
    delay_ms(2);
#else
    epaper_reset_cursor();
    Epaper_Write_Command(CMD_DATA_START_TRANSMISSION1);
    delay_us(5);
    for (size_t i = 0; i < EPAPER_PLANE_BYTES; ++i) {
        Epaper_Write_Data(bw_value);
        if ((i & 0x00FFU) == 0U) {
            vTaskDelay(1);
        }
    }
    delay_ms(2);
    Epaper_Write_Command(CMD_DATA_START_TRANSMISSION2);
    delay_us(5);
    for (size_t i = 0; i < EPAPER_PLANE_BYTES; ++i) {
        Epaper_Write_Data(ry_value);
        if ((i & 0x00FFU) == 0U) {
            vTaskDelay(1);
        }
    }
    delay_ms(2);
#endif
}

// 更新并深睡 (PDF 页 50: Display refresh → Power Off → Deep Sleep; 移除无效激活)
void Epaper_Update_and_Deepsleep(void) {
#if EPD_USE_LEGACY_FLOW
    // Legacy: 0x12 + 0x00 刷新
    Epaper_Write_Command(CMD_DISPLAY_REFRESH_LEGACY);
    Epaper_Write_Data(0x00);
    ESP_LOGI(TAG, "Legacy refresh triggered");
    Epaper_READBUSY();
#else
    // Display Update Control 2 (PDF 页 10: 0xC7 = LOAD=1 OTP, UDS=1, VCOM=1, RPI/BPI/CPI=1)
    Epaper_Write_Command(CMD_DISPLAY_UPDATE_CONTROL2);
    Epaper_Write_Data(0xC7);
    ESP_LOGI(TAG, "Refresh triggered (OTP LUT), waiting BUSY ~20s...");
    Epaper_READBUSY();  // ~20s full (PDF 6.2)
#endif

    // Power Off
    Epaper_Write_Command(CMD_POWER_OFF);
    Epaper_READBUSY();  // ~10ms

    // Deep Sleep (PDF 页 9: 0xA5, RAM not retain, 0.4uA)
    Epaper_Write_Command(CMD_DEEP_SLEEP);
    Epaper_Write_Data(0xA5);
    delay_ms(200);

    // GDR 应低 (Power Off 后)
    if (epaper_get_level(EPAPER_GDR_GPIO) == 1) {
        ESP_LOGW(TAG, "GDR still high after Power Off");
    }

    ESP_LOGI(TAG, "Update & Deep Sleep complete");
}

// 固色加载
void Epaper_Load_White(void) {
    epaper_fill_planes(EPAPER_PATTERN_BW_WHITE, EPAPER_PATTERN_RY_CLEAR);
}

void Epaper_Load_Black(void) {
    epaper_fill_planes(EPAPER_PATTERN_BW_BLACK, EPAPER_PATTERN_RY_CLEAR);
}

void Epaper_Load_Red(void) {
    epaper_fill_planes(EPAPER_PATTERN_BW_WHITE, EPAPER_PATTERN_RY_RED);
}

void Epaper_Load_Yellow(void) {
    epaper_fill_planes(EPAPER_PATTERN_BW_WHITE, EPAPER_PATTERN_RY_YELLOW);
}

// 显示图像
void Display_image_new(const uint8_t *image_bytes) {
    Epaper_Initial();
    Epaper_load_E5_image_new(image_bytes);
    Epaper_Update_and_Deepsleep();
}

// 固色显示
static void Epaper_Display_Solid(uint8_t bw_value, uint8_t ry_value) {
    Epaper_Initial();
    epaper_fill_planes(bw_value, ry_value);
    Epaper_Update_and_Deepsleep();
}

void Display_black(void) {
    Epaper_Display_Solid(EPAPER_PATTERN_BW_BLACK, EPAPER_PATTERN_RY_CLEAR);
}

void Display_white(void) {
    Epaper_Display_Solid(EPAPER_PATTERN_BW_WHITE, EPAPER_PATTERN_RY_CLEAR);
}

void Display_red(void) {
    Epaper_Display_Solid(EPAPER_PATTERN_BW_WHITE, EPAPER_PATTERN_RY_RED);
}

void Display_yellow(void) {
    Epaper_Display_Solid(EPAPER_PATTERN_BW_WHITE, EPAPER_PATTERN_RY_YELLOW);
}