// 来自 waveshare_demo/Arduino/examples/LVGL_Arduino/I2C_Driver.cpp，未改初始化序列和时序
// 改动：printf -> Serial.printf（例程 printf 走 UART0，这块板只插 USB 看不见）；代码逻辑未改。
#include "I2C_Driver.h"                    
#include "logtee.h"   // 日志同时从 USB 口和 UART 口出（要放在所有 include 后面）

void I2C_Init(void) {
  Wire.begin( I2C_SDA_PIN, I2C_SCL_PIN);                       
}
// 寄存器地址为 8 位的
bool I2C_Read(uint8_t Driver_addr, uint8_t Reg_addr, uint8_t *Reg_data, uint32_t Length)
{
  Wire.beginTransmission(Driver_addr);
  Wire.write(Reg_addr); 
  if ( Wire.endTransmission(true)){
    Serial.printf("The I2C transmission fails. - I2C Read\r\n");
    return -1;
  }
  Wire.requestFrom(Driver_addr, Length);
  for (int i = 0; i < Length; i++) {
    *Reg_data++ = Wire.read();
  }
  return 0;
}
bool I2C_Write(uint8_t Driver_addr, uint8_t Reg_addr, const uint8_t *Reg_data, uint32_t Length)
{
  Wire.beginTransmission(Driver_addr);
  Wire.write(Reg_addr);       
  for (int i = 0; i < Length; i++) {
    Wire.write(*Reg_data++);
  }
  if ( Wire.endTransmission(true))
  {
    Serial.printf("The I2C transmission fails. - I2C Write\r\n");
    return -1;
  }
  return 0;
}