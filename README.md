# ESP32-S3-AUDIO-Board USB Webcam

ESP-IDF project for turning the `ESP32-S3-AUDIO-Board` with an `OV5640` camera into a native USB UVC webcam on Ubuntu.

Board reference:

- Waveshare wiki: https://www.waveshare.com/wiki/ESP32-S3-AUDIO-Board

The current firmware uses this pipeline:

- `OV5640` capture in `YUV422`
- software JPEG encoding on the `ESP32-S3`
- `MJPEG` over native USB UVC

Current default stream:

- `640x480`
- `5 fps` target

## Notes

- The current frame rates are conservative bring-up values, not tuned limits. Higher rates may be possible after more testing.
- If the camera is used for a long time, make sure the camera module has some way to dissipate heat. This matters especially for mechanically constrained setups, such as mounting around an empty microSD card slot.

## Requirements

- ESP-IDF `v6.0`
- The user-provided activation script:
  - `source "/home/idavydov/.espressif/tools/activate_idf_v6.0.sh"`

## Build

```bash
set +o noclobber
source "/home/idavydov/.espressif/tools/activate_idf_v6.0.sh"
cd /home/idavydov/arduino/webcam
"$IDF_PYTHON_ENV_PATH/bin/python" "$IDF_PATH/tools/idf.py" build
```

## Flash

```bash
"$IDF_PYTHON_ENV_PATH/bin/python" "$IDF_PATH/tools/idf.py" -p /dev/ttyACM0 flash
```

In the normal case, flashing should work directly over `USB Serial/JTAG`.

If flashing does not start because the board is already running the UVC firmware and does not re-enter download mode cleanly:

1. Press and hold `BOOT`.
2. Connect the board to the computer.
3. Release `BOOT`.
4. Run the flash command.

After boot, the firmware disables `USB Serial/JTAG` and hands the USB port to the UVC device. That means:

- do not expect `idf.py monitor` to stay attached
- the board should re-enumerate as a USB video device

## Ubuntu Test

Watch enumeration:

```bash
dmesg -w
```

List devices:

```bash
lsusb
v4l2-ctl --list-devices
ls /dev/video*
v4l2-ctl --device=/dev/video0 --list-formats-ext
```

Preview:

```bash
mpv av://v4l2:/dev/video0
```

or:

```bash
cheese
```

## Project Layout

- `src/main.c`
  - UVC app entry
  - camera capture
  - software JPEG encode
  - UVC frame callbacks
- `src/esp32_s3_audio_board.c`
  - board mux control through the `TCA9555`
- `bootloader_components/boot_hooks/boot_hooks.c`
  - disables `USB Serial/JTAG` pull-up before app startup so the host sees the webcam
- `sdkconfig.defaults`
  - tracked default firmware configuration
- `src/idf_component.yml`
  - managed ESP-IDF dependencies

## Board Note

For this working configuration, the camera mux stays on:

- `EXIO6 = HIGH`
- `EXIO5 = LOW`

That path was validated with:

- `OV5640` detection
- `QVGA YUV422` frame capture
- software JPEG encode on the `ESP32-S3`

## Reconfigure

If you need to regenerate `sdkconfig` from defaults:

```bash
"$IDF_PYTHON_ENV_PATH/bin/python" "$IDF_PATH/tools/idf.py" reconfigure
```
