#ifndef YRD0420RYF668FXX_H
#define YRD0420RYF668FXX_H

#include <stdint.h>
#include <stdbool.h>
#include <esp_err.h>
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

// 屏幕规格 (PDF 页 5: 300(V) x 400(H) 像素; 双平面 1bpp: B/W + R/Y)
#define EPAPER_WIDTH      400
#define EPAPER_HEIGHT     300
#define EPAPER_PLANE_BYTES ((EPAPER_WIDTH / 8) * EPAPER_HEIGHT)  // 400/8*300 = 15000 bytes/plane
#define EPAPER_IMAGE_BYTES (EPAPER_PLANE_BYTES * 2)              // B/W + R/Y = 30000 bytes total

// 颜色图案 (基于 PDF 页 4: 2-bit/pixel; BW: 11=white/00=black; RY: 11=white/00=red/01=yellow)
#define EPAPER_PATTERN_BW_WHITE   0xFF  // 全白 (11)
#define EPAPER_PATTERN_BW_BLACK   0x00  // 全黑 (00)
#define EPAPER_PATTERN_RY_CLEAR   0xFF  // 清空 (白, 11)
#define EPAPER_PATTERN_RY_RED     0x00  // 红 (00)
#define EPAPER_PATTERN_RY_YELLOW  0xAA  // 黄 (01 交替)

// 命令宏 (PDF 页 7-10, 命令表 garbled 但基于标准 JD79668 和上下文)
#define CMD_SWRESET                  0x12  // Software Reset
#define CMD_POWER_ON                 0x04  // Power On
#define CMD_POWER_OFF                0x02  // Power Off
#define CMD_BOOSTER_SOFT_START       0x06  // Soft Start (3 bytes: 0x17 0x17 0x39)
#define CMD_VCOM_SETTING             0x2B  // AC VCOM (1 byte: 0x40)
#define CMD_SET_RAM_X_WINDOW         0x44  // Set RAM X Start/End (2 bytes)
#define CMD_SET_RAM_Y_WINDOW         0x45  // Set RAM Y Start/End (4 bytes)
#define CMD_SET_RAM_X_COUNTER        0x4E  // Set RAM X Address Counter (1 byte, optional)
#define CMD_SET_RAM_Y_COUNTER        0x4F  // Set RAM Y Address Counter (2 bytes, optional)
#define CMD_DATA_START_TRANSMISSION1 0x24  // Write B/W RAM (N bytes)
#define CMD_DATA_START_TRANSMISSION2 0x26  // Write R/Y RAM (N bytes)
#define CMD_MASTER_ACTIVATION        0x20  // Master Activation (trigger display update pipeline)
#define CMD_DATA_ENTRY_MODE          0x11  // Data Entry Mode (0x03: X+, Y+)
#define CMD_DISPLAY_UPDATE_CONTROL1  0x21  // Update Control 1 (1 byte: 0x00 full / 0xC0 partial)
#define CMD_DISPLAY_UPDATE_CONTROL2  0x22  // Update Control 2 (1 byte: 0xC7 OTP LUT + normal)
#define CMD_DEEP_SLEEP               0x07  // Deep Sleep (1 byte: 0xA5)

// 兼容路径：某些官方驱动使用 DTM1(0x10) + 刷新(0x12 0x00)
#define CMD_DATA_START_TRANSMISSION  0x10  // Legacy DTM1
#define CMD_DISPLAY_REFRESH_LEGACY   0x12  // Legacy refresh (often with 0x00)

// 4.2" 四色面板需要双平面写入，默认禁用 Legacy (0x10) 单通道流程
#ifndef EPD_USE_LEGACY_FLOW
#define EPD_USE_LEGACY_FLOW 0
#endif
// 引脚宏 (ESP32S3 实际连线)
#define EPAPER_GDR_GPIO      GPIO_NUM_18  // GDR (Gate Drive Ready, O)
#define EPAPER_RESE_GPIO     GPIO_NUM_17  // RESE (Current Sense, I, Keep Open)
#define EPAPER_BS_GPIO       GPIO_NUM_47  // BS1 (Bus Select, 0 for 4-wire SPI)
#define EPAPER_RES_GPIO      GPIO_NUM_13  // RES# (Reset, Active Low)
#define EPAPER_DC_GPIO       GPIO_NUM_12  // D/C# (Data/Command)
#define EPAPER_CS_GPIO       GPIO_NUM_10  // CS# (Chip Select)
#define EPAPER_SCL_GPIO      GPIO_NUM_9   // SCL (Serial Clock)
#define EPAPER_SDA_GPIO      GPIO_NUM_46  // SDA (Serial Data)
#define EPAPER_BUSY_GPIO     GPIO_NUM_21  // BUSY (Busy State, Input, Low=busy)
#define EPAPER_OVERRIDE_BTN_GPIO GPIO_NUM_0  // 按钮: 按下接地(低)，用于忽略 BUSY

// 函数声明
void EpaperIO_Init(void);
void Epaper_Initial(void);
void Epaper_load_E5_image_new(const uint8_t *image_bytes);  // image_bytes: [BW_plane (30KB) + RY_plane (30KB)]
void Epaper_Update_and_Deepsleep(void);
void Epaper_Load_White(void);
void Epaper_Load_Black(void);
void Epaper_Load_Red(void);
void Epaper_Load_Yellow(void);
void Display_image_new(const uint8_t *image_bytes);
void Display_black(void);
void Display_white(void);
void Display_red(void);
void Display_yellow(void);

// 内部/底层函数 (可选外部调用)
void Epaper_READBUSY(void);
void Epaper_Write_Command(uint8_t cmd);
void Epaper_Write_Data(uint8_t data);

#endif  // YRD0420RYF668FXX_H