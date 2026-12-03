# 攀岩墙角度牌 · climbing-wall-angle

**English summary** — Wireless angle display for adjustable climbing training walls (Kilter / Tension style boards and spray walls). A small ESP32-C3 + MPU6050 box on the back of each wall measures its tilt and sends it over ESP-NOW to a 2.8" round touch screen (Waveshare ESP32-S3-Touch-LCD-2.8C). When the wall is being adjusted the screen fades in and shows the live angle; when nothing happens it shows a quiet clock, or the song currently playing on a paired iPhone (Apple Media Service over BLE, no app needed). Everything is configured on the screen itself: brightness, Wi‑Fi (scan a QR code with your phone), phone pairing, zeroing, when the screen stays on. It **only displays** the angle — it never controls the wall. Firmware: PlatformIO / Arduino-ESP32. Enclosures: 3D-printable STL + STEP/DXF for a CNC wooden ring. Docs and code comments are in Chinese.

---

在可调角度的攀岩训练墙（K 板、T 板、spray wall）背面各贴一个小传感器盒，量墙的倾角，无线传到墙外的圆形小屏上。调墙的时候屏幕亮起显示实时角度；平时显示一个安静的时钟，或者 iPhone 正在放的歌。**只显示，不控制墙。**

**成品实拍**——屏上显示两面墙的实时角度（K 板 15°、T 板 24°）：

![成品角度显示](docs/images/build-angle.jpg)

![角度画面的四种风格](docs/images/angle-styles.png)

| 两面墙一起调（屏 1：K、T） | 放歌时（不用装 App） |
|---|---|
| ![两行](docs/images/angle-dual.png) | ![音乐](docs/images/music.png) |

| 屏上就能设置 | 没事的时候：树影时钟 |
|---|---|
| ![设置页](docs/images/settings.png) | ![闲时](docs/images/idle-clock.png) |

> 上面第一张是成品实拍；其余是电脑上用同一份画图代码出的效果图（`bringup/design/`），和屏上一模一样。

## 它能做什么

- **实时角度**：传感器盒每秒发 10 次角度，屏上整数显示、带刻度弧和墙的示意。实测（桌面，对照 iPhone 水平仪）只归零、不校准时 10°–80° 误差 ≤ 0.4°。
- **分得清“在调墙”和“有人在爬”**：只有离开停的位置 > 1.5°、并且朝一个方向匀速变 2 秒以上才切到角度画面；有人发力晃、挂上去把墙压弯都不切（电脑上 1500 组随机“压弯 + 晃动”零误判）。
- **一块屏管两面墙**：屏 1 同时管 K、T 两块板，两块都有信号时上下两行显示；屏 2 管 spray wall。三个传感器烧同一份程序，谁归谁只在屏的 `board.h` 里写。
- **iPhone 正在放的歌**：通过苹果的 AMS（蓝牙），不用装 App。歌名、歌手、播放进度环，背景是慢慢流动的模糊专辑封面（联网查）。墙一动就让位给角度。
- **全部在屏上设置**（长按 3 秒进）：三档亮度、换 Wi‑Fi（屏上出二维码，手机扫码后在网页里选网络）、配对 / 忘记手机（直接在 iPhone 的“设置 → 蓝牙”里配）、角度归零、亮屏规则（暂停放歌后、墙停下后各亮多久，没歌时显示时钟还是黑屏）、角度风格。
- **装上去不打孔**：屏的外框用背胶 + 磁吸，传感器盒用 VHB 泡棉胶。

## 怎么连起来

```
K 板传感器盒 ──┐
               ├── ESP-NOW（点名发给屏，屏回执，丢了自动重发）──▶ 屏 1（K + T）
T 板传感器盒 ──┘
spray wall 传感器盒 ─────────── 同上 ────────────────────────▶ 屏 2（S）

传感器盒 = ESP32-C3 SuperMini + GY-521（MPU6050），4 根杜邦线
屏       = 微雪 ESP32-S3-Touch-LCD-2.8C（480×480 圆屏，触控），不用接线
```

- 屏连店里的 Wi‑Fi（查封面、对时间），所以信道跟着路由器走。屏每 200 ms 广播一次“我在这个信道，我要哪几个传感器”，传感器挨个信道听，听到名单里有自己就停在那个信道、点名发给那块屏。路由器换了信道也会自己重新找。
- 数据包格式、CRC、名单都在 `bringup/ams_test/src/link.h`，屏和传感器共用。

## 要买什么

| 东西 | 数量 | 说明 |
|---|---|---|
| 微雪 ESP32-S3-Touch-LCD-2.8C | 2 | 触控版，16 MB Flash + 8 MB PSRAM |
| ESP32-C3 SuperMini | 3 | 排针焊好 |
| GY-521（MPU6050） | 3 | 排针焊好 |
| 杜邦线 母对母 10 cm | 12 | 每盒 4 根 |
| 5V USB 充电头 + 线 | 5 | 屏那 2 根直线 USB-C 就行（前圈 -45° 有直插窗）|
| Ø5×2 mm 钕铁硼磁铁 | 8 / 屏 | 外框磁吸用（木框版另要 Ø3×2 ×12） |
| 3M VHB 泡棉胶、3M 高曼无痕胶条、502 | 少量 | 贴传感器盒、贴底座、粘磁铁 |

两块屏 + 三套传感器大约 ¥500（2026 年底价格，不含外框材料）。详细规格和理由见 [PLAN.md](PLAN.md) 的“采购”。

**传感器接线**：GY-521 VCC → C3 的 3V3（板上印 3.3），GND → GND（印 G），SDA → GPIO4，SCL → GPIO5；XDA、XCL、AD0、INT 不接。**别接 5V。**

## 外壳（3D 打印）

![V7 打印版](docs/images/enclosure-v7.png)

| 装好的正面 | 背面：屏贴在后座上，板子在背腔里 |
|---|---|
| ![正面](docs/images/build-front.jpg) | ![背面](docs/images/build-back.jpg) |

| 文件夹 | 是什么 |
|---|---|
| `enclosure/6-V7-打印两件式/` | **推荐**。前圈拧上去挡屏的黑边，后座吸在墙上的底座上 |
| `enclosure/7-V7-木框版/` | 同一套结构，看得见的前圈换成实木圈（STEP / DXF / 图纸给木工厂 CNC） |
| `enclosure/8-传感器盒/` | 传感器盒（盒体 + 盒盖），K、T、S 各打一套 |
| `enclosure/src/` | 生成这些模型的脚本（Blender `bpy` + 自写的 STEP / DXF / 图纸输出） |

每个文件夹里的 `说明.txt` 写了材料（推荐 PETG-CF）、摆放、切片参数、要买的磁铁胶条和安装步骤。STL 单位 mm，1:1，孔不用补偿。

打印件都在装好以后看不见的一面刻了 **YANU** 水印（深 0.4 mm）。改了建模脚本重新出 STL 以后，跑一次 `blender -b --factory-startup -P enclosure/src/watermark.py` 再刻上。

**安装要点**：传感器盒贴在墙的**活动骨架**上（不是面板，也不是推杆），盒盖上的箭头和墙的转轴平行；VHB 加扎带，不能晃，松动会直接变成角度误差。屏放在坠落区以外、有插座的地方。装好后进设置“归零”（墙竖直时点）。

## 编译和烧录

用 [PlatformIO](https://platformio.org/)。平台版本写死在各个 `platformio.ini` 里（pioarduino 55.03.312-1 = Arduino-ESP32 3.3.12 / ESP-IDF 5.5.5），不要换。

```bash
# 屏（同一份程序，两个编译环境）
cd bringup/ams_test
cp src/wifi_secrets.example.h src/wifi_secrets.h      # 填上店里的 Wi‑Fi（也可以不填，以后在屏上扫码换）
pio run -e screen1 -t upload --upload-port <屏 1 的串口>   # 屏 1：K、T
pio run -e ams_test -t upload --upload-port <屏 2 的串口>  # 屏 2：spray wall

# 传感器（三个烧同一份）
cd ../sensor_sim
pio run -t upload --upload-port <C3 的串口>
```

**字库**：屏上的中文字是单独一个分区（0x610000，约 8.6 MB），第一次烧屏或者界面加了新字以后要写一次：

```bash
# 字体：思源黑体 / Noto Sans SC Light（SIL OFL），下载 NotoSansSC-Light.otf 放到 bringup/fonts/
cd bringup/ams_test
python3 tools/make_font.py ../fonts/NotoSansSC-Light.otf data/fonts.bin 42b 34 150d 170d 96d 24u 160dh
esptool --chip esp32s3 --port <屏的串口> -b 921600 write_flash 0x610000 data/fonts.bin
```

**谁归谁**：传感器烧好后串口每 2 秒打印一次 `sensor MAC …`，把三个号填进 `bringup/ams_test/src/board.h` 的 `SENSOR_K / SENSOR_T / SENSOR_S`，重新烧两块屏。盒子外面写上 K、T、S 和号，对上了再装。

**两个坑**：
- 烧完 S3 有时停在下载模式，拔插一次 USB 就好。
- 屏画面错位（“圆被顶起来”）+ 横线闪：是屏幕从 PSRAM 取画面时被别的读写挤了。程序已经放慢刷新（`LCD_PCLK_MHZ`，屏 2 用 12 MHz）。有的板子余量更小（我们的屏 1 闪存厂商号 0x20，要 10 MHz），新板子遇到这个先在 `platformio.ini` 里调这个数。

**串口命令**（屏，115200）：`z` 归零（从头来）、`aK20` = K 板现在是 20°（加一个校准点，`a20` 是最近动过的那面墙）、`l` 列出校准点、`r` 清校准、`W` 清掉存着的 Wi‑Fi、`w` 临时断 / 连 Wi‑Fi、`p` 开配对、`c` 清配对、`d` 演示调角度、`k` 白平衡校色卡。

## 目录

| 路径 | 内容 |
|---|---|
| `bringup/ams_test/` | **屏的程序**（名字是历史原因，现在就是正式在用的版本）。`src/main.cpp` 主循环；`board.h` 谁归谁；`link.h` 数据包；`move_detect.h` 判断墙在调；`lag_comp.h` 在调时补传感器 1 秒平均的滞后；`angle_style.h`、`idle_view.h`、`settings_view.h`、`music_view.h` 画面；`ble_hid.*`、`ams_parse.h` iPhone 蓝牙；`wifi_setup.*` 扫码换 Wi‑Fi；`cover.*` 查封面 |
| `bringup/ams_test/host/` | 电脑上跑的测试（数据包、墙在调的判断、补滞后和数字跳点、校准、歌名匹配），`clang++ -std=c++17 host/test_move.cpp && ./a.out` |
| `bringup/sensor_sim/` | **传感器的程序**。`src/tilt.h` 加速度 → 角度（带电脑测试 `host/test_tilt.cpp`）；没接 GY-521 时发模拟的墙，方便只测无线 |
| `bringup/design/` | 效果图：电脑上用和屏上同一份画图代码出图，先挑样式再烧（`make_sheet.py` 拼大图） |
| `bringup/lcd_test/`、`c3_test/` | 最早的点亮测试 |
| `enclosure/` | 外壳模型，见上 |
| `PLAN.md` | 开发计划和一路踩过的坑（写给自己看的工作记录，有些早期设想后来改了，以代码为准） |
| `bringup/BRINGUP_PLAN.md`、`bringup/ams_test/RESULT.md` | 点亮和 iPhone 读歌的可行性测试记录 |
| 根目录 `src/`、`include/`、`host/`、`platformio.ini` | **作废的第一版**（64×32 LED 点阵 + 485 倾角传感器），说明在 `docs/legacy/`，不要烧 |

## 第三方

- `bringup/*/src/Display_ST7701.*`、`TCA9554PWR.*`、`I2C_Driver.*` 改自[微雪官方例程](https://www.waveshare.net/wiki/ESP32-S3-Touch-LCD-2.8C)（ST7701S 初始化序列和时序原样保留，文件开头写了改了什么），版权归微雪。
- 屏上的字体由 [Noto Sans SC](https://fonts.google.com/noto/specimen/Noto+Sans+SC)（SIL Open Font License 1.1）生成，仓库里不带字体文件。
- MPU6050 寄存器以 TDK InvenSense 的 *MPU-6000/6050 Register Map* 为准（没放进仓库）。
- 二维码用 ESP-IDF 自带的 `espressif/qrcode` 组件。

## 安全

- **这个东西只读角度、只显示，不接墙的控制器、不发任何控制信号。** 调墙前请照常确认墙上墙下没人。
- 屏和传感器都用独立的 USB 充电头供电，不要从墙的推杆电源取电。线在转轴处留余量，把墙从最小角度走到最大角度确认不拉不夹。
- 装在高处的东西要固定牢；传感器盒不要装在承重骨架上钻孔。

## 协议

- 程序、脚本、文档：[MIT](LICENSE)
- 3D 模型（`enclosure/` 里的 STL / STEP / DXF / 图纸 / 效果图）：[CC BY 4.0](enclosure/LICENSE.md)，转载或改了再发请署名 **YANU**

Tensio Lab 的馆名和 logo 是攀岩馆自己的，代码里画的开机 logo 和角度风格可以照用、照改，但请别拿去冒充 Tensio Lab。
