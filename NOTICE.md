# Third-party notice

This repository is a portable ESP-IDF rework of the OLED-V2.0 4-pin I2C OLED
driver by **江协科技** (jiangxiekeji.com).

## Upstream material

- Upstream project: “0.96寸OLED显示屏驱动程序（4针脚I2C接口）”, V2.0,
  created 2023-10-24, released 2024-10-20.
- The original driver and font/image bitmaps are Copyright (c) 江协科技.
  The upstream files state that they may be viewed, used and modified and
  applied to personal projects, while copyright remains with the original
  author and the work may not be claimed as one's own.
- `components/oled_ssd1306/fonts/oled_font_data.c` contains font/image
  bitmaps copied byte-for-byte from the upstream release, plus Chinese glyph
  indices converted from GB2312 to UTF-8. It is included with attribution.
  The MIT license does not apply to this upstream data; it remains subject to
  the original author's terms. Keep the original copyright notice and do not
  claim the fonts as your own.

## New code

Except for the upstream material identified above, the ESP-IDF component,
examples, host tests, conversion script and documentation in this repository
were written for this port and are released under the MIT License in
`LICENSE`. Where code is derived from the upstream driver, the upstream
attribution and terms continue to apply.
