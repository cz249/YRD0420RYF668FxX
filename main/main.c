#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "YRD0420RYF668FxX.h"  // 您的 EPD 驱动头文件

static const char *TAG = "MAIN_EPD";

void app_main(void) {
    ESP_LOGI(TAG, "Starting YRD0420RYF668Fxx EPD demo");

    // 初始化 GPIO 和 SPI (PDF 页 7-8: 4-wire SPI, BS1=0)
    EpaperIO_Init();
    ESP_LOGI(TAG, "GPIO/SPI initialized");

    // 演示 1: 显示白屏 (PDF 页 5: White L* TYP 63)
    ESP_LOGI(TAG, "Displaying white screen...");
    Display_white();  // Initial + Load White + Update & Deep Sleep
    vTaskDelay(pdMS_TO_TICKS(30000));  // 等待 30s 观察 (~20s 刷新 + 余裕)

    // 演示 2: 显示黑屏
    ESP_LOGI(TAG, "Displaying black screen...");
    Display_black();
    vTaskDelay(pdMS_TO_TICKS(30000));

    // 演示 3: 显示红屏 (PDF 页 5: Red L* MIN 23, a* TYP 40)
    ESP_LOGI(TAG, "Displaying red screen...");
    Display_red();
    vTaskDelay(pdMS_TO_TICKS(30000));

    // 演示 4: 显示黄屏 (PDF 页 5: Yellow L* MIN 54, b* TYP 66)
    ESP_LOGI(TAG, "Displaying yellow screen...");
    Display_yellow();
    vTaskDelay(pdMS_TO_TICKS(30000));

    // 示例: 显示自定义图像 (需准备缓冲)
    // uint8_t image_buffer[EPAPER_PLANE_BYTES * 2];  // 60KB
    // // 填充 image_buffer (e.g., memset 前半白 0xFF, 后半红 0x00)
    // Display_image_new(image_buffer);
    // vTaskDelay(pdMS_TO_TICKS(30000));

    ESP_LOGI(TAG, "EPD demo complete. Entering idle.");
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));  // 空闲循环
    }
}