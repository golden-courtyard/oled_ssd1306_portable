cmake_minimum_required(VERSION 3.16)

# ESP-IDF project: OLED SSD1306 reusable component + minimal example.
# Supported targets: esp32s3, esp32c3, esp32p4 (IDF v5.2+, tested with v5.5.6).
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(oled_ssd1306_example)
