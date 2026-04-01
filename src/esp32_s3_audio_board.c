#include "esp32_s3_audio_board.h"

#include <stdbool.h>
#include "driver/i2c_master.h"
#include "esp_check.h"
#include "esp_io_expander_tca95xx_16bit.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "audio_board_cam";

#define AUDIO_BOARD_I2C_PORT     I2C_NUM_0
#define AUDIO_BOARD_I2C_SCL      GPIO_NUM_10
#define AUDIO_BOARD_I2C_SDA      GPIO_NUM_11
#define AUDIO_BOARD_MUX_DELAY_MS 50

static i2c_master_bus_handle_t s_i2c_bus;
static esp_io_expander_handle_t s_io_expander;
static bool s_ready;
static esp32_s3_audio_board_camera_path_t s_path;

static esp_err_t audio_board_i2c_init(void)
{
    if (s_i2c_bus != NULL) {
        return ESP_OK;
    }

    const i2c_master_bus_config_t bus_config = {
        .i2c_port = AUDIO_BOARD_I2C_PORT,
        .sda_io_num = AUDIO_BOARD_I2C_SDA,
        .scl_io_num = AUDIO_BOARD_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
    };

    return i2c_new_master_bus(&bus_config, &s_i2c_bus);
}

static esp_err_t audio_board_io_expander_init(void)
{
    if (s_io_expander != NULL) {
        return ESP_OK;
    }

    ESP_RETURN_ON_ERROR(
        esp_io_expander_new_i2c_tca95xx_16bit(
            s_i2c_bus,
            ESP_IO_EXPANDER_I2C_TCA9555_ADDRESS_000,
            &s_io_expander),
        TAG,
        "create TCA9555 failed");

    return esp_io_expander_set_dir(
        s_io_expander,
        IO_EXPANDER_PIN_NUM_5 | IO_EXPANDER_PIN_NUM_6,
        IO_EXPANDER_OUTPUT);
}

esp_err_t esp32_s3_audio_board_camera_path_init(esp32_s3_audio_board_camera_path_t path)
{
    if (s_ready && s_path == path) {
        return ESP_OK;
    }

    ESP_RETURN_ON_ERROR(audio_board_i2c_init(), TAG, "I2C init failed");
    ESP_RETURN_ON_ERROR(audio_board_io_expander_init(), TAG, "TCA9555 init failed");

    // EXIO6 selects which pins carry the camera clock/data path on this board.
    int exio6_level = (path == ESP32_S3_AUDIO_BOARD_CAMERA_PATH_USB_PINS) ? 0 : 1;
    ESP_RETURN_ON_ERROR(
        esp_io_expander_set_level(s_io_expander, IO_EXPANDER_PIN_NUM_6, exio6_level),
        TAG,
        "set EXIO6 failed");
    vTaskDelay(pdMS_TO_TICKS(AUDIO_BOARD_MUX_DELAY_MS));

    // Power the camera module.
    ESP_RETURN_ON_ERROR(
        esp_io_expander_set_level(s_io_expander, IO_EXPANDER_PIN_NUM_5, 0),
        TAG,
        "set EXIO5 failed");
    vTaskDelay(pdMS_TO_TICKS(AUDIO_BOARD_MUX_DELAY_MS));

    s_ready = true;
    s_path = path;
    ESP_LOGI(TAG,
             "Camera mux set: EXIO6=%s, EXIO5=LOW",
             exio6_level ? "HIGH (native USB kept free)" : "LOW (camera uses USB pins)");
    return ESP_OK;
}
