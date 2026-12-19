# 移植指南（PORTING）

本文说明新增一颗芯片、一块板子、一种面板或一种传输方式时需要改哪些地方。
核心原则：**换芯片/换板子只改适配层与板级配置，不改显示核心、不改绘图代码。**

## 1. 分层职责与边界

| 层 | 文件 | 允许依赖 | 禁止事项 |
| --- | --- | --- | --- |
| 显示核心 | `oled_display.c`、`oled_gfx.c`、`oled_text.c`、`oled_font.h` | 标准 C（`stdint/stddef/stdbool/string/math/stdio/stdarg`） | 禁止 STM32/ESP-IDF/FreeRTOS 头文件、芯片型号判断、硬编码 GPIO/地址/分辨率、全局显存、隐藏任务。 |
| 面板协议 | `oled_panel.c`、`oled_ssd1306.c`、`oled_panel.h` | 标准 C + 传输接口 | 同上；不得直接访问 GPIO/I2C 外设；不同面板通过 `oled_panel_ops_t` 实现。 |
| 传输接口 | `oled_transport.h/.c` | 标准 C | 只定义 `send_cmd/send_data/lock/unlock/delay_ms/timeout` 语义，不泄漏芯片类型。 |
| ESP-IDF 适配 | `esp_oled_i2c.c`、`esp_oled.h` | ESP-IDF `driver/i2c_master.h`、FreeRTOS、GPIO、heap | 不得创建隐藏任务/定时器；不得在驱动内硬编码引脚/地址；不自动创建总线（总线由板级层创建并传入）。 |
| 板级配置 | `main/Kconfig.projbuild`、`main/main.c`、`boards/*.h` | 任意 | 只放硬件参数、总线创建、显示任务等应用层内容。 |

## 2. 新增一颗芯片（例如 ESP32-C6 / ESP32-H2 等）

前提：该芯片的 ESP-IDF 版本支持 **新的 `driver/i2c_master.h` API**（ESP-IDF v5.2+；
本工程在 v5.5.6 上验证 ESP32-C3 / ESP32-S3 / ESP32-P4）。旧的 `driver/i2c.h`
（legacy I2C）不被本组件使用。

步骤：

1. 确认本地 IDF 与工具链支持该 target：
   ```powershell
   . $env:IDF_PATH\export.ps1
   idf.py --list-targets
   idf.py set-target <new_target>
   ```
2. 确认 IDF 组件依赖名未变化（`components/oled_ssd1306/CMakeLists.txt`）：
   `REQUIRES esp_driver_i2c esp_driver_gpio`，`PRIV_REQUIRES freertos log heap`。
   如果新芯片的 IDF 把 I2C 放在其他组件中，只需改这一处。
3. 如果该芯片有 LP I2C，**第一版不纳入**；使用普通 HP I2C 端口（`I2C_NUM_0/1`）。
4. 在 `main/Kconfig.projbuild` 中给 `BOARD_OLED_SCL_GPIO` / `BOARD_OLED_SDA_GPIO` 增加该
   target 的默认值（或保持默认 `-1`，要求用户显式配置），或者新增一个板级头文件。
5. 核心层、面板层、传输接口**不需要任何修改**；不要添加 `#ifdef CONFIG_IDF_TARGET_*`
   到 `components/oled_ssd1306/src/oled_*.c` 或 `include/oled_*.h`。
6. 编译验证：
   ```powershell
   $env:IDF_PATH='<idf path>'; $env:IDF_TOOLS_PATH='<tools path>'
   .\tools\idf_build.ps1 -Target <new_target>
   ```
   主机测试仍然应与之前完全一致（核心层与芯片无关）。

## 3. 新增一块板子（例如某个 ESP32-S3 开发板）

1. 复制最接近的模板：`components/oled_ssd1306/boards/board_esp32s3_generic.h`（或 P4/C3 模板）。
2. 按原理图/产品资料填写（每一项都不能凭空猜测）：
   - `BOARD_OLED_I2C_PORT`：使用哪个 I2C 控制器（与总线上其他设备共用时保持一致）。
   - `BOARD_OLED_SCL_GPIO` / `BOARD_OLED_SDA_GPIO`：OLED 实际连接的 GPIO。
   - `BOARD_OLED_I2C_SPEED_HZ`：默认 400000；共享总线时取**最慢设备**允许的速率。
   - `BOARD_OLED_I2C_ADDR_7BIT`：7 位地址（SSD1306 通常 `0x3C`，兼容 `0x3D`）。
     **不要填 `0x78`**（那是 8 位写地址，组件会拒绝）。
   - `BOARD_OLED_WIDTH` / `BOARD_OLED_HEIGHT`：可见像素尺寸（高度必须是 8 的倍数）。
   - `BOARD_OLED_COL_OFFSET`：SSD1306 128×64 为 0；SH1106 等通常为 2。
   - `BOARD_OLED_ROTATION`：0/90/180/270（逻辑旋转，由显示核心完成）。
   - `BOARD_OLED_RESET_GPIO`：4 针模块通常无 RESET，填 `-1`；若板子已连接则填 GPIO。
   - `BOARD_OLED_ENABLE_INTERNAL_PULLUP`：一般保持 0（外部上拉更可靠）。
   - `BOARD_OLED_USE_LOCK`：建议 1（保护窗口+数据等多步事务）。
3. 在板级初始化代码中创建总线并传入句柄（不要把 `i2c_new_master_bus()` 放进 OLED 驱动）：
   ```c
   esp_oled_bus_config_t bus_cfg = {
       .i2c_port = (i2c_port_num_t)BOARD_OLED_I2C_PORT,
       .scl_gpio = BOARD_OLED_SCL_GPIO,
       .sda_gpio = BOARD_OLED_SDA_GPIO,
       .enable_internal_pullup = BOARD_OLED_ENABLE_INTERNAL_PULLUP,
   };
   i2c_master_bus_handle_t bus;
   ESP_ERROR_CHECK(esp_oled_bus_create(&bus_cfg, &bus));

   esp_oled_config_t cfg;
   esp_oled_config_init_defaults(&cfg);
   cfg.bus_handle = bus;
   cfg.i2c_address = BOARD_OLED_I2C_ADDR_7BIT;
   cfg.scl_speed_hz = BOARD_OLED_I2C_SPEED_HZ;
   cfg.width = BOARD_OLED_WIDTH;
   cfg.height = BOARD_OLED_HEIGHT;
   cfg.col_offset = BOARD_OLED_COL_OFFSET;
   cfg.rotation = BOARD_OLED_ROTATION;
   cfg.reset_gpio = BOARD_OLED_RESET_GPIO;
   cfg.use_lock = BOARD_OLED_USE_LOCK;

   esp_oled_handle_t oled;
   ESP_ERROR_CHECK(esp_oled_create(&cfg, &oled));
   ```
   如果总线上还有传感器，把同一个 `bus` 用于传感器初始化即可；OLED 只借用总线，
   `esp_oled_destroy()` 不会删除总线。销毁顺序：先 `esp_oled_destroy(oled)`，
   再销毁其他设备，最后 `esp_oled_bus_destroy(bus)`。
4. 若使用示例工程的 menuconfig 配置，则把同样的值填到 `main/Kconfig.projbuild` 的
   `BOARD_OLED_*` 选项（或在 `main/` 中直接 `#include "board_xxx.h"` 并用其宏）。
5. 上板前可先用 `i2c_master_probe(bus, 0x3C, 100)` 确认地址（不属于驱动必需步骤）。
6. 硬件注意事项：
   - 400 kHz 下建议有外部上拉（例如 4.7k）；内部弱上拉在高速/长线时可能不稳定。
   - 确认模块 VCC 电压（常见 3.3V）与逻辑电平。
   - 若屏幕内容上下/左右颠倒，优先检查 `mirror_x` / `mirror_y`（面板扫描方向）与
     `rotation`（逻辑旋转）的区别，不要改核心代码。

### 3.1 参数推荐值

| 参数 | 推荐值 |
| --- | --- |
| `i2c_port` | `0`（I2C_NUM_0） |
| `scl_gpio` / `sda_gpio` | 按原理图（HW-675：6 / 5）；无通用值 |
| `enable_internal_pullup` | `false`（外部 4.7k 上拉） |
| `i2c_address` | `0x3C`（0x3D 兼容） |
| `scl_speed_hz` | `400000`（共享总线取最慢设备） |
| `timeout_ms` | `1000` ms |
| `panel_type` | `ESP_OLED_PANEL_SSD1306` |
| `width` / `height` | 实际面板（HW-675：72 / 40；0.96"：128 / 64） |
| `col_offset` | HW-675 72×40：28；128×64：0；SH1106：2 |
| `page_offset` | `0` |
| `com_pins` | `0`（自动：高 > 32 用 0x12，否则 0x02） |
| `rotation` | `0`（竖屏 90/270） |
| `contrast` | `0xCF` |
| `mirror_x` / `mirror_y` | `false` / `false` |
| `reset_gpio` / `reset_active_low` | `-1` / `true` |
| `use_lock` | `true` |
| `oled_transport_t.timeout_ms` | `1000` ms |

> 公共头文件、Kconfig 和 `boards/*.h` 中的每个参数都已标注上述推荐值；
> 完整说明见根目录 `README.md` 的“软件参数与推荐值”表。

## 4. 新增一种面板（例如 SH1106）

面板协议层通过 `oled_panel_ops_t`（`include/oled_panel.h`）扩展：

```c
const oled_panel_ops_t my_panel_ops = {
    .name = "SH1106",
    .init = ...,
    .deinit = ...,
    .set_window = ...,
    .write_data = ...,
    .set_contrast = ...,
    .set_display_on = ...,
    .set_invert = ...,
};
```

要点：

- `oled_panel_config_t` 已包含 `col_offset`（SH1106 通常为 2）和 `page_offset`。
- 当前显示核心对 `flush()` 的调用约定是：`set_window(0,0,width,height)` 一次，然后一次
  `write_data()` 发送整块连续显存；`flush_area()` 是 `set_window()` 一次后每页一次
  `write_data()`。SSD1306 在水平寻址模式下地址指针跨事务自动递增。
- SH1106 的寻址与命令集不同（132 列、通常用页寻址），新面板的 ops 可以在 `set_window` /
  `write_data` 中自行拆分事务（例如内部按页发送页地址命令 + 数据），不需要改显示核心；
  如果将来需要更高效的面板专属刷新，可在 `oled_panel_ops_t` 增加可选的 `flush_rect` 回调。
- 面板 init 必须自己完成显存清零和开显示，并通过返回值上报任何 NACK/超时。
- 新面板同样不能包含 STM32/ESP-IDF/FreeRTOS 头文件，不能写死 GPIO。
- 在 `esp_oled_create()` 中按 `config->panel_type` 选择 ops 表（当前只有
  `ESP_OLED_PANEL_SSD1306`，未知类型返回 `ESP_ERR_NOT_SUPPORTED`）。

## 5. 新增一种传输方式（例如 SPI，带 D/C 引脚）

核心层只依赖 `oled_transport_t`，因此新增传输不需要修改显示核心和面板模块：

1. 实现 `oled_transport_ops_t`：
   - `send_cmd(ctx, cmds, len, timeout_ms)`：把 `cmds` 作为命令发送（I2C 下是控制字节 `0x00`；
     SPI 下是 D/C=命令电平 + 数据），失败返回 `oled_err_t`（如 `OLED_ERR_TIMEOUT`/`OLED_ERR_NACK`）。
   - `send_data(ctx, data, len, timeout_ms)`：数据流发送（I2C 下控制字节 `0x40`；SPI 下 D/C=数据）。
   - `lock/unlock`（可选）：保护“设置窗口 + 写数据”多步操作；若传输本身可被多任务共享，
     在此实现带超时的互斥锁。
   - `delay_ms`：使用 RTOS/系统节拍延时，不能是依赖主频的空循环。
   - `timeout_ms`：每次调用都必须有有限超时，禁止无限等待。
2. 用自定义 transport 配置面板并初始化显示：
   ```c
   oled_transport_t tr = { .ops = &my_transport_ops, .ctx = &my_ctx, .timeout_ms = 1000 };
   oled_panel_config_t pc = {0};
   pc.address = 0x3C;      /* 面板配置需要合法 7 位地址；SPI 传输可忽略该字段 */
   pc.width = 128; pc.height = 64; pc.col_offset = 0; pc.contrast = 0xCF;
   pc.timeout_ms = 1000;
   oled_panel_t panel;
   oled_display_t display;
   uint8_t fb[1024];
   oled_panel_configure(&panel, tr, &pc, &oled_ssd1306_ops);
   oled_display_init(&display, &panel, fb, sizeof(fb), OLED_ROTATION_0);
   ```
3. 如果要在 ESP-IDF 中作为组件正式提供，建议新增 `esp_oled_spi.c`/`esp_oled_spi.h`，
   遵循与 `esp_oled_i2c.c` 相同的资源所有权、错误映射和无隐藏任务规则。

## 6. 修改清单（Checklist）

新增芯片：
- [ ] 本地 IDF/工具链支持该 target（`idf.py --list-targets`）。
- [ ] `main/Kconfig.projbuild` 增加/更新该 target 的默认引脚（或保持 `-1` 并写明 TODO）。
- [ ] `components/oled_ssd1306/src/oled_*.c`、`include/oled_*.h` 无任何改动或 `IDF_TARGET` 宏。
- [ ] `.\tools\idf_build.ps1 -Target <target>` 编译通过。
- [ ] 主机测试 `.\host_test\run_host_tests.ps1` 仍全部通过。

新增板子：
- [ ] 复制并填写 `boards/board_<chip>_<board>.h`（引脚、地址、尺寸、偏移、旋转、复位、上拉）。
- [ ] 板级层创建总线并把句柄传给 `esp_oled_create()`；明确总线所有权与销毁顺序。
- [ ] 共享总线时速率按最慢设备设置；确认上拉与电平。
- [ ] 在真实硬件上核对地址（0x3C/0x3D）、分辨率（如 128×64 / 72×40）、方向（`rotation` /
      `mirror_x` / `mirror_y`）、对比度与 RESET 引脚。
- [ ] 检查内存：128×64 帧缓冲 1 KiB + 实例小对象，另外 I2C 驱动和任务栈由应用承担。

新增面板/传输：
- [ ] 只新增/扩展 ops 表或 transport ops，不改显示核心绘图代码。
- [ ] 所有新硬件访问都通过传输接口、返回错误、有限超时、无 ISR 调用。
- [ ] 为新面板/传输补充主机模拟测试（可参考 `host_test/sim_transport.c` 的记录帧方式）。

## 7. 测试与构建命令（本仓库）

主机侧单元测试（不依赖 IDF，自带模拟 transport，验证裁剪、旋转、图元、UTF-8 中文、
数字/printf、SSD1306 命令/数据帧、局部刷新事务数、错误/超时传播、多实例、参数校验）：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\host_test\run_host_tests.ps1
```

ESP-IDF 构建（使用 ESP-IDF v5.5.6 验证；旧版 v5.1.2 没有新的 `i2c_master` API，不适用）：

```powershell
$env:IDF_PATH = '<path-to-esp-idf>'
$env:IDF_TOOLS_PATH = '<path-to-espressif-tools>'
.\tools\idf_build.ps1 -Target esp32c3
.\tools\idf_build.ps1 -Target esp32s3
.\tools\idf_build.ps1 -Target esp32p4
```

也可以手动执行标准命令：

```powershell
. $env:IDF_PATH\export.ps1
idf.py -B build_esp32c3 set-target esp32c3
idf.py -B build_esp32c3 build
```

> 注意：`idf.py set-target` 会更新工程根目录的 `sdkconfig`；切换 target 时请使用不同的
> `-B` 构建目录，并重新运行 `set-target`。`sdkconfig` 与 `build*/` 已被 `.gitignore` 忽略。

## 8. 上板验证建议（基于 ESP32-C3 HW-675）

1. 用 `idf.py -B build_esp32c3 set-target esp32c3` / `build` 构建后烧录；
2. 确认串口日志 `OLED ready: I2C0 SCL=GPIO6 SDA=GPIO5 addr=0x3C 72x40 400000 Hz`；
3. 观察示例画面（文字、中文 `Hello,世界。`、数字、Diode 图像、图元、反显动画）；
4. 若初始化失败，检查日志中的 `OLED create failed: ...` 错误码：
   - `ESP_ERR_INVALID_RESPONSE`：I2C NACK（地址不对、接线/上拉问题、模块未供电）；
   - `ESP_ERR_TIMEOUT`：总线被占用或 SDA/SCL 被拉低；
   - `ESP_ERR_INVALID_ARG`：配置项非法（例如把 8 位地址 0x78 填进了 7 位地址字段）。
5. 目前本仓库**未进行真实上板验证**，上述步骤需要在硬件上执行并确认。
