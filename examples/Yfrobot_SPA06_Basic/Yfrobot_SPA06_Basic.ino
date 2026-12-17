/**************************************************************************
   Yfrobot_SPA06_Basic.ino

   YFROBOT / IntelliFun 气压传感器（SPA06-003）
   示例 2：基础使用——串口打印气压与温度

   功能
   - 上电初始化传感器（默认地址 0x77）。
   - 每秒读取一次，串口打印气压（hPa）与温度（℃）。
   - 适合课堂入门 / 连续观察，不需要了解寄存器细节。

   说明
   - 1 hPa = 100 Pa = 0.1 kPa；标准大气压约 1013.25 hPa。
   - 气压读数有约 ±0.03 hPa 的噪声，属正常现象，多次读数会围绕真实值小幅波动。
   - 接线或初始化异常时，请先运行 Yfrobot_SPA06_Scan 排查。

   硬件    : Arduino UNO R3
   接线    : 模块 G   -> UNO GND
             模块 V   -> UNO 5V
             模块 SDA -> UNO A4
             模块 SCL -> UNO A5
   库文件  : Yfrobot_SPA06（放到 Arduino libraries 目录，或通过「添加 .ZIP 库」导入）
   串口    : 115200

   版本    : V1.1  2026-12-17
 **************************************************************************/
#include <Wire.h>
#include <Yfrobot_SPA06.h>

Yfrobot_SPA06 spa06;

void setup()
{
  Serial.begin(115200);
  while (!Serial) {
    ;   // 等待串口
  }
  Serial.println(F("IntelliFun SPA06-003 basic demo"));

  if (!spa06.begin(SPA06_ADDR_DEFAULT)) {
    Serial.println(F("SPA06-003 init failed. Check wiring or run Yfrobot_SPA06_Scan."));
    while (1) {
      delay(1000);
    }
  }

  Serial.print(F("ID = 0x"));
  Serial.println(spa06.readId(), HEX);
  Serial.println(F("Init OK. Pressure: hPa, Temperature: C"));
}

void loop()
{
  float hPa = 0.0f;
  float c   = 0.0f;

  if (spa06.readPressureTemperatureHpa(hPa, c)) {
    Serial.print(F("Pressure: "));
    Serial.print(hPa, 2);
    Serial.print(F(" hPa"));
    Serial.print(F("\tTemperature: "));
    Serial.print(c, 2);
    Serial.println(F(" C"));
  } else {
    Serial.println(F("Read failed."));
  }

  delay(1000);
}
