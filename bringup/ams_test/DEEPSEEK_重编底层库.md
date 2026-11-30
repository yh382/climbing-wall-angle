# 任务：给屏的程序换一套自己编译的 Arduino 底层库（改 sdkconfig）

写给 DeepSeek。只做这一件事，做完按最后一节汇报。用中文写汇报。

## 为什么要做

屏是微雪 ESP32-S3-Touch-LCD-2.8C（480×480 RGB 屏，画面存在 8 MB 八线 PSRAM 里，用弹跳缓冲往屏上搬）。
开着 Wi‑Fi、蓝牙时，画面会整体错开几行（“圆被顶起来”）+ 横线闪。原因：程序代码从闪存读，闪存和 PSRAM
共用一条 MSPI 总线；写闪存（存设置）时整条总线停住，屏幕取画面的中断也跟着停。

现在用的是 pioarduino 预编译好的 Arduino 库，下面四项都是关的（已查 `~/.platformio/packages/framework-arduinoespressif32-libs/esp32s3/qio_opi/include/sdkconfig.h`）：

| 配置 | 作用 | 现在 |
|---|---|---|
| `CONFIG_SPIRAM_XIP_FROM_PSRAM=y` | 开机把代码和只读数据搬进 PSRAM 跑，之后基本不读闪存；写闪存时程序也不停 | 关 |
| `CONFIG_LCD_RGB_ISR_IRAM_SAFE=y` | 屏幕取画面的中断在写闪存时照样跑 | 关 |
| `CONFIG_ESP32S3_DATA_CACHE_64KB=y` | 数据缓存 32 KB → 64 KB | 32 KB |
| `CONFIG_ESP32S3_DATA_CACHE_LINE_64B=y` | 缓存行 32 B → 64 B，搬 PSRAM 更快 | 32 B |

这是乐鑫官方文档里 RGB 屏 + Wi‑Fi 画面漂移的标准做法。改这些要重新编译 Arduino 底层库：pioarduino 支持在
`platformio.ini` 里写 `custom_sdkconfig`，编译时会自己下载 ESP-IDF 源码和工具、重编底层库。

## 用户已经同意的

- 下载 ESP-IDF 源码和工具（约 2–3 GB，放在 `~/.platformio/` 里），第一次编译 15–30 分钟。
- **只允许 pioarduino 自己按 `custom_sdkconfig` 触发的下载。** 不要另外 `git clone`、`pip install`、`brew install` 任何东西；
  如果报错说缺东西要另装，**停下来汇报**，不要自己装。

## 不许做的

- 不许重装 / 升级 PlatformIO 或 pioarduino 平台。平台版本写死在 `platformio.ini`：
  `https://github.com/pioarduino/platform-espressif32/releases/download/55.03.312-1/platform-espressif32.zip`（= Arduino 3.3.12 + ESP-IDF 5.5.5），不许改。
- 除了 `bringup/ams_test/platformio.ini`，不许改任何文件。尤其不许改 `src/` 里的代码、`src/wifi_secrets.h`（里面是用户的 Wi‑Fi 密码，不许打开、不许打印）、仓库根目录的 `platformio.ini` / `src/` / `include/`、`enclosure/`。
- 不许烧录（不许 `-t upload`、不许 esptool 写板子）。烧录由 Claude 做。
- 不许 `git commit` / `git push`。
- 不许删除 `~/.platformio` 里已有的任何东西。
- 编译这类重活一次只跑一个。开始前先 `pgrep -fl "pio run|xcodebuild|esptool"`，有别的在跑就等它跑完。

## 步骤

1. **开工前检查**
   ```bash
   df -h /                                   # 剩余空间要 ≥ 10 GB，不够就停下汇报
   pgrep -fl "pio run|xcodebuild|esptool"    # 有在跑的就等
   du -sh ~/.platformio                      # 记下开始前的大小
   cd ~/yanu_hardware/bringup/ams_test
   git status --short .                      # 记下来；别人改的不要动
   ```

2. **先确认配置项的名字**（ESP-IDF 不同版本改过名）。第一次编译会下载 IDF；下载完以后在
   `~/.platformio/packages/` 下找到 ESP-IDF 目录（名字类似 `framework-espidf`），在里面搜：
   ```bash
   grep -rn "config SPIRAM_XIP_FROM_PSRAM\|config SPIRAM_FETCH_INSTRUCTIONS\|config SPIRAM_RODATA" <IDF目录>/components/
   grep -rn "config ESP32S3_DATA_CACHE_64KB\|config ESP32S3_DATA_CACHE_LINE_64B" <IDF目录>/components/
   grep -rn "config LCD_RGB_ISR_IRAM_SAFE" <IDF目录>/components/
   ```
   - 有 `SPIRAM_XIP_FROM_PSRAM` 就用它；没有就改用 `CONFIG_SPIRAM_FETCH_INSTRUCTIONS=y` 和 `CONFIG_SPIRAM_RODATA=y` 两行。
   - 任何一项搜不到：停下汇报，不要猜别的名字。
   - 顺序问题：IDF 要等第一次带 `custom_sdkconfig` 的编译才会下载。所以可以先按第 3 步的写法编一次，
     下载完再回来核对名字；名字不对就改 `platformio.ini` 再编。

3. **改 `bringup/ams_test/platformio.ini`**：在 `[env:ams_test]` 段里（`monitor_speed = 115200` 下面）加：
   ```ini
   ; 根治画面错位：代码搬进 PSRAM 跑、屏幕中断写闪存时照跑、数据缓存加倍（要重编 Arduino 底层库，见 DEEPSEEK_重编底层库.md）
   custom_sdkconfig =
       CONFIG_SPIRAM_XIP_FROM_PSRAM=y
       CONFIG_LCD_RGB_ISR_IRAM_SAFE=y
       CONFIG_ESP32S3_DATA_CACHE_64KB=y
       CONFIG_ESP32S3_DATA_CACHE_LINE_64B=y
   ```
   `[env:screen1]` 是 `extends = env:ams_test`，会自动继承，不用再写一遍。别的行一个字都不要动。

4. **编译**（放后台跑，输出存到文件里，别刷屏）：
   ```bash
   cd ~/yanu_hardware/bringup/ams_test
   ~/.platformio/penv/bin/pio run -e screen1 > /tmp/build_screen1.log 2>&1
   tail -30 /tmp/build_screen1.log
   ```
   成功以后再编另一块屏：
   ```bash
   ~/.platformio/penv/bin/pio run -e ams_test > /tmp/build_screen2.log 2>&1
   tail -30 /tmp/build_screen2.log
   ```

5. **验收**（每一条都要在汇报里写结果）
   1. 两个环境都 `SUCCESS`。
   2. 新的 sdkconfig 真的生效了：在 `bringup/ams_test/` 下找编译生成的 sdkconfig（`find . -name "sdkconfig*" -newer platformio.ini`，
      或 `.pio/build/screen1/` 下的 `sdkconfig.h`），确认这四项（或第 2 步换的名字）都是 `y` / `1`：
      `SPIRAM_XIP_FROM_PSRAM`（或 `SPIRAM_FETCH_INSTRUCTIONS` + `SPIRAM_RODATA`）、`LCD_RGB_ISR_IRAM_SAFE`、`ESP32S3_DATA_CACHE_64KB`、`ESP32S3_DATA_CACHE_LINE_64B`。
      同时确认 `CONFIG_SPIRAM_MODE_OCT`、`CONFIG_ESPTOOLPY_FLASHSIZE_16MB` 还在（八线 PSRAM、16 MB 闪存没被改掉）。
   3. 编译输出最后的 RAM / Flash 占用两行抄下来（和改之前比：改之前 RAM 22.2%，Flash 49% 左右）。
   4. 没有新的 warning 说某个配置项“unknown”或被忽略。有的话原文抄下来。

## 出错时

- 把报错原文（最后 50 行）抄进汇报，写清楚卡在哪一步。**不许编造“已编译”“已通过”。**
- 不许为了编过去去改 `src/` 里的代码，不许删配置项凑通过。如果是某一项配置导致编不过，写清楚是哪一项、报的什么错，停下。
- 下载中断：可以原样重跑一次第 4 步；还不行就停下汇报。

## 汇报（写在本文件最后，加一节“## 结果”）

1. 每一步做了什么、结果（第 5 步每一条单独写）。
2. 实际用的配置项名字（第 2 步核对的结果）。
3. 改了哪些文件（应该只有 `bringup/ams_test/platformio.ini`），贴 `git diff platformio.ini`。
4. 下载了什么、放在哪、多大：`du -sh ~/.platformio` 开始前和结束后各多少，新增了 `~/.platformio/packages/` 下哪些目录。
5. 还有没有后台进程在跑（应该没有）。
