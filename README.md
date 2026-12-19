# ESP-IDF SSD1306 OLED 组件（ESP32-S3 / ESP32-C3 / ESP32-P4）

将江协科技（jiangxiekeji.com）0.96 寸 OLED-V2.0（STM32F10x + 软件 I2C + GB2312 字库）重构为可复用的 ESP-IDF 组件。
显示核心与芯片无关，**换芯片只改板级配置，不改绘图代码**。

> 上游工程：**江协科技 OLED-V2.0**（4 针脚 I2C、GB2312 字库、STM32F10x 示例）。
> 原始资料与版权归 **江协科技** 所有（jiangxiekeji.com；程序创建 2023.10.24，V2.0 发布于
> 2024.10.20）。本仓库保留了原文件中的版权/作者声明；字库数据仅做 GB2312 → UTF-8 的索引转换，
> 字模位图逐字节保持不变。具体许可见 [LICENSE](LICENSE) 和 [NOTICE.md](NOTICE.md)。

## 快速开始

1. 安装 ESP-IDF v5.2+（建议使用支持 ESP32-P4 的 5.x 版本；本仓库使用 v5.5.6 验证）。
2. 在工程根目录选择目标并配置板级参数：

   ```powershell
   idf.py set-target esp32s3
   idf.py menuconfig
   ```

   进入 **OLED Board Configuration**，填写 I2C 控制器、SCL/SDA、7 位地址、面板尺寸与列偏移。
   ESP32-C3 的示例默认值是 HW-675（SCL=GPIO6、SDA=GPIO5、72×40、`col_offset=28`）；
   其他板子必须按原理图修改，S3/P4 的引脚默认 `-1`（未配置，初始化会返回参数错误）。
3. 构建、烧录并查看日志：

   ```powershell
   idf.py build flash monitor
   ```

4. 组件位于 `components/oled_ssd1306/`，可将该目录作为本地组件复用到自己的工程。
   接线与 API 见下文，新增芯片/板子/面板的步骤见 [docs/PORTING.md](docs/PORTING.md)。

## 1. 特性概览

- 面板：SSD1306（4 针 I2C）；通用默认 128×64，HW-675 的 0.42 寸面板为 **72×40 + 列偏移 28**（可见区映射到控制器 RAM 列 28..99，Kconfig 中 ESP32-C3 默认）；7 位地址默认 `0x3C`，兼容 `0x3D`
  （原 STM32 代码中的 `0x78` 是 8 位写地址，本项目会明确拒绝）。
- 显示核心：1 bpp 页式显存（`fb[page * stride + x]`，bit0 在上）、裁剪、0/90/180/270 旋转、
  ASCII 6×8 / 8×16、UTF-8 中文 16×16、清屏/区域清除、反显/区域反显、画点、线、矩形、三角形、
  圆、椭圆、圆弧、图像、无符号/有符号/十六进制/二进制/浮点数字、`printf` 格式化输出。
- 面板层：SSD1306 初始化、水平地址窗口寻址（`0x21/0x22`）、对比度、显示开关、反色；
  通过 `oled_panel_ops_t` 为 SH1106 等面板预留扩展接口（v1 未实现）。
- 传输层：发送命令、发送数据、可选锁、延时、超时；核心层只使用标准 C，不含 STM32/ESP-IDF/FreeRTOS 头文件。
- ESP-IDF 适配层：使用新的 `driver/i2c_master.h`（`i2c_new_master_bus`、`i2c_master_bus_add_device`、
  `i2c_master_multi_buffer_transmit`），**不使用** 旧 `i2c.h`、GPIO 位模拟 I2C 或 Arduino Wire。
- 刷新策略：整屏刷新 = **2 次 I2C 事务**（1 次窗口命令 + 1 次连续 1024 字节数据），
  原 STM32 实现为 32 次起停；局部刷新 = 1 次窗口命令 + 每个覆盖页 1 次数据事务（最多 8+1 次）。
- 对象化 API：帧缓冲保存在调用方/实例上下文中，无全局大数组；支持多个 OLED 实例；
  初始化阶段分配资源，绘制/刷新热路径不 malloc/free。
- 错误传播：初始化、刷新、面板操作均返回 `oled_err_t`/`esp_err_t`，支持 NACK、超时、锁超时等；
  所有等待都有超时，无无限等待；延时使用 ESP-IDF/FreeRTOS 的 `vTaskDelay`（适配层提供），
  核心层通过传输接口延时钩子调用，不再使用依赖主频的空循环。
- 驱动组件内部**不创建隐藏任务或定时器**；示例的显示任务位于 `main/main.c`（example 层）。

## 2. 目录结构

```
.
├── CMakeLists.txt                        顶层 ESP-IDF 工程
├── main/                                 最小示例 / ESP32-C3 HW-675 测试应用
│   ├── CMakeLists.txt
│   ├── Kconfig.projbuild                 板级参数（menuconfig）
│   └── main.c
├── components/oled_ssd1306/              可独立复用的组件
│   ├── CMakeLists.txt
│   ├── include/
│   │   ├── oled_err.h                    错误码（纯 C）
│   │   ├── oled_transport.h              传输接口（send_cmd/send_data/lock/unlock/delay/timeout）
│   │   ├── oled_panel.h                  面板协议接口与 SSD1306 ops 声明
│   │   ├── oled_font.h                   字库/图像数据声明
│   │   ├── oled_display.h                显示核心公共 API
│   │   └── esp_oled.h                    ESP-IDF 适配层公共 API
│   ├── src/
│   │   ├── oled_transport.c              传输接口封装
│   │   ├── oled_panel.c                  面板对象包装
│   │   ├── oled_ssd1306.c                SSD1306 命令/寻址/初始化实现
│   │   ├── oled_display.c                显存、裁剪、旋转、刷新、控制
│   │   ├── oled_gfx.c                    图元与图像绘制
│   │   ├── oled_text.c                   UTF-8 文本、数字、printf
│   │   ├── oled_internal.h               核心内部辅助函数
│   │   └── esp_oled_i2c.c                ESP-IDF i2c_master 适配、实例生命周期、可选 RESET
│   ├── fonts/oled_font_data.c            由脚本生成的 UTF-8 字库（const，位于 flash）
│   └── boards/
│       ├── board_esp32c3_hw675.h         HW-675 (ESP32-C3) 板级配置模板
│       ├── board_esp32s3_generic.h       ESP32-S3 通用模板（TODO 引脚）
│       └── board_esp32p4_generic.h       ESP32-P4 通用模板（TODO 引脚，HP I2C）
├── tools/
│   ├── convert_fonts.py                  可重复的 GB2312→UTF-8 字库转换与校验脚本
│   └── idf_build.ps1                     本地 ESP-IDF 构建辅助脚本
├── host_test/                            主机侧单元测试（模拟传输）
│   ├── sim_transport.h/.c
│   ├── test_oled.c
│   └── run_host_tests.ps1
├── docs/PORTING.md                       新增芯片/板子/面板/传输的移植指南
└── README.md
```

## 3. 分层结构

```
+--------------------------------------------------------------+
| 应用 / 示例 (main.c)：显示任务、界面逻辑                      |
+--------------------------------------------------------------+
| 显示核心 oled_display.c / oled_gfx.c / oled_text.c           |
|   显存(调用方提供) 裁剪 旋转 字体 图元 文本 刷新编排          |
|   纯 C，无 STM32 / ESP-IDF / FreeRTOS 头文件                 |
+--------------------------------------------------------------+
| 面板协议 oled_panel.c / oled_ssd1306.c                       |
|   SSD1306 初始化序列、0x21/0x22 窗口、对比度、开关、反色      |
|   纯 C，通过 oled_panel_ops_t 可扩展 SH1106                   |
+--------------------------------------------------------------+
| 传输接口 oled_transport.h/.c                                  |
|   send_cmd / send_data / lock / unlock / delay_ms / timeout   |
+--------------------------------------------------------------+
| ESP-IDF 适配层 esp_oled_i2c.c (i2c_master 新 API) + 板级层    |
|   总线创建/句柄传入、7 位地址、设备添加/移除、可选 RESET 引脚 |
|   可选递归互斥锁、超时、错误映射                              |
+--------------------------------------------------------------+
```

核心层/面板层没有任何芯片判断宏，也没有 `PB8/PB9`、`0x78`、`128×64`、`SSD1306` 等硬编码：
`128×64` 只是面板配置中的默认值，可在 `oled_panel_config_t` / `esp_oled_config_t` / Kconfig / 板级头文件中修改。

## 4. 接线与板级配置

### 4.1 4 针 I2C OLED 接线

| OLED 模块引脚 | 连接到 |
| --- | --- |
| GND | GND |
| VCC | 3.3V（按模块规格，常见 3.3V） |
| SCL | 板级配置的 SCL GPIO（见下） |
| SDA | 板级配置的 SDA GPIO（见下） |

4 针模块通常没有 RESET 引脚；若板子把 RESET 接到了 GPIO，可在配置中设置 `reset_gpio`
（默认 `-1` 表示不使用）。SCL/SDA 为开漏总线，模块一般自带上拉；若共用总线或高速率，
建议确认外部 4.7k 上拉，`enable_internal_pullup` 仅作弱上拉备用。

### 4.2 已确认 / 待确认的板级参数

| 目标板 | I2C 端口 | SCL | SDA | 速率 | 7 位地址 | 面板 | 依据与状态 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| ESP32-C3 **HW-675**（0.42" OLED 开发板） | 0 | GPIO6 | GPIO5 | 400 kHz | `0x3C`（TODO） | **72×40，col_offset=28** | **仅引脚配置**取自实例工程 `HW-675 参考资料V0.0.1\HW-675 WIFI_AP+OLED+连接闪灯\HW_675_WIFI_AP_OLED1\HW_675_WIFI_AP_OLED1.ino`：`U8G2_SSD1306_128X64_NONAME_F_SW_I2C u8g2(U8G2_R0,6,5,U8X8_PIN_NONE);`，注释 `scl-->gpio6  sda-->gpio5`，即 SCL=GPIO6、SDA=GPIO5、RESET 未使用。0.42" SSD1306 面板为 **72 列 × 40 行**（5 页、360 B 显存），可见区映射到控制器 RAM 列 28..99（`col_offset=28`）；若按 80 列/偏移 0 配置，只写 RAM 0..79，可见区右侧会正好剩 20 列未初始化，可据此核对 `col_offset`。地址、上拉等仍需确认（TODO）。 |
| ESP32-S3 通用 | TODO | TODO (`-1`) | TODO (`-1`) | 400 kHz | `0x3C` | 128×64 | 仓库中无具体 S3 板资料，全部引脚留空待填。 |
| ESP32-P4 通用 | 0（HP I2C） | TODO (`-1`) | TODO (`-1`) | 400 kHz | `0x3C` | 128×64 | 仓库中无具体 P4 板资料；v1 不使用 P4 LP I2C。 |

> 注意：HW-675 的 OLED 引脚配置只参考上述实例工程，未参考/移植其中的其他内容。
> 实际面板为 72×40（`width=72, height=40`，高度 40 是 8 的倍数，共 5 页），且可见列从控制器
> RAM 第 28 列开始，必须设置 `col_offset=28`（窗口命令为 `0x21 0x1C 0x63`，即 RAM 列 28..99）。
> 如果屏幕物理上是竖放 40 宽 × 72 高，请保持 `width=72, height=40`，把 `rotation` 设为 90 或 270，
> 逻辑坐标即变为 40×72。

### 4.3 配置方式

所有硬件参数都在对象配置里，驱动内部不写死：

- `esp_oled_bus_config_t`：`i2c_port`、`scl_gpio`、`sda_gpio`、`enable_internal_pullup`。
- `esp_oled_config_t`：`bus_handle`、`i2c_address`（7 位）、`scl_speed_hz`、`timeout_ms`、
  `panel_type`、`width`、`height`、`col_offset`、`page_offset`、`com_pins`、`rotation`、
  `contrast`、`mirror_x`、`mirror_y`、`reset_gpio`、`reset_active_low`、`use_lock`。
  可用 `esp_oled_config_init_defaults()` 填入默认值（0x3C、400 kHz、1000 ms、128×64、0xCF、
  无 RESET、启用递归锁）；ESP32-C3 示例的 Kconfig 默认尺寸为 HW-675 的 72×40、`col_offset=28`。
- 示例工程用 `main/Kconfig.projbuild`（`idf.py menuconfig` → *OLED Board Configuration*）管理，
  其中 ESP32-C3 默认 `SCL=6, SDA=5`，S3/P4 默认 `-1`（未配置时运行会打印明确错误并退出初始化）。
- 组件 `boards/` 下提供三份板级头文件模板，把宏值复制到自己的 `app_config.h` 或直接用于构造
  `esp_oled_bus_config_t` / `esp_oled_config_t` 即可。

#### 软件参数与推荐值

公共头文件（`esp_oled.h` / `oled_panel.h` / `oled_transport.h`）、`main/Kconfig.projbuild` 和
`boards/*.h` 中已逐项标注下列推荐值；`esp_oled_config_init_defaults()` 也按推荐值初始化：

| 参数 | 推荐值 | 说明 / 允许范围 |
| --- | --- | --- |
| `i2c_port` | `0`（`I2C_NUM_0`） | 使用 HP I2C；P4 第一版不用 LP I2C。 |
| `scl_gpio` / `sda_gpio` | 按板子原理图（HW-675：6 / 5） | 无通用推荐值，必须按实际接线填写；`-1` 表示未配置。 |
| `enable_internal_pullup` | `false`（0） | 400 kHz 建议外部 4.7k 上拉；内部弱上拉仅应急。 |
| `i2c_address` | `0x3C` | 7 位地址，0x08..0x77；0x3D 兼容；拒绝 0x78（8 位写地址）。 |
| `scl_speed_hz` | `400000`（400 kHz） | 可配 10 kHz–1 MHz，不自动升频；共享总线取最慢设备速率。 |
| `timeout_ms` | `1000` ms | 单次事务/锁等待超时，必须有限；0 回退到 1000 ms。 |
| `panel_type` | `ESP_OLED_PANEL_SSD1306` | v1 仅支持 SSD1306。 |
| `width` / `height` | HW-675：`72` / `40`；通用 0.96"：`128` / `64` | 宽 1..128；高 8..64 且为 8 的倍数。 |
| `col_offset` | HW-675 72×40：`28`；128×64：`0`；SH1106：`2` | 可见玻璃在控制器 RAM 中的起始列；范围 0..48。 |
| `page_offset` | `0` | 页偏移，通常 0。 |
| `com_pins` | `0`（自动） | 0 = 自动（高 > 32 时 `0x12`，否则 `0x02`）；也可显式 0x12/0x02。 |
| `rotation` | `0`（0°） | 0/90/180/270；竖屏可用 90/270。 |
| `contrast` | `0xCF` | 0x00..0xFF；0 在 C API 中回退到 0xCF。 |
| `mirror_x` / `mirror_y` | `false` / `false` | 面板级镜像（A1/C8 正常）；优先用 `rotation` 调方向。 |
| `reset_gpio` | `-1`（未使用） | 4 针模块无 RESET；若已接 GPIO 则填对应编号（复位脉冲 10 ms）。 |
| `reset_active_low` | `true` | 常见低有效复位。 |
| `use_lock` | `true` | 递归互斥锁保护“设置窗口 + 写数据”；锁超时用 `timeout_ms`。 |
| `oled_transport_t.timeout_ms` | `1000` ms | 自定义 transport 时同样推荐 1000 ms。 |
| 内部宏 | `OLED_DEFAULT_TIMEOUT_MS=1000`、`OLED_PANEL_DEFAULT_I2C_ADDRESS=0x3C`、`OLED_PANEL_DEFAULT_CONTRAST=0xCF`、`OLED_PANEL_DEFAULT_COM_PINS=0` | 公共头文件中的推荐默认值；`ESP_OLED_RECOMMENDED_*` 为对应别名。 |

**I2C 速率**：默认/推荐 400 kHz，可配置（Kconfig 范围 10 kHz–1 MHz，驱动不自动升频）。
SSD1306 规格书支持 400 kHz（部分模组可到 1 MHz，但本工程不擅自提升）；共用总线时请按总线上
**最慢设备**设置速率，并满足所有设备的时序要求。

### 4.4 总线所有权与释放规则

- OLED 驱动**不会**自行初始化 I2C 总线。必须由板级层先创建总线（例如 `esp_oled_bus_create()`，
  或你自己的传感器初始化代码中调用 `i2c_new_master_bus()`），再把 `bus_handle` 传给
  `esp_oled_create()`，这样 OLED 可与传感器等设备共用同一条总线。
- `esp_oled_bus_create()` 是对 `i2c_new_master_bus()` 的显式便利封装：端口已被占用时返回错误
  （不会隐式重复创建）；调用者拥有总线，必须在所有设备（包括 OLED 句柄）都移除后调用
  `esp_oled_bus_destroy()`。
- `esp_oled_create()` 只借用 `bus_handle` 并添加一个 I2C 设备；`esp_oled_destroy()` 会发送关显示
  命令、调用 `i2c_master_bus_rm_device()` 移除该设备并释放帧缓冲/互斥锁/句柄，**不会删除总线**。
- 同一总线上可创建多个设备/多个 OLED 实例（各实例有独立帧缓冲和面板对象；组件无全局状态）。

## 5. 示例用法

```c
#include "esp_oled.h"
#include "oled_display.h"
#include "oled_font.h"

void oled_board_init(void)
{
    esp_oled_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,        /* 可配置；P4 不使用 LP I2C */
        .scl_gpio = 6,                /* TODO: 按板子修改；HW-675 = GPIO6 */
        .sda_gpio = 5,                /* TODO: 按板子修改；HW-675 = GPIO5 */
        .enable_internal_pullup = false,
    };
    i2c_master_bus_handle_t bus = NULL;
    ESP_ERROR_CHECK(esp_oled_bus_create(&bus_cfg, &bus));

    esp_oled_config_t cfg;
    esp_oled_config_init_defaults(&cfg);
    cfg.bus_handle = bus;             /* 借用，OLED 不会释放它 */
    cfg.i2c_address = 0x3C;           /* 7 位地址，不是 0x78 */
    cfg.scl_speed_hz = 400000;
    cfg.width = 72;                   /* HW-675 实屏 72x40；0.96" 128x64 则填 128/64 */
    cfg.height = 40;
    cfg.col_offset = 28;              /* 72x40 面板可见区从 RAM 列 28 开始 */
    cfg.rotation = 0;                 /* 0/90/180/270 */
    cfg.reset_gpio = -1;              /* 4 针模块无 RESET；需要时填 GPIO */
    cfg.use_lock = true;              /* 多步事务保护（递归锁） */

    esp_oled_handle_t oled = NULL;
    ESP_ERROR_CHECK(esp_oled_create(&cfg, &oled));
    oled_display_t *d = esp_oled_display(oled);

    /* 绘图只改显存，不访问 I2C；flush 才发送 */
    oled_display_clear(d);
    oled_display_draw_text(d, 0, 0, "Hello,世界。", OLED_FONT_8X16);
    oled_display_draw_rectangle(d, 0, 20, 40, 20, OLED_UNFILLED);
    ESP_ERROR_CHECK(esp_oled_err_to_esp(oled_display_flush(d)));

    /* 局部刷新（矩形区域会按页对齐） */
    oled_display_draw_text(d, 48, 24, "OK", OLED_FONT_8X16);
    oled_display_flush_area(d, 48, 24, 16, 16);

    /* 退出时：先销毁 OLED（移除设备），再销毁总线 */
    esp_oled_destroy(oled);
    esp_oled_bus_destroy(bus);
}
```

面板控制（可选）：

```c
oled_display_set_contrast(d, 0x7F);      /* 0x81 + value */
oled_display_set_display_on(d, false);   /* 0xAE，false 熄屏 */
oled_display_set_inverted(d, true);      /* 0xA7 硬件反色；false 为 0xA6 */
oled_display_invert(d);                  /* 显存逐位取反（对应原 OLED_Reverse） */
oled_display_invert_area(d, 0, 0, 128, 16);
```

示例工程 `main/main.c` 复刻了原 STM32 `main.c` 的全部演示内容（字符、中英文、数字、浮点、
图像、点/线/矩形/三角形/圆/椭圆/圆弧、区域反显/全屏反显），并运行在示例层的
`oled_demo_task` 任务中（栈 4096 字节，优先级 5），组件内部不创建任何任务/定时器。
启动后日志会打印实际使用的 I2C 端口、GPIO、地址、分辨率和速率，便于核对板级配置。

## 6. 内存使用

| 项目 | 大小 | 说明 |
| --- | --- | --- |
| 帧缓冲 | `width × height / 8` 字节（128×64 = **1024 B**；HW-675 72×40 = **360 B**） | `esp_oled_create()` 用 `heap_caps_malloc` 分配一次；核心层由调用方传入（主机测试用静态数组）。 |
| 实例结构体 | 约百余字节 | 包含 `oled_display_t`、`oled_panel_t`、I2C 句柄、可选互斥锁句柄等，随 `esp_oled_create()` 分配。 |
| 可选递归互斥锁 | `sizeof(StaticSemaphore)`/堆块（很小） | `use_lock=true` 时创建一次；`use_lock=false` 不分配。 |
| 字库/图像 | ASCII 8×16：1520 B；ASCII 6×8：570 B；中文 6 字 + 兜底：约 259 B；Diode：32 B | 全部 `const`，位于 flash（`.rodata`），不拷贝到 RAM。 |
| I2C 驱动内部对象 | 由 ESP-IDF `i2c_master` 分配 | 包含总线、设备与命令缓冲；不属于本组件管理。 |
| `oled_display_printf` 栈缓冲 | 192 B | 仅调用 `printf` 时占用任务栈，`vsnprintf` 截断保护。 |

- **绘制/刷新热路径不进行任何 malloc/free**：显存、面板对象、I2C 设备、互斥锁都在
  `esp_oled_create()` 中一次性准备；`oled_display_flush()` / `flush_area()` 只读取显存并调用
  `i2c_master_multi_buffer_transmit()`（零拷贝发送 0x40 控制字节 + 数据）。
- 帧缓冲不放在任务栈上，也不是全局大数组；每个实例独立（可创建多个实例，各自 1 KB 显存）。
- 32 位平台额外 RAM：128×64 实例约 1 KB，HW-675 72×40 实例约 360 B（不含 I2C 驱动与任务栈）。

## 7. 刷新策略（与旧实现的差异）

原 STM32 实现：`OLED_Update()` 对 8 页逐页执行 `SetCursor`（3 条命令事务） + `WriteData`
（1 条数据事务）= **32 次 I2C 起停**。

新实现（SSD1306 水平寻址模式，初始化时发送 `0x20 0x00`）：

- **整屏刷新 `oled_display_flush()`**：
  1. 1 次命令事务：`[0x21, 0x00, width-1+col_offset, 0x22, page_offset, page_offset+pages-1]`；
  2. 1 次数据事务：`0x40` 控制字节 + 连续的 `pages × width` 显存字节（128×64 为 1024 B；72×40 为 360 B）。
  合计 **2 次事务**（另加可选互斥锁一次加/解锁），远低于原来的 32 次。
- **局部刷新 `oled_display_flush_area(x, y, w, h)`**：
  1. 按旋转映射到物理坐标、裁剪、按 8 像素页边界对齐后，1 次命令事务设置窗口；
  2. 每个覆盖到的页发送 1 次数据事务（页数据连续）；最多 8 页，即最多 9 次事务。
  同一页内超出矩形高度的数据会一起更新（与原始实现说明一致）。
- 面板初始化也合并为 1 次命令事务（约 24 字节配置）+ 1 次窗口命令 + 每页 1 次清显存数据
  + 1 次开显示命令；整个初始化在传输锁内完成。
- 自动脏区跟踪未在第一版实现（可选增强）；调用方可以按需调用 `flush_area` 减少流量。
- 数据事务的 `[0x40] + payload` 以及命令事务的 `[0x00] + payload` 均通过
  `i2c_master_multi_buffer_transmit()` 在**一次** I2C 事务内完成，无额外拷贝缓冲区。

## 8. 线程安全边界

- **I2C 单次事务**：由 ESP-IDF `i2c_master` 驱动内部总线互斥锁保护，多任务/多设备并发调用
  单次 transaction 是安全的。
- **多步操作**：`set window + write data`、初始化序列等由本组件的传输锁保护（`use_lock=true`
  时为递归互斥锁，`lock/unlock` 在 `oled_display_init`、`flush`、`flush_area`、`deinit` 中成对调用）。
  锁等待有超时（`timeout_ms`），超时返回 `OLED_ERR_LOCK`。
- **显存访问不安全**：所有 `oled_display_draw_*` / `clear` / `invert` 直接读写帧缓冲，**不加锁**。
  必须保证同一块显存同一时间只有一个任务访问：推荐只由一个显示任务负责绘制 + 刷新；
  或者由调用方用外部互斥锁把一段“绘制 + flush”整体串行化。
- **不要在中断（ISR）中调用**任何 I2C、刷新或面板操作接口（ESP-IDF I2C 驱动与 FreeRTOS
  互斥锁均不支持 ISR 上下文）。也不要从 ISR 调用绘图函数同时另一个任务在刷新显存。
- 多个 OLED 实例（同一总线或不同总线）：每个实例有独立显存对象和独立递归锁；
  总线级并发由 I2C 驱动保证。若需要跨设备的“多步序列”原子性，请在应用层或共享 transport
  层使用你自己的总线互斥锁（核心 API 支持传入自定义 `oled_transport_t`）。
- 组件内部不创建任务/定时器，也不会在后台访问显存或 I2C。

## 9. 错误处理与超时

核心层错误码（`oled_err.h`）：`OLED_OK`、`OLED_ERR_INVALID_ARG`、`OLED_ERR_INVALID_STATE`、
`OLED_ERR_TIMEOUT`、`OLED_ERR_NACK`、`OLED_ERR_IO`、`OLED_ERR_LOCK`、`OLED_ERR_NO_MEM`、
`OLED_ERR_UNSUPPORTED`、`OLED_ERR_BUFFER_TOO_SMALL`。`oled_err_to_name()` 提供可读名称。

ESP-IDF 映射（`esp_oled_err_to_esp` / `esp_oled_err_from_esp`）：

| 核心错误 | `esp_err_t` |
| --- | --- |
| `OLED_OK` | `ESP_OK` |
| `OLED_ERR_INVALID_ARG` | `ESP_ERR_INVALID_ARG` |
| `OLED_ERR_INVALID_STATE` | `ESP_ERR_INVALID_STATE` |
| `OLED_ERR_TIMEOUT` / `OLED_ERR_LOCK` | `ESP_ERR_TIMEOUT` |
| `OLED_ERR_NACK` | `ESP_ERR_INVALID_RESPONSE` |
| `OLED_ERR_IO` | `ESP_FAIL` |
| `OLED_ERR_NO_MEM` | `ESP_ERR_NO_MEM` |
| `OLED_ERR_UNSUPPORTED` | `ESP_ERR_NOT_SUPPORTED` |
| `OLED_ERR_BUFFER_TOO_SMALL` | `ESP_ERR_INVALID_SIZE` |

- 所有 I2C 调用都传入有限超时（默认 `1000 ms`，`timeout_ms` 可配，最大截断到 `INT32_MAX`），
  不使用 `portMAX_DELAY`/无限等待；`vTaskDelay` 也总是有限延时。
- **NACK 说明**：ESP-IDF v5.5 的新 `i2c_master` 阻塞 API 在从机 NACK 或传输中止时返回
  `ESP_ERR_INVALID_STATE`（总线锁等待超时返回 `ESP_ERR_TIMEOUT`）。适配层据此把
  `ESP_ERR_INVALID_STATE` 映射为 `OLED_ERR_NACK` 并返回给调用方；无论哪种错误，初始化/刷新/
  面板操作都会把失败返回，不会继续假装成功。
- 初始化任何一步失败（复位 GPIO、添加设备、面板初始化、内存分配）都会清理已分配资源并返回错误；
  重试/报错由调用方决定。

## 10. 字库编码（GB2312 → UTF-8）

原工程位于 `GB2312` 目录，源码与字库索引均为 GB2312；重构后统一为 UTF-8：

- `OLED_Data.h` 的字库结构体：`char Index[5]`（最多 4 字节 UTF-8 + NUL），`uint8_t Data[32]` 不变。
- `OLED_Data.c` 中 6 个汉字/全角字符索引（`，`、`。`、`你`、`好`、`世`、`界`）与兜底空字符串
  按 GB2312 → UTF-8 转换；ASCII 8×16（95 字）、ASCII 6×8（95 字）、Diode 图像位图逐字节保持不变。
- 转换脚本：`tools/convert_fonts.py`（通过 `--src` 指定只读源工程的 `Hardware/OLED_Data.c`，以
  `gb2312` 严格解码，失败才回退 `gb18030` 并提示）。生成文件已提交；脚本用于复核或重新生成。
  脚本做了以下校验，任一失败则退出码非 0：
  - 数组长度：ASCII 8×16 = 95×16 字节，ASCII 6×8 = 95×6 字节，Diode = 32 字节，每个汉字块 = 32 字节；
  - 汉字索引单字符、UTF-8 不超过 4 字节；末尾必须为空索引兜底块；
  - 显式校验已知编码映射，例如 `世`：GB2312 `CA C0` → UTF-8 `E4 B8 96`；`界`：`BD E7` → `E7 95 8C`；
  - 校验示例字符串 `Hello,世界。` 的所有非 ASCII 字符都能在转换后的表中找到。
- 生成文件 `components/oled_ssd1306/fonts/oled_font_data.c` 为 UTF-8（无 BOM），头部保留江协科技
  版权声明与来源说明；重新运行脚本可得到相同内容（可重复）。
- 主机测试进一步验证：`oled_display_draw_text(d, 0, 0, "Hello,世界。", OLED_FONT_8X16)` 后，
  逐像素比对 ASCII `Hello,`、`世`、`界`、`。` 的字模，全部匹配；未知汉字显示兜底方框字形；
  6×8 模式下汉字显示 `?`（与原实现一致）。

转换命令（需要本地一份上游 GB2312 版 `OLED_Data.c`；生成结果已随仓库提交）：

```powershell
$env:PYTHONUTF8='1'
python .\tools\convert_fonts.py --src '<path-to-upstream>\Hardware\OLED_Data.c'
```

> 说明：`oled_font_data.c` 中的 UTF-8 索引在文件中直接以可读 UTF-8 字符保存，并附带 GB2312/UTF-8
> 十六进制注释；ESP-IDF GCC 与主机 clang/gcc 默认按 UTF-8 处理源文件。如果某些工具链强制
> 非 UTF-8 输入字符集，可在编译选项中加 `-finput-charset=UTF-8`。

## 11. 从 STM32 原实现迁移的差异

### 11.1 API 对应表

| 原 `OLED.h`（STM32 全局对象） | 新对象 API（`oled_display_t *d`） | 说明 |
| --- | --- | --- |
| `OLED_Init()` | 板级创建 I2C 总线 + `esp_oled_create()`（内部调用 `oled_display_init()`） | 需传入总线句柄（借用）与 7 位地址等配置。 |
| `OLED_Update()` | `oled_display_flush(d)` | 整屏 2 次事务；返回错误。 |
| `OLED_UpdateArea(X,Y,W,H)` | `oled_display_flush_area(d, X, Y, W, H)` | 矩形按页对齐，1 + 覆盖页数次事务。 |
| `OLED_Clear()` / `OLED_ClearArea()` | `oled_display_clear()` / `oled_display_clear_area()` | 只改显存，不发送。 |
| `OLED_Reverse()` / `OLED_ReverseArea()` | `oled_display_invert()` / `oled_display_invert_area()` | 显存取反（对应原来的 Reverse）。 |
| `OLED_ShowChar(X,Y,Char,Font)` | `oled_display_draw_char(d, X, Y, Char, Font)` | `OLED_8X16`/`OLED_6X8` 宏值仍为 8/6。 |
| `OLED_ShowString(X,Y,String,Font)` | `oled_display_draw_text(d, X, Y, utf8, Font)` | 输入必须是 UTF-8；未知汉字显示兜底字形。 |
| `OLED_ShowNum()` | `oled_display_draw_uint()` | 十进制无符号。 |
| `OLED_ShowSignedNum()` | `oled_display_draw_int()` | 带 +/- 号。 |
| `OLED_ShowHexNum()` | `oled_display_draw_hex()` | 大写 A-F。 |
| `OLED_ShowBinNum()` | `oled_display_draw_bin()` | 最多 32 位（原文档写 0~16，实际 uint32）。 |
| `OLED_ShowFloatNum()` | `oled_display_draw_float()` | 四舍五入、进位处理。 |
| `OLED_ShowImage()` | `oled_display_draw_image()` | 页式位图格式不变（bit0 在上）。 |
| `OLED_Printf()` | `oled_display_printf()` | 用 `vsnprintf` + 192 B 缓冲，截断保护。 |
| `OLED_DrawPoint()` / `OLED_GetPoint()` | `oled_display_draw_point()` / `oled_display_get_point()`（另有 `clear_point`） | 逻辑坐标，带裁剪/旋转。 |
| `OLED_DrawLine/Rectangle/Triangle/Circle/Ellipse/Arc()` | `oled_display_draw_line/rectangle/triangle/circle/ellipse/arc()` | 签名基本一致，尺寸参数改为 `uint16_t` 避免 255 限制与溢出。 |
| 无（`OLED_WriteCommand` 等内部函数） | `oled_display_set_contrast()`、`set_display_on()`、`set_inverted()` | 面板控制显式化并返回错误。 |

没有保留 `OLED_*` 全局函数名：因为那需要一个隐藏的全局显示实例/全局显存，与“对象化、无全局状态、
多实例”要求冲突。迁移是机械替换，表格已覆盖全部原 API。

### 11.2 行为与实现差异

| 项目 | 原 STM32 实现 | 新 ESP-IDF 实现 |
| --- | --- | --- |
| I2C | PB8/PB9 GPIO 位模拟（`0x78` 8 位写地址，忽略 ACK） | 硬件 `i2c_master` 新 API，7 位地址（默认 0x3C），检查 ACK/NACK，超时可配 |
| 总线 | 驱动独占引脚 | 由板级层创建并传入句柄，可与传感器共享；驱动不创建/不删除总线 |
| 显存 | 全局 `uint8_t OLED_DisplayBuf[8][128]` | 调用方/实例上下文提供（128×64 = 1024 B；72×40 = 360 B），支持多实例 |
| 刷新 | 每页 3 条命令 + 1 次数据 = 32 次起停 | 整屏 1 命令 + 1 数据 = 2 次事务；局部 1 + 页数 |
| 寻址 | 页寻址（`0xB0/0x10/0x00`） | 水平寻址（`0x20 0x00` + `0x21/0x22` 窗口） |
| 初始化 | 空循环等待供电、逐条命令、清显存后 `OLED_Update` | 传输延时钩子（适配层 `vTaskDelay`）、合并命令事务、初始化内清 GDDRAM、开显示 |
| 延时 | `Delay.c` 基于 SysTick/主频 | 核心层通过 transport `delay_ms`；适配层用 FreeRTOS `vTaskDelay`，有限超时 |
| 字库编码 | GB2312（`Index[3]`） | UTF-8（`Index[5]`，最多 4 字节 + NUL）；位图不变 |
| 字符解析 | GB2312 双字节/ASCII | 严格 UTF-8 解码（1~4 字节），非法/截断字节安全跳过 |
| 错误处理 | 全部 `void`，无法感知 NACK/超时 | 初始化、刷新、面板操作返回 `oled_err_t`/`esp_err_t`；所有等待有限超时 |
| 边界问题修正 | 矩形宽/高=0 会画到 `x-1`；ASCII 越界直接查表；`-INT32_MIN` 溢出；`OLED_ShowFloatNum` 使用 `vsprintf`；`OLED_Pow` 可能溢出；图像最后一页未屏蔽超出高度的位；填充圆弧/大图形在屏外也会全量循环 | 上述问题均已修正：宽高 0 不绘制；ASCII 限定 0x20~0x7E；`int32` 最小值安全取绝对值；数字提取不依赖幂函数；`vsnprintf` 截断；图像按高度屏蔽末页位；填充圆/椭圆/圆弧与裁剪区域按可见范围扫描；大坐标/大半径不越界、不长时间空转 |
| 坐标/旋转 | 固定 128×64、无旋转 | 物理尺寸可配（宽 1~128、高 8~64 且为 8 的倍数），逻辑旋转 0/90/180/270；所有图元/文字/局部刷新按逻辑坐标处理并裁剪 |
| 面板控制 | 仅初始化内设置一次对比度等 | 运行时可调用 `set_contrast`、`set_display_on`、`set_inverted` |
| 任务/延时 | `main()` 中 `Delay_ms` 阻塞 | 组件无任务；示例在 `main.c` 创建 `oled_demo_task`，使用 `vTaskDelay` |

## 12. 验证记录

验证环境：ESP-IDF v5.5.6；主机测试使用 C11 gcc/clang。以下为仓库发布时的验证结果，实际结果会随 IDF 与工具链版本变化。

### 12.1 主机侧测试

命令：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\host_test\run_host_tests.ps1
```

结果：**311 checks, 0 failure(s)**（退出码 0）。覆盖：

- 字库 UTF-8 表（6 个汉字/全角字符 + 兜底、GB2312→UTF-8 映射、字模字节与原始一致）；
- 初始化命令帧与显存清零（`0xAE`、`0xA8 0x3F`、`0x20 0x00`、`0x8D 0x14`、窗口、8 页清零、`0xAF`）；
- 显存裁剪（负坐标/超界/`int16` 极值）、旋转 0/90/180/270、区域清除/反显；
- 线、矩形（含 0 宽高）、三角形、圆、椭圆、圆弧（含退化/超大离屏图形）；
- 图像绘制（Diode 逐像素比对、高度非 8 倍数屏蔽、覆盖旧像素）；
- UTF-8 文本：`Hello,世界。` 逐像素比对 ASCII 与 `世`/`界`/`。`；6×8 下汉字 `?`；未知汉字兜底；控制字符/截断序列；
- 数字与 `printf`：uint/signed(int32 最小值)/hex/bin/float/`[%02d]`；
- SSD1306 帧：整屏刷新正好 2 次事务（1 命令 + 1 数据 1024 字节），局部刷新 1 命令 + 3 数据帧及数据一致性，裁剪区域，离屏区域 0 事务，旋转下局部刷新；
- 错误/超时传播：数据 NACK、命令超时、锁超时、局部刷新错误、初始化错误、反初始化命令；锁加/解锁配对；
- 多实例独立性（128×64 与 128×32 各自显存/帧，128×32 为 4 页 512 字节）；
- 参数校验：拒绝 8 位地址 `0x78`、非 8 倍数高度、缓冲区不足、非法旋转、偏移超限、非法字体等。

### 12.2 ESP-IDF 构建

构建环境：ESP-IDF v5.5.6，三个目标均使用该版本提供的对应工具链。

| 目标 | 结果 | 构建目录 | 产物 |
| --- | --- | --- | --- |
| esp32c3 | **通过** | `build_esp32c3/`、`build/` | `oled_ssd1306_example.bin` 224,768 B（约 219 KiB，72×40 + col_offset=28 配置） |
| esp32s3 | **通过** | `build_esp32s3/` | `oled_ssd1306_example.bin` 191,824 B（约 187 KiB） |
| esp32p4 | **通过** | `build_esp32p4/` | `oled_ssd1306_example.bin` 204,592 B（约 200 KiB），HP I2C，未使用 LP I2C |

构建命令（每个目标均在最终源码上重新执行并通过；命令由 `tools/idf_build.ps1` 执行
`idf.py -B build_<target> set-target <target>` + `idf.py -B build_<target> build`）：

```powershell
$env:IDF_PATH='<path-to-esp-idf>'
$env:IDF_TOOLS_PATH='<path-to-espressif-tools>'
.\tools\idf_build.ps1 -Target esp32c3
.\tools\idf_build.ps1 -Target esp32s3
.\tools\idf_build.ps1 -Target esp32p4
```

> 备注：`idf_tools.py` 在缺少 S3 工具链且默认 GitHub 下载很慢时，可用
> `IDF_GITHUB_ASSETS=dl.espressif.cn/github_assets` 走国内镜像安装工具。
> `tools/idf_build.ps1` 会清除可能遗留的 `IDF_TARGET` 环境变量，避免与 `-Target` 冲突。
> 以上仅为编译结果，**没有进行烧录/上板测试**。

### 12.3 未完成 / 未验证项

- **未上板测试**：本仓库没有进行真实硬件显示效果验证；ESP32-C3 HW-675 的引脚配置仅来自实例工程
  `HW-675 WIFI_AP+OLED+连接闪灯`（SCL=GPIO6、SDA=GPIO5、RESET 未使用），面板为 72×40 + `col_offset=28`；
  地址 0x3C、上拉等仍需在实板上确认（已标 TODO）。
- **ESP32-S3 / ESP32-P4 引脚**：仓库无对应板卡资料，模板中为 `-1`（TODO），需用户按原理图填写。
- **ESP32-P4 LP I2C**：不在第一版范围内，仅支持 HP I2C。
- **SH1106**：只提供 `oled_panel_ops_t` 扩展接口，未实现具体 ops（`col_offset` 与通用校验已为其预留）。
- **自动脏区跟踪**：可选增强，未实现；提供整屏与矩形局部刷新。
- **多屏同时刷新**：支持创建多个实例（独立显存/对象），第一版不强制/未优化并发刷新调度。
- **异步 I2C、Arduino Wire、动态字库加载、SPI 传输**：未实现（按需求不纳入第一版）。
- **ESP-IDF v5.1.2**：没有新的 `driver/i2c_master.h` API，因此本工程要求
  ESP-IDF **v5.2 及以上**（实际使用并验证构建的是 v5.5.6）。

## 13. 来源与许可

- 原始 OLED 驱动与字模数据：**江协科技**（jiangxiekeji.com），程序名
  “0.96寸OLED显示屏驱动程序（4针脚I2C接口）”，V2.0（2023.10.24 创建，2024.10.20 发布）。
  原文件中“江协科技|版权所有”的声明保留在新字库文件与文档中。
- 本仓库新增的 ESP-IDF 组件代码、示例、测试、脚本和文档采用 **MIT License**，见 [LICENSE](LICENSE)。
- 原字模位图及转换后的字库索引（`components/oled_ssd1306/fonts/oled_font_data.c` 中的数据）不属于
  MIT 许可范围，版权归原权利人所有，详见 [NOTICE.md](NOTICE.md)。使用或再分发这些字模时，请保留
  原作者的版权声明，不要将其据为己有。

## 14. 常见问题

- **编译时找不到 `driver/i2c_master.h`**：当前 IDF 版本过旧。本项目需要新的 I2C 主机驱动，要求
  ESP-IDF v5.2 及以上；本项目在 v5.5.6 上验证，IDF 5.1.x 不适用。
- **VS Code 的 ESP-IDF 扩展找不到工具链**：确认已选择支持 P4 的 IDF 版本，且 `IDF_TOOLS_PATH`
  指向实际的 tools 目录；使用扩展时还需要在用户/工作区设置里配置对应的工具路径
  （例如 `idf.toolsPathWin` / `idf.toolsPath`），修改设置后执行 Developer: Reload Window。
- **烧录时报 JTAG/OpenOCD 相关错误**：如果开发板通过内置 USB Serial/JTAG 连接，请把烧录方式改为
  UART 并选择实际串口，或安装并启动 OpenOCD 后使用 JTAG。选择正确的下载模式（必要时按住 BOOT 再复位）
  后重试。
- **编译后 IDE 仍提示 `Build is required before Flashing`**：先在工程根目录执行一次构建，或手动用
  `tools/idf_build.ps1 -BuildDir build` 生成 `build/`；该目录已被 `.gitignore` 忽略。
- **共享总线时的注意事项**：I2C 时钟由整条总线共用，请按最慢设备设置速率；确认模块 VCC 与上拉电平
  在 ESP32 GPIO 允许范围内，不要把 5V 上拉直接接到 3.3V 芯片引脚。
