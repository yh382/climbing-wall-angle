// bringup/lcd_test/src/main.cpp
// 只验证“板子 + 工具链 + 屏能亮”，不是正式固件（见 BRINGUP_PLAN.md 第 4 节）。
// 屏幕初始化序列、时序、脚位全部来自微雪例程，
// 见同目录 Display_ST7701.h/.cpp、TCA9554PWR.*、I2C_Driver.* 的文件头注释。
#include <Arduino.h>
#include <Wire.h>
#include "esp_heap_caps.h"
#include "esp_idf_version.h"
#include "esp_lcd_panel_ops.h"

#include "Display_ST7701.h"   // 拷自 waveshare_demo/Arduino/examples/LVGL_Arduino/
#include "TCA9554PWR.h"
#include "I2C_Driver.h"

static const int W = ESP_PANEL_LCD_WIDTH;    // 480
static const int H = ESP_PANEL_LCD_HEIGHT;   // 480
static uint16_t *fb = nullptr;
static uint32_t frameNo = 0;

static inline uint16_t c565(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((uint16_t)(r & 0xF8) << 8) | ((uint16_t)(g & 0xFC) << 3) | (b >> 3));
}

static void fillScreen(uint16_t c) {
  for (int i = 0; i < W * H; ++i) fb[i] = c;
}

static void pushFrame(const char *name) {
  esp_lcd_panel_draw_bitmap(panel_handle, 0, 0, W, H, fb);
  ++frameNo;
  Serial.printf("frame ok %lu (%s)\n", (unsigned long)frameNo, name);
}

static void vbar(int x0, int x1, uint16_t c) {   // x0 含，x1 不含
  for (int y = 0; y < H; ++y)
    for (int x = x0; x < x1; ++x) fb[y * W + x] = c;
}

// 检查图：竖向八色彩条 + 贴最外圈 1 px 白框 + 正中白十字
static void checkImage() {
  static const uint16_t bars[8] = {0xFFFF, 0xFFE0, 0x07FF, 0x07E0,
                                   0xF81F, 0xF800, 0x001F, 0x0000};
  const int bw = W / 8;
  for (int i = 0; i < 8; ++i) vbar(i * bw, (i == 7) ? W : (i + 1) * bw, bars[i]);

  for (int x = 0; x < W; ++x) { fb[x] = 0xFFFF; fb[(H - 1) * W + x] = 0xFFFF; }
  for (int y = 0; y < H; ++y) { fb[y * W] = 0xFFFF; fb[y * W + W - 1] = 0xFFFF; }

  const int cx = W / 2, cy = H / 2;
  for (int d = -40; d < 40; ++d)
    for (int t = -1; t <= 1; ++t) {
      int x = cx + d, y = cy + t;
      if (x >= 0 && x < W && y >= 0 && y < H) fb[y * W + x] = 0xFFFF;
      int x2 = cx + t, y2 = cy + d;
      if (x2 >= 0 && x2 < W && y2 >= 0 && y2 < H) fb[y2 * W + x2] = 0xFFFF;
    }
}

// 开机信息。每轮（12 帧）也重印一次：这块板用 USB CDC，主机接上/重插时
// 端口会重枚举，第一次打印很容易来不及读到，重印是为了抓日志。
static void printBanner() {
  Serial.println();
  Serial.println("=== yanu bringup: lcd_test ===");
  Serial.printf("chip      : %s rev %d, %d core(s), %lu MHz\n",
                ESP.getChipModel(), ESP.getChipRevision(), ESP.getChipCores(),
                (unsigned long)getCpuFrequencyMhz());
  Serial.printf("flash     : %lu bytes\n", (unsigned long)ESP.getFlashChipSize());
  Serial.printf("psram     : %lu bytes (free %lu)\n",
                (unsigned long)ESP.getPsramSize(), (unsigned long)ESP.getFreePsram());
  Serial.printf("heap      : %lu bytes (free %lu)\n",
                (unsigned long)ESP.getHeapSize(), (unsigned long)ESP.getFreeHeap());
  Serial.printf("arduino   : %s\n", ESP_ARDUINO_VERSION_STR);
  Serial.printf("idf       : %s\n", esp_get_idf_version());
}

static const uint16_t SOLIDS[5] = {0xF800, 0x07E0, 0x001F, 0xFFFF, 0x0000};
static const char *const SOLID_NAMES[5] = {"red", "green", "blue", "white", "black"};

void setup() {
  // 1. 开机第一件事：背光关掉（PLAN.md 写的是 GPIO6 拉低）
  pinMode(LCD_Backlight_PIN, OUTPUT);
  digitalWrite(LCD_Backlight_PIN, LOW);

  Serial.begin(115200);
  for (int i = 0; i < 500 && !Serial; ++i) delay(10);

  printBanner();

  // 2. I2C + 扩展芯片（照例程 Driver_Init，去掉本测试用不到的驱动）
  I2C_Init();
  delay(120);
  Wire.beginTransmission(TCA9554_ADDRESS);
  Serial.printf("tca9554   : %s\n", Wire.endTransmission() == 0 ? "present @0x20" : "NOT FOUND @0x20");
  TCA9554PWR_Init(0x00);          // 照例程：全部当输出
  Set_EXIO(EXIO_PIN8, Low);       // 照例程初值

  // 3. 屏幕（ST7701_Reset + ST7701_Init + Backlight_Init(0)）
  LCD_Init();

  fb = (uint16_t *)heap_caps_malloc((size_t)W * H * 2, MALLOC_CAP_SPIRAM);
  if (!fb) {
    Serial.println("fb        : PSRAM 分配失败，停止");
    while (1) delay(1000);
  }
  Serial.printf("fb        : %p (%d x %d RGB565, in PSRAM)\n", (void *)fb, W, H);

  // 4. 第一帧画好后才开背光
  fillScreen(SOLIDS[0]);
  pushFrame(SOLID_NAMES[0]);
  Set_Backlight(100);
  Serial.println("backlight : 100%");
  delay(2000);
}

void loop() {
  for (int i = 0; i < 5; ++i) {
    fillScreen(SOLIDS[i]);
    pushFrame(SOLID_NAMES[i]);
    delay(2000);
  }
  checkImage();
  pushFrame("check");
  delay(2000);
  printBanner();
}
