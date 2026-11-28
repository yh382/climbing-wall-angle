# 圆屏界面参考 + 调性方向（2026-11-27 调研）

给用户早上看。上半部分是“别人怎么做的”，下半部分是“对我们意味着什么”和几个调性方向。来源链接都附在后面。

## 一、值得参考的圆屏（按和我们的接近程度排）

**跑在 ESP32 这类芯片上的**

1. **SmartKnob**（ESP32 + 240×240 圆屏的触感旋钮）：屏幕中间一个**大号细体数字**，外圈一个小圆点表示位置；拧过头时小点会像弹簧一样回弹。只有状态变了才重画。→ 和我们的角度方案 D 几乎一个思路，可以学它的“弹一下”。
2. **圆形黑胶 Spotify 显示器**（ESP32-S3 + 8 MB PSRAM，360×360）：封面当成黑胶唱片中间的标签在转，换歌时新封面从中心圆形展开（0.5 秒）。用三角函数查找表 + 定点数 + 两个核分工，跑到 **25–28 帧/秒**，作者说一半时间花在 PSRAM 读写上。→ 证明我们现在的 7–8 帧/秒还有很大提升空间，做法也现成。
3. **ThingPulse 的 Spotify 遥控**（方屏）：背景直接用**封面主色**，封面缓存在本地，界面和联网分在两个核。→ 主色背景是比模糊封面便宜得多的方案。
4. **M5Stack Dial 的社区固件**：没人用时自动关屏，或者退到一个极简时钟。
5. **LilyGO T-RGB 2.8 寸**：和我们同一种屏（480×480、ST7701S、GT911），官方有跑分例程，可以拿来定性能基线。
6. **Pebble Time Round 的圆屏设计指南**：
   - 边上留空；
   - 别在最边上画细环：要么画粗，要么往里收；
   - 内容居中；
   - 长字翻页，不要滚动，因为圆屏每行宽度不同，滚起来会一直重新换行。

**消费级产品（学设计语言）**

7. **Nest 温控器**：圆屏、480×480，和我们像素一样多。人在 6 米外它就亮屏显示**一个大数字**，走近了才显示细节。颜色只用一种表达状态（制冷蓝、制热红）。
8. **Wear OS / Pixel Watch 规范**：
   - 圆屏边距至少约 5%；
   - 会变的数字用**等宽数字**，不然会左右跳；
   - 常亮模式只点亮约 15% 的像素。
9. **Garmin 表盘规范**：每个页面定一个刷新预算，平时一分钟才刷一次，局部刷新也要很快做完。
10. **Nothing 的点阵设计**：用小圆点阵列做很克制的装饰。
11. **攀岩相关**：只找到 Walltopia 可调角度训练板自带的“角度控制触摸屏”（15°–70°），没找到值得学的岩馆数字标牌。也就是说，**这块屏在岩馆里基本没有先例**，有机会做出自己的样子。

## 二、拿这些对照我们的方案

| 原则 | 我们现在 | 建议 |
|---|---|---|
| 远处能看清：3 米外主数字字高约 25 mm，约 170 像素 | 角度 D/C 的数字 150–170 像素 ✅；A/B 偏小 | 角度主数字 ≥ 150 像素；B 的 96 像素只适合近看 |
| 一屏只讲一件事 | D、C 做到了；E 信息多 | 首选 D（或 C），E 当彩蛋 |
| 会变的数字用等宽 | 思源黑体的数字宽度不一样，角度从 38 变 39 时会轻微挪动 | 改成每个数字占固定宽度来排，容易改 |
| 圆环别贴边、别太细 | 进度环离边 12 像素、3 像素粗，偏贴边偏细 | 往里收到约 24 像素，加粗到 4–5 像素，上屏再看 |
| 重计算一首歌只做一次 | 模糊、取主色已经是每首歌做一次 ✅；但背景每帧还在扭动 | 可以保留，但学黑胶那个项目提速；或者 30 秒后让背景慢慢停下 |
| 动画有预算 | 背景一直在动（约 8 帧/秒） | 唤醒、换歌时动，平时更慢或静止 |
| 长字不滚动 | ✅ 两行 + “…” | 不变 |
| 待机就关背光 | ✅ 背光 0 | 不变 |
| 远看主信息、近看细节 | 没做 | 音乐页可以“远看是封面色块 + 大歌名，触摸后显示进度和歌手”，以后再说 |

## 三、Tensio Lab 的调性

**网上查不到这家馆**：官网、小红书、大众点评、公众号、Instagram 都没有收录，叫 Tensio 的都和攀岩无关。所以下面是从名字推出来的方向，**要用户给几张照片或 logo 才能定**。

“Tensio”是拉丁语的“张力”，“Lab”是实验室。可以往三个方向做，可以组合：

1. **实验室仪器感**：黑底、暖白、一种强调色；细刻度、小号等宽标注（比如 `S · 38.0°`、`SPRAY WALL / 11:42`），像一台精密测量仪器。方案 B、D 最贴这个方向。
2. **张力**：画面的主角是一根被拉紧的线（方案 C 的墙线）。调角度停下时，线和数字像弦一样轻轻弹一下再定住，借鉴 SmartKnob 的回弹。成本低：只在停下那一下多画几帧。
3. **馆里的材料**：强调色跟着馆的实际材料和 logo 走。现在用的是木色（250,199,117），如果馆里是混凝土 + 荧光岩点、或者有品牌色，就换成那个颜色。

**我的建议**：1 + 2 组合。黑底暖白、细刻度、等宽小标注，角度用 D 或 C，停下时“弦”回弹一下。强调色等看到馆的照片再定。

**需要用户提供**：
- 馆的 logo；
- 两三张室内照片（墙、岩点、灯光）；
- 有没有品牌色或常用字体；
- 屏 2 挂的那面 spray wall 周围是什么样子。

## 四、可以马上用到的技术点

- 背景提速：照黑胶项目的做法，三角函数改查找表、浮点改定点、合成拆到两个核，目标 15 帧/秒以上。
- 等宽数字：排版时每个数字按同一宽度排，数字视觉上居中。
- 进度环：往里收、加粗；或者像 SmartKnob 那样，只留一个沿环走的小点。
- 远近分层：以后如果加人体感应，可以做 Nest 那种远看、近看两层。

## 来源

- SmartKnob：https://github.com/scottbez1/smartknob（显示代码 firmware/src/display_task.cpp）
- X-Knob：https://github.com/SmallPond/X-Knob
- 圆形黑胶 Spotify 显示器：https://zenn.dev/saqoosha/articles/circular-spotify-vinyl-display
- now-playing-device：https://github.com/gxlabs/now-playing-device
- ThingPulse esp32-spotify-remote：https://github.com/ThingPulse/esp32-spotify-remote
- M5Dial 例程：https://components.espressif.com/components/espressif/m5dial/versions/3.1.0/examples/display_lvgl_demos ；ESPHome 组件：https://github.com/SmartHome-yourself/m5-dial-for-esphome
- LilyGO T-RGB：https://github.com/Xinyuan-LilyGO/LilyGo-T-RGB
- Waveshare 2.8C：https://www.waveshare.com/wiki/ESP32-S3-LCD-2.8C
- fbiego 表盘：https://github.com/fbiego/esp32-watchfaces
- Pebble 圆屏指南：https://developer.rebble.io/guides/design-and-interaction/in-the-round/ ，https://developer.rebble.io/guides/user-interfaces/round-app-ui/
- Nest：https://support.google.com/googlenest/answer/9230098 ，https://support.google.com/googlenest/answer/9259390
- Wear OS：https://developer.android.com/design/ui/wear/guides/foundations/adaptive-design ，https://developer.android.com/training/wearables/wff/ambient ，https://developer.android.com/design/ui/wear/guides/styles/typography/type-scale-tokens
- Garmin：https://developer.garmin.com/connect-iq/articles/user-experience-guidelines/Watch_Faces.html
- Apple watchOS：https://developer.apple.com/design/human-interface-guidelines/designing-for-watchos
- Nothing Glyph Matrix：https://9to5google.com/2025/07/01/heres-what-you-can-do-with-nothing-phone-3-new-glyph-matrix/
- Walltopia 可调板：https://cdn.walltopia.com/wp-content/uploads/20251210143429/Walltopia_Adjustable_Board_Frame_12x12_EUR-1.pdf
- 字高与视距：https://www.signs.com/blog/?p=16381 ，https://www.fhwa.dot.gov/publications/research/safety/15027/004.cfm
- Tensio Lab：搜了中英文、小红书、大众点评、抖音、公众号、知乎、B 站，均无结果
