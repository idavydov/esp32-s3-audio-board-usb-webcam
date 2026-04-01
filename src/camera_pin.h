#pragma once

#define CAMERA_MODULE_NAME "ESP32-S3-AUDIO-Board"

#define CAMERA_PIN_PWDN  -1
#define CAMERA_PIN_RESET -1

/*
 * EXIO6 controls the camera mux on this board:
 * 1 -> camera XCLK/PCLK stay on GPIO43/GPIO44 and USB remains on GPIO20/GPIO19
 * 0 -> camera moves onto GPIO20/GPIO19 and USB can no longer operate as UVC
 */
#define CAMERA_PIN_VSYNC 21
#define CAMERA_PIN_HREF  1
#define CAMERA_PIN_PCLK  44
#define CAMERA_PIN_XCLK  43

// Camera SCCB shares the board I2C bus on GPIO10/GPIO11.
#define CAMERA_PIN_SIOD  -1
#define CAMERA_PIN_SIOC  -1

#define CAMERA_PIN_D0    2
#define CAMERA_PIN_D1    17
#define CAMERA_PIN_D2    18
#define CAMERA_PIN_D3    39
#define CAMERA_PIN_D4    45
#define CAMERA_PIN_D5    46
#define CAMERA_PIN_D6    47
#define CAMERA_PIN_D7    48
