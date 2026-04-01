#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    ESP32_S3_AUDIO_BOARD_CAMERA_PATH_NATIVE_USB = 0,
    ESP32_S3_AUDIO_BOARD_CAMERA_PATH_USB_PINS,
} esp32_s3_audio_board_camera_path_t;

esp_err_t esp32_s3_audio_board_camera_path_init(esp32_s3_audio_board_camera_path_t path);

#ifdef __cplusplus
}
#endif
