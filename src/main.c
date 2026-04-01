/*
 * ESP32-S3-AUDIO-Board USB MJPEG webcam.
 *
 * OV5640 frames are captured in YUV422 at VGA and JPEG-encoded in software
 * on the ESP32-S3 before being streamed through the UVC device.
 */

#include <stdlib.h>
#include "esp_camera.h"
#include "esp_check.h"
#include "esp_log.h"
#include "camera_pin.h"
#include "esp32_s3_audio_board.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "img_converters.h"
#include "uvc_frame_config.h"
#include "usb_device_uvc.h"

static const char *TAG = "usb_webcam";

#define CAMERA_XCLK_FREQ_HZ   20000000
#define CAMERA_PIXEL_FORMAT   PIXFORMAT_YUV422
#define CAMERA_FRAME_SIZE     FRAMESIZE_VGA
#define CAMERA_FB_COUNT       2
#define CAMERA_JPEG_QUALITY   18
#define UVC_TRANSFER_BUF_SIZE (64 * 1024)

typedef struct {
    camera_fb_t *cam_fb;
    uint8_t *jpeg_buf;
    size_t jpeg_len;
    uvc_fb_t uvc_fb;
} fb_t;

static fb_t s_fb;

static esp_err_t camera_init(void)
{
    static bool inited;

    if (inited) {
        return ESP_OK;
    }

    ESP_RETURN_ON_ERROR(
        esp32_s3_audio_board_camera_path_init(ESP32_S3_AUDIO_BOARD_CAMERA_PATH_NATIVE_USB),
        TAG,
        "board camera path init failed");

    const camera_config_t camera_config = {
        .pin_pwdn = CAMERA_PIN_PWDN,
        .pin_reset = CAMERA_PIN_RESET,
        .pin_xclk = CAMERA_PIN_XCLK,
        .pin_sccb_sda = CAMERA_PIN_SIOD,
        .pin_sccb_scl = CAMERA_PIN_SIOC,
        .pin_d7 = CAMERA_PIN_D7,
        .pin_d6 = CAMERA_PIN_D6,
        .pin_d5 = CAMERA_PIN_D5,
        .pin_d4 = CAMERA_PIN_D4,
        .pin_d3 = CAMERA_PIN_D3,
        .pin_d2 = CAMERA_PIN_D2,
        .pin_d1 = CAMERA_PIN_D1,
        .pin_d0 = CAMERA_PIN_D0,
        .pin_vsync = CAMERA_PIN_VSYNC,
        .pin_href = CAMERA_PIN_HREF,
        .pin_pclk = CAMERA_PIN_PCLK,
        .xclk_freq_hz = CAMERA_XCLK_FREQ_HZ,
        .ledc_timer = LEDC_TIMER_0,
        .ledc_channel = LEDC_CHANNEL_0,
        .pixel_format = CAMERA_PIXEL_FORMAT,
        .frame_size = CAMERA_FRAME_SIZE,
        .jpeg_quality = CAMERA_JPEG_QUALITY,
        .fb_count = CAMERA_FB_COUNT,
        .grab_mode = CAMERA_GRAB_WHEN_EMPTY,
        .fb_location = CAMERA_FB_IN_PSRAM,
    };

    ESP_RETURN_ON_ERROR(esp_camera_init(&camera_config), TAG, "esp_camera_init failed");

    sensor_t *sensor = esp_camera_sensor_get();
    ESP_RETURN_ON_FALSE(sensor != NULL, ESP_FAIL, TAG, "camera sensor not found");

    sensor->set_hmirror(sensor, 1);
    sensor->set_vflip(sensor, 1);

    inited = true;
    ESP_LOGI(TAG, "camera ready: board=%s pid=0x%04x", CAMERA_MODULE_NAME, sensor->id.PID);
    return ESP_OK;
}

static void camera_stop_cb(void *cb_ctx)
{
    (void)cb_ctx;
    ESP_LOGI(TAG, "camera stop");
}

static esp_err_t camera_start_cb(uvc_format_t format, int width, int height, int rate, void *cb_ctx)
{
    (void)cb_ctx;
    ESP_LOGI(TAG, "camera start format=%d width=%d height=%d rate=%d", format, width, height, rate);

    ESP_RETURN_ON_FALSE(format == UVC_FORMAT_JPEG, ESP_ERR_NOT_SUPPORTED, TAG, "only MJPEG is supported");
    ESP_RETURN_ON_FALSE(width == UVC_FRAMES_INFO[0][0].width && height == UVC_FRAMES_INFO[0][0].height,
                        ESP_ERR_NOT_SUPPORTED, TAG, "only the configured frame size is supported");

    return camera_init();
}

static uvc_fb_t *camera_fb_get_cb(void *cb_ctx)
{
    (void)cb_ctx;

    s_fb.cam_fb = esp_camera_fb_get();
    if (s_fb.cam_fb == NULL) {
        ESP_LOGE(TAG, "esp_camera_fb_get failed");
        return NULL;
    }

    s_fb.jpeg_buf = NULL;
    s_fb.jpeg_len = 0;
    if (!frame2jpg(s_fb.cam_fb, CAMERA_JPEG_QUALITY, &s_fb.jpeg_buf, &s_fb.jpeg_len)) {
        ESP_LOGE(TAG, "frame2jpg failed");
        esp_camera_fb_return(s_fb.cam_fb);
        s_fb.cam_fb = NULL;
        return NULL;
    }

    if (s_fb.jpeg_len > UVC_TRANSFER_BUF_SIZE) {
        ESP_LOGE(TAG, "JPEG frame %u exceeds UVC buffer %u", (unsigned)s_fb.jpeg_len, UVC_TRANSFER_BUF_SIZE);
        free(s_fb.jpeg_buf);
        s_fb.jpeg_buf = NULL;
        esp_camera_fb_return(s_fb.cam_fb);
        s_fb.cam_fb = NULL;
        return NULL;
    }

    s_fb.uvc_fb.buf = s_fb.jpeg_buf;
    s_fb.uvc_fb.len = s_fb.jpeg_len;
    s_fb.uvc_fb.width = s_fb.cam_fb->width;
    s_fb.uvc_fb.height = s_fb.cam_fb->height;
    s_fb.uvc_fb.format = UVC_FORMAT_JPEG;
    s_fb.uvc_fb.timestamp = s_fb.cam_fb->timestamp;
    return &s_fb.uvc_fb;
}

static void camera_fb_return_cb(uvc_fb_t *fb, void *cb_ctx)
{
    (void)cb_ctx;
    if (fb != &s_fb.uvc_fb) {
        return;
    }

    free(s_fb.jpeg_buf);
    s_fb.jpeg_buf = NULL;
    s_fb.jpeg_len = 0;

    if (s_fb.cam_fb != NULL) {
        esp_camera_fb_return(s_fb.cam_fb);
        s_fb.cam_fb = NULL;
    }
}

void app_main(void)
{
    uint8_t *uvc_buffer = malloc(UVC_TRANSFER_BUF_SIZE);
    ESP_RETURN_VOID_ON_FALSE(uvc_buffer != NULL, TAG, "malloc uvc transfer buffer failed");

    uvc_device_config_t config = {
        .uvc_buffer = uvc_buffer,
        .uvc_buffer_size = UVC_TRANSFER_BUF_SIZE,
        .start_cb = camera_start_cb,
        .fb_get_cb = camera_fb_get_cb,
        .fb_return_cb = camera_fb_return_cb,
        .stop_cb = camera_stop_cb,
    };

    ESP_LOGI(TAG, "format list");
    ESP_LOGI(TAG, "\tMJPEG %dx%d @%dfps", UVC_FRAMES_INFO[0][0].width, UVC_FRAMES_INFO[0][0].height, UVC_FRAMES_INFO[0][0].rate);

    ESP_ERROR_CHECK(uvc_device_config(0, &config));
    ESP_ERROR_CHECK(uvc_device_init());

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
