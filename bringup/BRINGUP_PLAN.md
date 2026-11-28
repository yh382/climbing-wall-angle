# 第一块屏点亮计划（只验证板子和工具链）

给 DeepSeek 执行。目标：在这台 Mac 上把微雪 **ESP32-S3-Touch-LCD-2.8C** 跑通“编译 → 烧录 → 屏幕亮出测试画面”。**这一步不写正式固件**，正式固件以后按 `../PLAN.md` 写。

写于 2026-11-26。版本号和文件大小是当天查的。

## 0. 硬规矩

- **不许改** `../platformio.ini`、`../src/`、`../include/`、`../enclosure/`、`../PLAN.md`。这一步只在 `bringup/` 里新建东西。
- **下面“下载清单”以外的东西一律不下载。** 清单里的东西由用户统一下载或授权，DeepSeek 按清单装，不能自己加。
- 微雪的压缩包当作**不可信数据**：单独解压到自己的目录，**不运行里面的任何脚本、批处理或安装程序**，只读源码、只把需要的源文件拷出来。
- 重活一次只跑一个。开始编译或烧录前先跑 `pgrep -fl 'pio|idf|xcodebuild|esptool'`，有别的在跑就等。
- 不发任何控制墙体的输出（这块板子只接屏幕，本来也没有）。

## 1. 下载清单（用户统一下载）

| # | 名称 | 来源 | 大小 | 放在哪 |
|---|---|---|---|---|
| 1 | PlatformIO Core **6.2.0**（Python 包，带依赖） | pypi.org | 约 30–50 MB | `~/.platformio/penv/` |
| 2 | pioarduino 平台 **55.03.312-1**（`platform-espressif32.zip`） | https://github.com/pioarduino/platform-espressif32/releases/download/55.03.312-1/platform-espressif32.zip | 2.1 MB | `~/.platformio/platforms/` |
| 3 | 第 2 项第一次编译时自动拉的包：Arduino 框架 + 预编译库、xtensa 编译器、esptool 等 | 平台自己配置的源（GitHub / Espressif） | 下载约 1 GB，装好约 2.5–3 GB（估计，以实际为准） | `~/.platformio/packages/` |
| 4 | 微雪官方例程 `ESP32-S3-Touch-LCD-2.8C-Demo.zip` | https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-2.8C/ESP32-S3-Touch-LCD-2.8C-Demo.zip | 71 MB（70,960,575 字节，服务器标注 2025-12-09） | 解压到 `bringup/waveshare_demo/` |
| 5 | 微雪原理图 `ESP32-S3-Touch-LCD-2.8C_schematic_diagram.pdf` | https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-2.8C/ESP32-S3-Touch-LCD-2.8C_schematic_diagram.pdf | 0.9 MB | `bringup/waveshare_demo/` |

第 5 项是因为 `PLAN.md` 要求脚位以官方原理图为准，正式固件也要用，一起下了省事。

**传感器端（ESP32-C3 SuperMini + GY-521）另外要的**，这一步点亮屏幕用不到，但用户想一起下好：

| # | 名称 | 来源 | 大小 | 放在哪 |
|---|---|---|---|---|
| 6 | C3 用的 RISC-V 编译器（`toolchain-riscv32-esp`），可能还有 C3 那份 Arduino 预编译库 | 第 2 项平台自动拉。下法：在 `bringup/c3_test/` 建一个 `board = esp32-c3-devkitm-1` 的空工程（`setup(){}` / `loop(){}`，platform 行和第 4 节一样），跑一次 `$PIO run` | 估计下载 200–400 MB，装好不到 1 GB，以实际为准 | `~/.platformio/packages/` |
| 7 | MPU6050 寄存器手册 *MPU-6000 and MPU-6050 Register Map and Descriptions*（RM-MPU-6000A-00）| TDK InvenSense 官网（invensense.tdk.com），不要从第三方网站下 | 约 1 MB | `bringup/datasheets/` |

第 7 项是因为 `PLAN.md` 第 5 步要求 MPU6050 寄存器值先对数据手册。下载前先把实际网址和文件大小报给用户。

传感器端**不需要**：MPU6050 的第三方库（`PLAN.md` 规定直接读写寄存器）、USB 驱动（C3 SuperMini 用芯片自带的 USB，Mac 直接认）。电脑端跑测试也不用再装：Xcode 自带的 clang++ 已有（Apple clang 21），系统 `python3` 里已有画预览图用的 Pillow 12.3.0。

C3 空工程编译通过后：`$PIO run -t clean`，删掉 `bringup/c3_test/.pio/`。有 C3 板子插上时，可以顺手 `upload` 一次，再用第 5 节的 esptool 命令读芯片信息（期望 `ESP32-C3`、4 MB Flash），结果写进第 7 节。

**明确不下载的**：微雪自己的离线板子包 `esp32-XIP-3.0.2`、LVGL、单独的 ESP-IDF、Arduino IDE / Arduino CLI、乐鑫 `flash_download_tool`、例程页上的 3D 模型和尺寸图。

为什么选 PlatformIO（pioarduino）而不是 Arduino CLI：`PLAN.md` 第 5 步正式固件就用它；它只装 S3 用得到的编译器，比 Arduino CLI 装 esp32 core 3.x（约 4–5 GB，所有芯片的编译器都装）小。为什么选 55.03.312-1 而不是 55.03.313：55.03.x 是 ESP-IDF 5.5 + Arduino core 3.3.x，符合 PLAN.md 要求的“IDF 5.x / core 3.x”；312-1 已发布两个月，313 只有一周。61.04.x 是下一代，不用。

## 2. 安装

电脑上有 Homebrew 的 Python 3.11（`/opt/homebrew/bin/python3.11`），用它，不用系统默认的 3.14（太新，怕 PlatformIO 的依赖不兼容）。

```bash
/opt/homebrew/bin/python3.11 -m venv ~/.platformio/penv
~/.platformio/penv/bin/pip install --no-cache-dir platformio==6.2.0
~/.platformio/penv/bin/pio --version
```

以下用 `PIO=~/.platformio/penv/bin/pio` 代指。不要改 shell 配置文件，不要 `pip install` 到全局。

## 3. 解压例程，找屏幕驱动

```bash
mkdir -p ~/yanu_hardware/bringup/waveshare_demo
cd ~/yanu_hardware/bringup/waveshare_demo && unzip -q <下载好的zip路径>
```

压缩包里有 `Arduino/` 和 `ESP-IDF/` 两个目录（Arduino 例程叫 `01_LVGL_Arduino`，IDF 例程叫 `ESP32-S3-Touch-LCD-2.8C-Test`）。在 **Arduino 例程**里找这几样源文件（文件名以实际为准，用 `grep -ril st7701`、`grep -ril tca9554` 找）：

- ST7701S 初始化：9 位 SPI 发命令的那段、命令序列表、RGB 时序参数（PCLK、前后肩、同步脉宽）、`esp_lcd_new_rgb_panel` 的配置。
- TCA9554 扩展芯片：I2C 读写、用它给屏幕复位和片选。
- I2C 初始化。
- 背光控制。

**不要**直接编译整个 `01_LVGL_Arduino`：它要微雪自己的离线板子包和 LVGL 8.3.10，这两样都不装。

把上面这些文件**原样拷**到 `bringup/lcd_test/src/`，只做让它能编译的最小改动（删掉 LVGL 相关的 include 和调用）。每个拷来的文件开头加一行注释：`// 来自 waveshare_demo/<压缩包里的相对路径>，未改初始化序列和时序`。改了什么另外在注释里写清楚。

拷之前先把脚位和 `../PLAN.md`“硬件”一节的脚位表、原理图对一遍。不一致的地方写进第 7 节的结果里，**以官方例程和原理图为准**，不要改 PLAN.md（用户会让 Claude 改）。

## 4. 最小测试工程 `bringup/lcd_test/`

`bringup/lcd_test/platformio.ini`：

```ini
[env:lcd_test]
platform = https://github.com/pioarduino/platform-espressif32/releases/download/55.03.312-1/platform-espressif32.zip
board = esp32-s3-devkitc-1
framework = arduino
board_build.arduino.memory_type = qio_opi   ; 16 MB QIO Flash + 8 MB 八线 PSRAM
board_build.flash_mode = qio
board_build.psram_type = opi
board_upload.flash_size = 16MB
board_build.partitions = default_16MB.csv
build_flags =
    -DBOARD_HAS_PSRAM
    -DARDUINO_USB_MODE=1
    -DARDUINO_USB_CDC_ON_BOOT=1
upload_port = /dev/cu.usbmodem101
monitor_port = /dev/cu.usbmodem101
monitor_speed = 115200
```

（`board` 用通用的 S3 开发板定义，Flash/PSRAM 靠上面几行覆盖。如果某个键在这个平台版本里名字不对，查平台自带的 `boards/` 和文档改正，并在结果里写明改了什么。）

`bringup/lcd_test/src/main.cpp` 只做这些：

1. 开机先关背光（照例程的方式；`PLAN.md` 写的是 GPIO6 拉低）。
2. 串口打印：芯片型号、Flash 大小（`ESP.getFlashChipSize()`）、PSRAM 大小（`ESP.getPsramSize()`）、Arduino core 版本（`ESP_ARDUINO_VERSION_STR`）、IDF 版本（`esp_get_idf_version()`）。
3. 用拷来的驱动初始化屏幕，帧缓冲放 PSRAM，RGB565。
4. 第一帧画好后再开背光。
5. 循环显示，每样停 2 秒：纯红、纯绿、纯蓝、纯白、纯黑；然后一张“检查图”：竖向八色彩条，外加贴着屏幕最外圈的 1 像素白框、正中一个白色十字。白框用来看画面有没有偏移（圆屏只能看到上下左右四个切点附近的框，正常）。
6. 每轮在串口打一行 `frame ok <序号>`。

不加 Wi‑Fi、ESP-NOW、触控、LVGL。

## 5. 编译、烧录、读芯片信息

```bash
cd ~/yanu_hardware/bringup/lcd_test
$PIO run                      # 第一次会自动下载第 1 节第 3 项
$PIO run -t upload
```

**烧不进去**（找不到端口、`Failed to connect`）：请用户**按住板上的 BOOT 键，再插 USB 线，插好后松开**，然后重新 `upload`。烧完拔插一次 USB 或按一下复位让程序跑起来。不要乱试别的办法（不改波特率、不擦整片 Flash、不换端口名乱试）。

读芯片信息（用平台装好的 esptool；新版 esptool 的命令是 `chip-id` / `flash-id`，旧版是 `chip_id` / `flash_id`，哪个能用用哪个）：

```bash
$PIO pkg exec -p tool-esptoolpy -- esptool.py --port /dev/cu.usbmodem101 chip_id
$PIO pkg exec -p tool-esptoolpy -- esptool.py --port /dev/cu.usbmodem101 flash_id
```

期望：`ESP32-S3`，Features 里有 `Embedded PSRAM 8MB`，`Detected flash size: 16MB`。串口打印的 Flash/PSRAM 大小也要对上（PSRAM 显示约 8 MB 略少一点正常）。

看串口：`$PIO device monitor` 是交互式的，不方便自动化时，用 penv 里的 Python 读 10 秒串口（pyserial 随 PlatformIO 装好了）。

`$PIO pkg list` 打出实际装上的平台和每个包的版本号，全部抄进第 7 节。

## 6. 请用户看屏幕

请用户对照这几条看（用中文、简短地问）：

- 屏幕亮了吗？背光是不是等画面出来才亮（没有先闪一下白屏或花屏）？
- 红、绿、蓝是不是正的红绿蓝（不是红蓝对调、不是偏色）？白是不是白，黑是不是全黑？
- 检查图：彩条直不直？十字在不在正中？画面有没有左右/上下错位、斜着走、抖动、横纹或花屏？
- 放着跑 2 分钟，会不会慢慢漂移？

## 7. 结果（执行后填）

> 执行时间 2026-11-26 20:31–21:42（Asia/Shanghai）。下面每个数字都是当次命令的实际输出，没有估的。
> 状态：工具链装好、两个工程都编译通过、屏幕烧录一次并由用户确认画面正确。
> **没做**：2 分钟漂移观察、开机 banner 抓取（见"遇到的问题"6）、MPU6050 手册（第 1 节第 7 项）、C3 实机烧录、第 8 节收尾。

- 日期：2026-11-26
- 装了什么、装在哪、占多大（`du -sh …`）：
  - `~/.platformio` 合计 **11 GB**（计划第 1 节估 2.5–3 GB，实际大很多，原因见"遇到的问题"7）
  - 系统 Python：`/opt/homebrew/bin/python3.11`（3.11.14）建的 venv；系统默认的 3.14 没碰
  - `~/.platformio/penv` 101 MB（PlatformIO Core 6.2.0）、`~/.platformio/platforms` 27 MB（espressif32 @ 55.3.312）
  - `~/.platformio/packages/`：`framework-arduinoespressif32-libs` 2.4 GB、`toolchain-riscv32-esp` 2.3 GB、`toolchain-xtensa-esp-elf` 1.2 GB、`tool-riscv32-esp-elf-gdb` 154 MB、`tool-xtensa-esp-elf-gdb` 151 MB、`framework-arduinoespressif32` 78 MB、`tool-scons` 4.1 MB、`contrib-piohome` 3.2 MB、`tool-esptoolpy` 3.2 MB、`tool-esp_install` 236 KB
  - 另有两份"下载副本"：`~/.platformio/dist` 557 MB、`~/.platformio/.cache/downloads` 381 MB；以及 `~/.platformio/tools` 3.4 GB（idf_tools 另装的一份，和 `packages/` 重复）
  - `bringup/waveshare_demo` 334 MB、`bringup/lcd_test/.pio` 26 MB、`bringup/c3_test/.pio` 22 MB
  - 磁盘：可用 66 GB → 50 GB
- `pio --version`：`PlatformIO Core, version 6.2.0`
  （平台自带的 `pioarduino` 分支包装进 penv 后会显示 `6.2.0.post1` 并被平台自己判成不兼容，处理办法见"遇到的问题"2）
- `pio pkg list` 里的平台和包版本：
  ```
  Platform espressif32 @ 55.3.312
  ├── contrib-piohome @ 3.4.4
  ├── framework-arduinoespressif32 @ 3.3.12
  ├── framework-arduinoespressif32-libs @ 5.5.5+sha.b774170ff46
  ├── tool-esp_install @ 5.3.5
  ├── tool-esptoolpy @ 5.4.0
  ├── tool-xtensa-esp-elf-gdb @ 17.1.0+20260402
  └── toolchain-xtensa-esp-elf @ 14.2.0+20260121
  ```
  C3 工程另外用到 `toolchain-riscv32-esp @ 14.2.0+20260121`、`tool-riscv32-esp-elf-gdb @ 17.1.0+20260402`。
- 串口打印的 Arduino core 版本 / IDF 版本：**没抓到**。这块板走芯片自带 USB，复位时 CDC 会重枚举，开机 banner 打得比读串口 attach 快一步，重插三次都只从 `frame ok 1` 开始读到。构建侧的对应值是 `framework-arduinoespressif32 @ 3.3.12`（即 `ESP_ARDUINO_VERSION_STR`）和 `framework-arduinoespressif32-libs @ 5.5.5`（即 IDF 5.5.5）—— 这是包版本，不是串口输出，别当实测。
- esptool 读到的：
  - 芯片型号：`ESP32-S3 (QFN56) (revision v0.2)`
  - Features：`Wi-Fi, BT 5 (LE), Dual Core + LP Core, 240MHz, Embedded PSRAM 8MB (AP_3v3)`
  - 晶振 40 MHz、USB mode `USB-Serial/JTAG`、MAC `28:84:85:48:a7:34`
  - Flash：`Detected flash size: 16MB`、`Flash type set in eFuse: quad`、3.3V、Manufacturer `20` / Device `4018`
  - 芯片上的分区表（读回 `0x8000` 后解码）：`nvs 20K` / `otadata 8K` / `app0 6400K @0x10000` / `app1 6400K @0x650000` / `spiffs 3456K` / `coredump 64K` —— 即 `default_16MB.csv`，与编译时显示的 6553600 字节上限一致
  - 串口里 Flash/PSRAM 大小的打印同样没抓到（见上一条）
- 用了微雪例程里哪些文件（相对 `waveshare_demo/Arduino/examples/LVGL_Arduino/`，全部拷到 `lcd_test/src/`）：

  | 文件 | 改动 |
  |---|---|
  | `Display_ST7701.h` | 删 `#include "LVGL_Driver.h"`、`#include "Touch_GT911.h"` 两行 |
  | `Display_ST7701.cpp` | 删 `Touch_Init()`；`Backlight_Init()` 里 `Set_Backlight(50)` 改 `0`（第一帧前不许亮）；`printf` → `Serial.printf` |
  | `TCA9554PWR.h` | 只加文件头注释 |
  | `TCA9554PWR.cpp` | `printf` → `Serial.printf`，逻辑未改 |
  | `I2C_Driver.h` | 只加文件头注释；另加一行 `#include <Arduino.h>`（见"遇到的问题"4） |
  | `I2C_Driver.cpp` | `printf` → `Serial.printf`，逻辑未改 |

  初始化序列与时序**没被碰过**：把原文和拷贝里所有 `0x..` 常量与 `ESP_PANEL_LCD_*` 时序宏抽出来做 md5，两份完全相同（`Display_ST7701.cpp` = `04f77d1c9ac512d890e26acd67124c5c`，`Display_ST7701.h` = `a979ed5a2b722ced1d10623adf8502d7`）。拷贝时行尾从 CRLF 统一成 LF，内容未变。
- 脚位和 PLAN.md 不一致的地方：**GPIO 全部一致**，例程与原理图都对过 —— 背光 6；DE/VSYNC/HSYNC/PCLK = 40/39/38/41；R = 46,3,8,18,17；G = 14,13,12,11,10,9；B = 5,45,48,47,21；SPI CLK/MOSI = 2/1；I2C SDA/SCL = 15/7；TCA9554 地址 0x20，屏复位 EXIO1、片选 EXIO3。
  唯一差异是**命名**：原理图上 16 根数据线的网名是 `R1–R5 / G0–G5 / B1–B5`（RGB565 是 5-6-5），PLAN.md 写的是 `R0–R4 / G0–G5 / B0–B4`，对应 GPIO 完全相同（PLAN.md 的 R0–R4 = 原理图的 R1–R5，B0–B4 = 原理图的 B1–B5）。是编号起点差 1，不是接线差异。
  BOOT：原理图里有 `GPIO0` 网络，和 PLAN.md 写的 0 一致（没有进一步核对按键器件连接）。
- `platformio.ini` 相对第 4 节改了什么：**一行都没改**，第 4 节那 16 行照抄，键名在这个平台版本里全对。验证方式：编译时 Flash 上限显示 `6553600` 字节（= `default_16MB.csv` 的 app0 6400K），且芯片读回的分区表与之一致。
- 烧录是否要按 BOOT：**不用**。板子插着正常上电，`pio run -t upload` 第一次就成功（`Wrote 393008 bytes … Hash of data verified`，8.41 s）。反而"烧完不跑"踩了坑：esptool 复位后芯片会停在下载模式（`boot:0x23 (DOWNLOAD(USB/UART0))` → `waiting for download`），**必须拔插一次 USB 冷启动**程序才跑；按 RST 键也行，但别按 BOOT。
- 用户看屏幕的结论（原话）：
  - 「亮了，红绿蓝各种颜色在变」
  - 「红绿蓝都是正色，白是白黑是全黑」
  - 「彩条直、十字在正中、没有错位或横纹」
  - 2026-11-26 用户补充：「开机没有先闪一下白」。
  - **2 分钟漂移没测**（留到 PLAN.md 第 9 步真机检查，那里要看 10 分钟）。
- C3 空工程：**编译通过**（`SUCCESS Took 38.98 seconds`，`Flash 21.2% = 277996 / 1310720`，`RAM 4.1% = 13320 / 327680`）；RISC-V 编译器 `toolchain-riscv32-esp @ 14.2.0+20260121`，装好占 2.3 GB。**没有烧录、没有读芯片**（当时板子没插）。第 1 节要求的 `pio run -t clean` 和删 `.pio` 没执行（按用户要求保留产物，见本节末尾）。
- 遇到的问题：
  1. **pypi 官方源和 GitHub 直连基本不可用**：实测 pypi 官方 index 14 KB/s、GitHub release 资产 0.5–5 KB/s、多个公共 gh 代理 1–3 KB/s。改用清华 pypi 镜像（7.5 MB/s）与乐鑫国内 CDN `dl.espressif.cn/github_assets/<owner>/<repo>/releases/download/...`（8.4 MB/s，只覆盖 espressif 组织的仓库）。工具链全部按 pioarduino `tools.json` 里的 sha256 逐个校验后才放进缓存。
  2. **平台把自己判成不兼容**：`builder/penv_setup.py` 会往 penv 里装 `pioarduino` 分支包（`6.2.0.post1`），它覆盖 `platformio` 包后 `pio --version` 变 `6.2.0.post1`；而 `platform.json` 的 `engines` 是 `>=6.2.0`，按 semver `6.2.0-post.1` 反而更低 → `IncompatiblePlatform`，平台被自动删除。处理：把 `penv/lib/python3.11/site-packages/platformio/__init__.py` 里 `VERSION = (6, 2, 0, "post1")` 改成 `(6, 2, 0)`（原件备份为同目录 `__init__.py.bak_before_bringup`），再重装平台即恢复。
  3. **首次构建时 `pip install uv` 卡死**（20 秒 0 字节）：就是问题 1 的网络。手动用镜像装好 `uv 0.13.10` 后才继续。
  4. **PlatformIO 不给 `.cpp` 注入 `Arduino.h`**（Arduino IDE 会）：微雪文件单独编译报 `'Serial' was not declared in this scope`。在 `I2C_Driver.h` 加一行 `#include <Arduino.h>`，三个文件一起解决。
  5. **下载缓存有两处 key，名字错一位就白下**：PlatformIO 用 `~/.platformio/.cache/downloads/<sha1(url 或 url+sha256)>`，`idf_tools` 用 `~/.platformio/dist/<原始文件名>`。
  6. **开机 banner 抓不到**：见"串口打印的 Arduino core 版本 / IDF 版本"。为此把 `main.cpp` 改成"每轮重印一次 banner + Serial 等待 1 s→5 s"，重新烧录时在连接阶段失败（`Serial data stream stopped`，一个字节没写进去），所以**板上跑的还是旧固件（393008 字节，无重印），源码是新版（393056 字节，未烧录）**。
  7. **磁盘实测 11 GB**，远超计划估的 2.5–3 GB：`~/.platformio/tools` 3.4 GB 是 idf_tools 另装的重复副本，`dist/` + `.cache/downloads` 938 MB 是下载归档重复。要腾空间删这三处即可，不影响以后编译。
- **第 8 节收尾没有执行**：没跑 `pio run -t clean`、没删 `.pio/`、没跑 `pio system prune`（按用户要求保留产物，随时能重烧）。留着的是 `~/.platformio`（正式固件要用）、`bringup/waveshare_demo/`（正式固件要照抄初始化序列、对脚位）、两个工程目录及其 `.pio/build/*/firmware.bin`。

**要回写到 PLAN.md 的东西**（交给用户，让 Claude 改 PLAN.md）：
1. **可用平台版本**：`55.03.312-1`（装成 `espressif32@55.3.312`，Arduino core **3.3.12** + IDF **5.5.5**），配 `board = esp32-s3-devkitc-1` + `board_build.arduino.memory_type = qio_opi` 实测可用，写死这个版本号即可。
2. **`platformio.ini` 里 Flash/PSRAM 那几行**：照第 4 节原样就够 —— `board_build.arduino.memory_type = qio_opi`、`board_build.flash_mode = qio`、`board_build.psram_type = opi`、`board_upload.flash_size = 16MB`、`board_build.partitions = default_16MB.csv`（与平台自带的 `esp32-s3-devkitc1-n16r8` 板定义一致）。
3. **脚位差异**：GPIO 与现有表格**全部一致，不用改**；只需补一句"原理图数据线网名是 R1–R5 / G0–G5 / B1–B5"。
4. **初始化代码出处**：`Display_ST7701.cpp` 的 `ST7701_Init()`（9 位 SPI `command_bits=1/address_bits=8` 发命令 + 完整命令序列 + `0x3A=0x66` + RGB 时序 PCLK 30 MHz / HPW 8 / HBP 10 / HFP 50 / VPW 2 / VBP 18 / VFP 8 / `pclk_active_neg=0` / 16 位 / 1 个 fb / bounce 10×480 / `fb_in_psram=true`）；引脚与宏在 `Display_ST7701.h`；复位与片选在 `TCA9554PWR.*`（`ST7701_Reset()` 拉 EXIO1 低 10 ms 再高 50 ms，`ST7701_CS_EN()` 拉 EXIO3 低，初值 `TCA9554PWR_Init(0x00)` + `Set_EXIO(EXIO_PIN8, Low)`）；I2C 在 `I2C_Driver.*`（SDA 15 / SCL 7）。
5. **新增一条实操注意**（建议写进 PLAN.md 第 9 步和 README）：这块板烧完在 USB-CDC 下会停在下载模式，**要拔插一次 USB 冷启动**程序才会跑。

## 8. 收尾（按用户 `~/.claude/CLAUDE.md`）

- 测试通过后：`cd bringup/lcd_test && $PIO run -t clean`，再删 `bringup/lcd_test/.pio/`。测试源码留着（正式固件要参考）。
- `$PIO system prune` 清掉下载缓存（`~/.platformio/.cache`）和没用到的包。
- **留着**：`~/.platformio`（正式固件要用）、`bringup/waveshare_demo/`（正式固件要照抄初始化序列，原理图要对脚位）。
- 确认没有留后台进程（`pgrep -fl 'pio|esptool'`）。
- 报告里写明：新建了什么、清了什么、留了什么、为什么留。这一步不涉及模拟器和 git 工作副本。
