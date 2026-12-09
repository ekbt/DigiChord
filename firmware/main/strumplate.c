// Strum plate: copper strips read by an MPR121 capacitive touch board over I2C.
// Every time a finger lands on a strip, its pad number goes into strum_queue.
// Needs ESP-IDF v5.2 or newer (driver/i2c_master.h).

#include "strumplate.h"
#include <stdbool.h>
#include "config.h"
#include "driver/i2c_master.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/task.h"

static const char *TAG = "strumplate";

QueueHandle_t strum_queue = NULL;

static i2c_master_bus_handle_t s_bus = NULL;
static i2c_master_dev_handle_t s_mpr121 = NULL;

// MPR121 registers
#define REG_TOUCHSTATUS_L   0x00
#define REG_MHDR            0x2B
#define REG_NHDR            0x2C
#define REG_NCLR            0x2D
#define REG_FDLR            0x2E
#define REG_MHDF            0x2F
#define REG_NHDF            0x30
#define REG_NCLF            0x31
#define REG_FDLF            0x32
#define REG_NHDT            0x33
#define REG_NCLT            0x34
#define REG_FDLT            0x35
#define REG_TOUCHTH_0       0x41
#define REG_RELEASETH_0     0x42
#define REG_DEBOUNCE        0x5B
#define REG_CONFIG1         0x5C
#define REG_CONFIG2         0x5D
#define REG_ECR             0x5E
#define REG_SOFTRESET       0x80

static esp_err_t mpr121_write(uint8_t reg, uint8_t val)
{
    uint8_t buf[2] = {reg, val};
    return i2c_master_transmit(s_mpr121, buf, sizeof(buf), 50);
}

static esp_err_t mpr121_read(uint8_t reg, uint8_t *data, size_t len)
{
    return i2c_master_transmit_receive(s_mpr121, &reg, 1, data, len, 50);
}

static esp_err_t mpr121_setup(void)
{
    ESP_RETURN_ON_ERROR(mpr121_write(REG_SOFTRESET, 0x63), TAG, "no answer from MPR121");
    vTaskDelay(pdMS_TO_TICKS(10));
    ESP_RETURN_ON_ERROR(mpr121_write(REG_ECR, 0x00), TAG, "stop mode failed");

    // After a reset CONFIG2 reads 0x24: quick check that it really is an MPR121
    uint8_t cfg2 = 0;
    ESP_RETURN_ON_ERROR(mpr121_read(REG_CONFIG2, &cfg2, 1), TAG, "read failed");
    if (cfg2 != 0x24) {
        ESP_LOGE(TAG, "unexpected CONFIG2 = 0x%02X (expected 0x24)", cfg2);
        return ESP_FAIL;
    }

    for (int i = 0; i < 12; i++) {
        ESP_RETURN_ON_ERROR(mpr121_write(REG_TOUCHTH_0 + 2 * i, TOUCH_THRESHOLD), TAG, "threshold");
        ESP_RETURN_ON_ERROR(mpr121_write(REG_RELEASETH_0 + 2 * i, RELEASE_THRESHOLD), TAG, "threshold");
    }

    // Baseline filter and timing (standard values from the MPR121 application notes)
    const uint8_t settings[][2] = {
        {REG_MHDR, 0x01}, {REG_NHDR, 0x01}, {REG_NCLR, 0x0E}, {REG_FDLR, 0x00},
        {REG_MHDF, 0x01}, {REG_NHDF, 0x05}, {REG_NCLF, 0x01}, {REG_FDLF, 0x00},
        {REG_NHDT, 0x00}, {REG_NCLT, 0x00}, {REG_FDLT, 0x00},
        {REG_DEBOUNCE, 0x00},
        {REG_CONFIG1, 0x10},   // 16 uA charge current
        {REG_CONFIG2, 0x20},   // 0.5 us charge time, 1 ms sample period
    };
    for (size_t i = 0; i < sizeof(settings) / sizeof(settings[0]); i++) {
        ESP_RETURN_ON_ERROR(mpr121_write(settings[i][0], settings[i][1]), TAG, "config");
    }

    // Run mode: baseline tracking on, electrodes ELE0..ELE(NUM_PADS-1) enabled.
    // It calibrates now, so keep hands off the strips for a second at power-up.
    ESP_RETURN_ON_ERROR(mpr121_write(REG_ECR, 0x80 | NUM_PADS), TAG, "run mode failed");
    return ESP_OK;
}

void strumplate_init(void)
{
    strum_queue = xQueueCreate(32, sizeof(int));

    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = PIN_I2C_SDA,
        .scl_io_num = PIN_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_cfg, &s_bus));

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = MPR121_ADDR,
        .scl_speed_hz = 400000,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(s_bus, &dev_cfg, &s_mpr121));

    if (mpr121_setup() == ESP_OK) {
        ESP_LOGI(TAG, "MPR121 ready, %d pads", NUM_PADS);
    } else {
        ESP_LOGE(TAG, "MPR121 not found. Check 3.3V, GND, SDA->GPIO%d, SCL->GPIO%d, ADD->GND",
                 PIN_I2C_SDA, PIN_I2C_SCL);
    }
}

void strumplate_task(void *arg)
{
    (void)arg;
    uint16_t last_touched = 0;
    uint8_t raw[2];
    TickType_t delay_ticks = pdMS_TO_TICKS(STRUM_POLL_MS);
    if (delay_ticks == 0) delay_ticks = 1;   // always yield, or the watchdog fires

    while (1) {
        if (mpr121_read(REG_TOUCHSTATUS_L, raw, 2) == ESP_OK) {
            uint16_t touched = (uint16_t)(((uint16_t)raw[1] << 8) | raw[0]) & 0x0FFF;
            uint16_t new_touches = touched & (uint16_t)~last_touched;

            for (int pad = 0; pad < NUM_PADS; pad++) {
                if (new_touches & (1u << pad)) {
                    xQueueSendToBack(strum_queue, &pad, 0);
#if LOG_TOUCHES
                    ESP_LOGI(TAG, "pad %d", pad);
#endif
                }
            }
            last_touched = touched;
        }
        vTaskDelay(delay_ticks);
    }
}
