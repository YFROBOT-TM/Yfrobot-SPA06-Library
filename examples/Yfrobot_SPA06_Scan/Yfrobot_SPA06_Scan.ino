/**************************************************************************
   Yfrobot_SPA06_Scan.ino

   YFROBOT / IntelliFun 气压传感器（SPA06-003）
   示例 1：接线扫描与模块信息打印（只做检查，不做循环测量）

   用途
   - 确认模块是否接好：扫描 I2C 总线，自动尝试 0x77 / 0x76 两个地址。
   - 打印模块身份与状态：ID 寄存器、关键配置寄存器、MEAS_CFG 状态位。
   - 打印 21 字节校准系数与 kP / kT 缩放因子。
   - 打印一次测量样本（含 Praw / Traw），确认传感器能正常出数。

   数据含义
   - Praw 是气压通道的 24 位 ADC 原始值，Traw 是温度通道的 24 位 ADC 原始值，
     Pressure 是补偿后的物理气压，单位是 hPa，Temperature 是补偿后的环境温度值，单位 ℃

   硬件    : Arduino UNO R3
   接线    : 模块 G   -> UNO GND
             模块 V   -> UNO 5V
             模块 SDA -> UNO A4
             模块 SCL -> UNO A5
   库文件  : Yfrobot_SPA06
   串口    : 115200

   排查提示
   - 扫描不到任何地址：检查 5V/GND、SDA(A4)/SCL(A5) 是否接反或虚接。
   - 扫描到 0x77 但 ID 不是 0x11：模块可能不是 SPA06-003，或总线干扰。
   - ID 正常但 Sample 打印失败：检查模块气孔是否堵塞、供电是否稳定。

   版本    : V1.1  2026-12-17
 **************************************************************************/
#include <Wire.h>
#include <Yfrobot_SPA06.h>

Yfrobot_SPA06 spa06;

uint8_t sensorAddr = 0;      // 实际通信地址
bool    sensorReady = false; // 初始化和单次采样是否成功

/* 直接读一个寄存器（仅用于本示例打印原始寄存器值） */
uint8_t readRegRaw(uint8_t addr, uint8_t reg)
{
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return 0xFF;
  if (Wire.requestFrom(addr, (uint8_t)1) != 1) return 0xFF;
  return Wire.read();
}

/* 以十六进制 + 二进制形式打印一个寄存器 */
void printRegBin(const char *name, uint8_t val)
{
  Serial.print(F("  "));
  Serial.print(name);
  Serial.print(F(" = 0x"));
  if (val < 0x10) Serial.print('0');
  Serial.print(val, HEX);
  Serial.print(F("  ["));
  for (int8_t b = 7; b >= 0; b--) {
    Serial.print((val >> b) & 1);
  }
  Serial.println(F("]"));
}

/* 扫描 I2C 总线 */
void scanI2C()
{
  Serial.println(F("---- I2C scan ----"));
  uint8_t found = 0;
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.print(F("  Found device at 0x"));
      if (addr < 16) Serial.print('0');
      Serial.println(addr, HEX);
      found++;
    }
  }
  if (found == 0) {
    Serial.println(F("  No I2C device found. Check wiring!"));
  }
  Serial.println();
}

void setup()
{
  Serial.begin(115200);
  while (!Serial) {
    ;
  }

  Serial.println(F("=== IntelliFun SPA06-003 Scan ==="));
  Serial.println(F("Wiring: G->GND  V->5V  SDA->A4  SCL->A5"));
  Serial.println();

  Wire.begin();
  scanI2C();

  // 找到 0x77 / 0x76 中实际存在的那个地址
  uint8_t candidates[2] = { SPA06_ADDR_DEFAULT, SPA06_ADDR_ALT };
  for (uint8_t i = 0; i < 2; i++) {
    Wire.beginTransmission(candidates[i]);
    if (Wire.endTransmission() == 0) {
      if (sensorAddr == 0) sensorAddr = candidates[i];
    }
  }

  if (sensorAddr == 0) {
    Serial.println(F("[FAIL] No SPA06-003 address (0x77/0x76) found."));
    Serial.println(F("Check power (5V/GND) and I2C pins (SDA=A4, SCL=A5)."));
    return;
  }

  // 原始 ID 寄存器（不依赖库初始化）
  uint8_t id = readRegRaw(sensorAddr, SPA06_REG_ID);
  Serial.print(F("---- Device ID @0x"));
  Serial.print(sensorAddr, HEX);
  Serial.println(F(" ----"));
  Serial.print(F("  ID(0x0D) = 0x"));
  if (id < 0x10) Serial.print('0');
  Serial.print(id, HEX);
  Serial.print(F("  REV_ID="));
  Serial.print((id >> 4) & 0x0F);
  Serial.print(F("  PROD_ID="));
  Serial.println(id & 0x0F);
  if ((id & 0x0F) != 0x01) {
    Serial.println(F("  [WARN] PROD_ID != 1, chip may not be SPA06-003."));
  }
  Serial.println();

  // 库初始化：校验 ID、软复位、读系数、默认配置、启动后台测量
  sensorReady = spa06.begin(sensorAddr, Wire);

  if (!sensorReady) {
    Serial.println(F("[FAIL] SPA06-003 init failed."));
    Serial.println(F("Check wiring and module address; rerun after fixing."));
    return;
  }
  Serial.println(F("[ OK ] SPA06-003 init OK, background measurement started."));
  Serial.println();

  // 关键寄存器（初始化后的实际值）
  Serial.println(F("---- Registers ----"));
  uint8_t prs_cfg = readRegRaw(sensorAddr, SPA06_REG_PRS_CFG);
  uint8_t tmp_cfg = readRegRaw(sensorAddr, SPA06_REG_TMP_CFG);
  uint8_t meas    = readRegRaw(sensorAddr, SPA06_REG_MEAS_CFG);
  uint8_t cfg     = readRegRaw(sensorAddr, SPA06_REG_CFG_REG);
  uint8_t int_sts = readRegRaw(sensorAddr, SPA06_REG_INT_STS);
  uint8_t fifo    = readRegRaw(sensorAddr, SPA06_REG_FIFO_STS);

  printRegBin("PRS_CFG ", prs_cfg);
  Serial.print(F("          PM_RATE="));
  Serial.print((prs_cfg >> 4) & 0x0F);
  Serial.print(F("  PM_PRC="));
  Serial.println(prs_cfg & 0x0F);

  printRegBin("TMP_CFG ", tmp_cfg);
  Serial.print(F("          TMP_RATE="));
  Serial.print((tmp_cfg >> 4) & 0x0F);
  Serial.print(F("  TMP_PRC="));
  Serial.println(tmp_cfg & 0x0F);

  printRegBin("MEAS_CFG", meas);
  Serial.print(F("          COEF_RDY="));
  Serial.print((meas & SPA06_MEAS_COEF_RDY) ? 1 : 0);
  Serial.print(F(" SENSOR_RDY="));
  Serial.print((meas & SPA06_MEAS_SENSOR_RDY) ? 1 : 0);
  Serial.print(F(" TMP_RDY="));
  Serial.print((meas & SPA06_MEAS_TMP_RDY) ? 1 : 0);
  Serial.print(F(" PRS_RDY="));
  Serial.print((meas & SPA06_MEAS_PRS_RDY) ? 1 : 0);
  Serial.print(F(" MODE="));
  Serial.println(meas & 0x07);

  printRegBin("CFG_REG ", cfg);
  Serial.print(F("          P_SHIFT="));
  Serial.print((cfg & SPA06_CFG_P_SHIFT) ? 1 : 0);
  Serial.print(F(" T_SHIFT="));
  Serial.print((cfg & SPA06_CFG_T_SHIFT) ? 1 : 0);
  Serial.print(F(" FIFO_EN="));
  Serial.println((cfg & SPA06_CFG_FIFO_EN) ? 1 : 0);

  printRegBin("INT_STS ", int_sts);
  printRegBin("FIFO_STS", fifo);
  Serial.println();

  // 校准系数
  spa06.printCoefficients(Serial);
  Serial.println();

  // 一次采样验证（同时打印原始值，便于核对补偿计算）
  Serial.println(F("---- Test sample ----"));
  float hPa = 0.0f, c = 0.0f;
  int32_t pRaw = 0, tRaw = 0;

  if (spa06.readPressureTemperatureHpa(hPa, c)) {
    Serial.print(F("  Pressure = "));
    Serial.print(hPa, 2);
    Serial.print(F(" hPa,  Temperature = "));
    Serial.print(c, 2);
    Serial.println(F(" C"));

    if (spa06.readRawPressure(pRaw) && spa06.readRawTemperature(tRaw)) {
      Serial.print(F("  Praw = "));
      Serial.print(pRaw);
      Serial.print(F("\tTraw = "));
      Serial.println(tRaw);
    }

    Serial.println(F("  [ OK ] Measurement works."));
  } else {
    Serial.println(F("  [FAIL] Read timeout, sensor not producing data."));
    Serial.println(F("  Check sensor vent hole and 3.3V/5V supply stability."));
  }

  Serial.println();
  Serial.println(F("Scan finished. Upload Yfrobot_SPA06_Basic for normal use."));
}

void loop()
{
  // 本示例只做一次扫描检查，不循环采集
  delay(1000);
}
