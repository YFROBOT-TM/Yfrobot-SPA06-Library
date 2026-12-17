/**************************************************************************
   Yfrobot_SPA06_Altitude.ino

   YFROBOT / IntelliFun 气压传感器（SPA06-003）
   示例 3：高级使用——气压、温度与相对高度（带平滑与基准校准）

   功能
   - 开机先连续采样 10 次（间隔 200 ms）取平均作为基准气压，
     把当前位置定义为相对高度 0 m，避免单次噪声把基准设偏。
   - 使用一阶低通（EMA）对气压做平滑，抑制 ±0.03 hPa 级别的读数抖动。
   - 每秒打印气压、温度与相对高度。
   - 串口发送字符 'r' 可把当前位置重新设为 0 m。

   说明
   - 高度为“相对高度估计”，不是绝对海拔。
     相对高度公式：h = 44330 × (1 − (P / P0)^(1/5.255))，P0 为基准气压。
   - 1 hPa 约等效 8.4 m 高度；传感器自身噪声约 ±0.03 hPa（±0.25 m），
     所以相对高度出现 0.1~0.4 m 的小幅波动属于正常现象，
     做实验时建议以 1 m 以上的变化（上下楼层、升降）作为有效结果。
   - 测量绝对海拔需要已知当地海平面气压，可用 calcSeaLevelPressure() 反推。

   硬件    : Arduino UNO R3
   接线    : 模块 G   -> UNO GND
             模块 V   -> UNO 5V
             模块 SDA -> UNO A4
             模块 SCL -> UNO A5
   库文件  : Yfrobot_SPA06
   串口    : 115200

   版本    : V1.1  2026-12-17
 **************************************************************************/
#include <Wire.h>
#include <Yfrobot_SPA06.h>

#define BASE_SAMPLE_COUNT 10      // 开机取平均的样本数
#define BASE_SAMPLE_MS    200     // 采样间隔（ms）
#define EMA_ALPHA         0.3f    // 低通系数（0~1），越小越平滑、响应越慢

Yfrobot_SPA06 spa06;

float baseHpa   = 0.0f;   // 基准气压（开机位置），hPa
float smoothHpa = 0.0f;   // 平滑后的气压，hPa
bool  smoothReady = false;

/* 连续采样 n 次取平均，失败返回 false */
bool sampleAverage(uint8_t n, uint16_t intervalMs, float &avgHpa)
{
  float sum = 0.0f;
  uint8_t okCount = 0;

  for (uint8_t i = 0; i < n; i++) {
    float h = 0.0f, c = 0.0f;
    if (spa06.readPressureTemperatureHpa(h, c)) {
      sum += h;
      okCount++;
    }
    delay(intervalMs);
  }

  if (okCount == 0) return false;
  avgHpa = sum / (float)okCount;
  return true;
}

void setup()
{
  Serial.begin(115200);
  while (!Serial) {
    ;
  }
  Serial.println(F("IntelliFun SPA06-003 altitude demo"));

  if (!spa06.begin(SPA06_ADDR_DEFAULT)) {
    Serial.println(F("SPA06-003 init failed. Check wiring or run Yfrobot_SPA06_Scan."));
    while (1) {
      delay(1000);
    }
  }

  // 开机稳定采样，取平均作为基准
  Serial.println(F("Sampling base pressure, keep sensor still..."));
  if (!sampleAverage(BASE_SAMPLE_COUNT, BASE_SAMPLE_MS, baseHpa)) {
    baseHpa = 1013.25f;
    Serial.println(F("Base sample failed, use 1013.25 hPa as base."));
  } else {
    Serial.print(F("Base pressure: "));
    Serial.print(baseHpa, 2);
    Serial.println(F(" hPa (current height = 0.00 m)"));
  }

  smoothHpa = baseHpa;
  smoothReady = true;
  Serial.println(F("Send 'r' to reset base pressure (set current height = 0 m)."));
}

void loop()
{
  // 串口命令：'r' 重新校准基准
  if (Serial.available() > 0) {
    char ch = Serial.read();
    while (Serial.available() > 0) {
      Serial.read();   // 清空多余字符
    }
    if (ch == 'r' || ch == 'R') {
      baseHpa = smoothHpa;
      Serial.print(F("Base pressure updated: "));
      Serial.print(baseHpa, 2);
      Serial.println(F(" hPa"));
    }
  }

  float hPa = 0.0f, c = 0.0f;
  if (spa06.readPressureTemperatureHpa(hPa, c)) {
    // 一阶低通平滑（EMA）
    if (!smoothReady) {
      smoothHpa = hPa;
      smoothReady = true;
    } else {
      smoothHpa = smoothHpa + EMA_ALPHA * (hPa - smoothHpa);
    }

    float alt = Yfrobot_SPA06::calcAltitude(smoothHpa * 100.0f, baseHpa * 100.0f);

    Serial.print(F("Pressure: "));
    Serial.print(smoothHpa, 2);
    Serial.print(F(" hPa\tTemp: "));
    Serial.print(c, 2);
    Serial.print(F(" C\tRelative altitude: "));
    Serial.print(alt, 2);
    Serial.println(F(" m"));
  } else {
    Serial.println(F("Read failed."));
  }

  delay(1000);
}
