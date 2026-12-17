/**************************************************************************
   Yfrobot_SPA06.cpp

   YFROBOT 气压传感器（SPA06-003）Arduino 库实现
   依据 SPA06-003 Datasheet Ver2.0

   版本 : V1.0.0  2026-12-17
 **************************************************************************/
#include "Yfrobot_SPA06.h"

/* 过采样率 -> 缩放因子（手册 Table 4）
   索引 = PRC 值：1x, 2x, 4x, 8x, 16x, 32x, 64x, 128x */
static const float SPA06_SCALE_FACTOR[8] = {
  524288.0f,   // 1x  (single)
  1572864.0f,  // 2x
  3670016.0f,  // 4x
  7864320.0f,  // 8x
  253952.0f,   // 16x (standard)
  516096.0f,   // 32x
  1040384.0f,  // 64x (high precision)
  2088960.0f   // 128x
};

Yfrobot_SPA06::Yfrobot_SPA06()
{
  _wire = &Wire;
  _addr = SPA06_ADDR_DEFAULT;
  _kP = SPA06_SCALE_FACTOR[SPA06_PRC_16X];
  _kT = SPA06_SCALE_FACTOR[SPA06_PRC_1X];
  _prsRate = SPA06_RATE_1HZ;
  _prsPrc  = SPA06_PRC_16X;
  _tmpRate = SPA06_RATE_1HZ;
  _tmpPrc  = SPA06_PRC_1X;
  _c0 = _c1 = 0;
  _c00 = _c10 = 0;
  _c01 = _c11 = _c20 = _c21 = _c30 = 0;
  _c31 = _c40 = 0;
}

/* ------------------------------ 底层读写 ------------------------------ */

bool Yfrobot_SPA06::writeReg(uint8_t reg, uint8_t val)
{
  _wire->beginTransmission(_addr);
  _wire->write(reg);
  _wire->write(val);
  return (_wire->endTransmission() == 0);
}

bool Yfrobot_SPA06::readRegs(uint8_t reg, uint8_t *buf, uint8_t len)
{
  if (len == 0 || buf == NULL) return false;

  _wire->beginTransmission(_addr);
  _wire->write(reg);
  if (_wire->endTransmission(false) != 0) {   // 不发送 STOP，使用重复起始
    return false;
  }

  uint8_t got = _wire->requestFrom(_addr, len);
  if (got != len) return false;

  for (uint8_t i = 0; i < len; i++) {
    buf[i] = _wire->read();
  }
  return true;
}

bool Yfrobot_SPA06::readReg(uint8_t reg, uint8_t &val)
{
  return readRegs(reg, &val, 1);
}

int32_t Yfrobot_SPA06::signExtend(int32_t value, uint8_t bits)
{
  int32_t mask = (int32_t)1 << (bits - 1);
  if (value & mask) {
    value = value - ((int32_t)1 << bits);
  }
  return value;
}

float Yfrobot_SPA06::scaleFactorOf(uint8_t prc)
{
  if (prc > 7) prc = 7;
  return SPA06_SCALE_FACTOR[prc];
}

/* ------------------------------ 复位与系数 ------------------------------ */

bool Yfrobot_SPA06::softReset()
{
  // SOFT_RST[3:0] 写 1001 触发软复位
  if (!writeReg(SPA06_REG_RESET, 0x09)) return false;
  delay(50);   // 手册：传感器就绪约 2ms，系数可读约 4ms，留足余量
  return true;
}

bool Yfrobot_SPA06::waitStatus(uint8_t mask, uint16_t timeoutMs)
{
  uint32_t t0 = millis();
  uint8_t status = 0;
  while ((millis() - t0) <= timeoutMs) {
    if (readReg(SPA06_REG_MEAS_CFG, status) && (status & mask) == mask) {
      return true;
    }
    delay(2);
  }
  return false;
}

bool Yfrobot_SPA06::readCoefficients()
{
  uint8_t b[SPA06_COEF_LEN];
  if (!readRegs(SPA06_REG_COEF, b, SPA06_COEF_LEN)) return false;

  // 手册 Table 10：
  // 0x10 c0[11:4] | 0x11 c0[3:0] + c1[11:8] | 0x12 c1[7:0]
  _c0  = signExtend(((int32_t)b[0] << 4) | (b[1] >> 4), 12);
  _c1  = signExtend((((int32_t)(b[1] & 0x0F)) << 8) | b[2], 12);

  // 0x13 c00[19:12] | 0x14 c00[11:4] | 0x15 c00[3:0] + c10[19:16] | 0x16 c10[15:8] | 0x17 c10[7:0]
  _c00 = signExtend(((int32_t)b[3] << 12) | ((int32_t)b[4] << 4) | (b[5] >> 4), 20);
  _c10 = signExtend((((int32_t)(b[5] & 0x0F)) << 16) | ((int32_t)b[6] << 8) | b[7], 20);

  // 16 bit 系数
  _c01 = signExtend(((int32_t)b[8]  << 8) | b[9],  16);
  _c11 = signExtend(((int32_t)b[10] << 8) | b[11], 16);
  _c20 = signExtend(((int32_t)b[12] << 8) | b[13], 16);
  _c21 = signExtend(((int32_t)b[14] << 8) | b[15], 16);
  _c30 = signExtend(((int32_t)b[16] << 8) | b[17], 16);

  // 0x22 c31[11:4] | 0x23 c31[3:0] + c40[11:8] | 0x24 c40[7:0]
  _c31 = signExtend(((int32_t)b[18] << 4) | (b[19] >> 4), 12);
  _c40 = signExtend((((int32_t)(b[19] & 0x0F)) << 8) | b[20], 12);

  return true;
}

/* ------------------------------ 初始化与配置 ------------------------------ */

bool Yfrobot_SPA06::isConnected()
{
  _wire->beginTransmission(_addr);
  return (_wire->endTransmission() == 0);
}

uint8_t Yfrobot_SPA06::readId()
{
  uint8_t id = 0;
  readReg(SPA06_REG_ID, id);
  return id;
}

bool Yfrobot_SPA06::begin(uint8_t addr, TwoWire &wire)
{
  _wire = &wire;
  _addr = addr;
  _wire->begin();

  if (!isConnected()) return false;

  // 校验产品 ID：0x0D 低 4 位为 PROD_ID，SPA06-003 应为 0x1（复位值 0x11）
  uint8_t id = readId();
  if ((id & 0x0F) != 0x01) return false;

  if (!softReset()) return false;

  // 等待自初始化完成且系数可读
  if (!waitStatus(SPA06_MEAS_COEF_RDY | SPA06_MEAS_SENSOR_RDY, 200)) return false;

  if (!readCoefficients()) return false;

  // 默认配置：气压 1Hz / 16 次过采样，温度 1Hz / 单次
  if (!configure(_prsRate, _prsPrc, _tmpRate, _tmpPrc)) return false;

  if (!startBackground()) return false;

  // 丢弃上电后首个就绪样本：此时数据寄存器可能仍为 0（对应约 835 hPa 的假值），
  // 丢弃一次后，后续读取到的都是已完成转换的真实数据。
  if (waitStatus(SPA06_MEAS_PRS_RDY | SPA06_MEAS_TMP_RDY, 1000)) {
    int32_t dummy = 0;
    readRawPressure(dummy);
    readRawTemperature(dummy);
  }

  return true;
}

bool Yfrobot_SPA06::configure(uint8_t prsRate, uint8_t prsPrc, uint8_t tmpRate, uint8_t tmpPrc)
{
  if (prsRate > 0x0F || tmpRate > 0x0F) return false;
  if (prsPrc  > 7 || tmpPrc > 7) return false;   // 1xxx 为保留值

  _prsRate = prsRate; _prsPrc = prsPrc;
  _tmpRate = tmpRate; _tmpPrc = tmpPrc;

  _kP = scaleFactorOf(_prsPrc);
  _kT = scaleFactorOf(_tmpPrc);

  // 停止当前测量后再改配置
  if (!writeReg(SPA06_REG_MEAS_CFG, SPA06_MODE_IDLE)) return false;
  delay(5);

  // PRS_CFG: PM_RATE[7:4] + PM_PRC[3:0]
  if (!writeReg(SPA06_REG_PRS_CFG, (uint8_t)((_prsRate << 4) | _prsPrc))) return false;

  // TMP_CFG: TMP_RATE[7:4] + bit3 保留(写0) + TMP_PRC[2:0]
  if (!writeReg(SPA06_REG_TMP_CFG, (uint8_t)((_tmpRate << 4) | (_tmpPrc & 0x07)))) return false;

  // CFG_REG：过采样 > 8 次时必须置位对应 SHIFT
  uint8_t cfg = 0x00;
  if (_prsPrc > SPA06_PRC_8X) cfg |= SPA06_CFG_P_SHIFT;
  if (_tmpPrc > SPA06_PRC_8X) cfg |= SPA06_CFG_T_SHIFT;
  if (!writeReg(SPA06_REG_CFG_REG, cfg)) return false;

  return true;
}

bool Yfrobot_SPA06::startBackground()
{
  return writeReg(SPA06_REG_MEAS_CFG, SPA06_MODE_BG_PRS_TMP);
}

bool Yfrobot_SPA06::stop()
{
  return writeReg(SPA06_REG_MEAS_CFG, SPA06_MODE_IDLE);
}

/* ------------------------------ 数据读取与补偿 ------------------------------ */

bool Yfrobot_SPA06::readRaw24(uint8_t reg, int32_t &raw)
{
  uint8_t b[3];
  if (!readRegs(reg, b, 3)) return false;
  int32_t v = ((int32_t)b[0] << 16) | ((int32_t)b[1] << 8) | (int32_t)b[2];
  raw = signExtend(v, 24);   // 24 位补码符号扩展
  return true;
}

bool Yfrobot_SPA06::readRawPressure(int32_t &raw)
{
  return readRaw24(SPA06_REG_PSR_B2, raw);
}

bool Yfrobot_SPA06::readRawTemperature(int32_t &raw)
{
  return readRaw24(SPA06_REG_TMP_B2, raw);
}

/* Tcomp(℃) = c0 * 0.5 + c1 * Traw_sc */
float Yfrobot_SPA06::compensateTemperature(int32_t tRaw)
{
  float tSc = (float)tRaw / _kT;
  return 0.5f * (float)_c0 + (float)_c1 * tSc;
}

/* Pcomp(Pa) = c00 + P*(c10 + P*(c20 + P*(c30 + P*c40)))
            + T*c01 + T*P*(c11 + P*(c21 + P*c31))
   其中 P = Praw/kP，T = Traw/kT */
float Yfrobot_SPA06::compensatePressure(int32_t pRaw, int32_t tRaw)
{
  float pSc = (float)pRaw / _kP;
  float tSc = (float)tRaw / _kT;

  float pPoly = (float)_c00 + pSc * ((float)_c10 + pSc * ((float)_c20
              + pSc * ((float)_c30 + pSc * (float)_c40)));

  float ptCross = tSc * (float)_c01
                + tSc * pSc * ((float)_c11 + pSc * ((float)_c21 + pSc * (float)_c31));

  return pPoly + ptCross;
}

bool Yfrobot_SPA06::readPressureTemperature(float &pa, float &c)
{
  // 等待气压与温度都有新数据
  if (!waitStatus(SPA06_MEAS_PRS_RDY | SPA06_MEAS_TMP_RDY, 1500)) return false;

  int32_t pRaw = 0, tRaw = 0;
  if (!readRawPressure(pRaw)) return false;
  if (!readRawTemperature(tRaw)) return false;

  pa = compensatePressure(pRaw, tRaw);
  c  = compensateTemperature(tRaw);
  return true;
}

bool Yfrobot_SPA06::readPressurePa(float &pa)
{
  if (!waitStatus(SPA06_MEAS_PRS_RDY | SPA06_MEAS_TMP_RDY, 1500)) return false;

  int32_t pRaw = 0, tRaw = 0;
  if (!readRawPressure(pRaw)) return false;
  if (!readRawTemperature(tRaw)) return false;   // 气压补偿需要温度原始值

  pa = compensatePressure(pRaw, tRaw);
  return true;
}

bool Yfrobot_SPA06::readPressureHpa(float &hPa)
{
  float pa = 0.0f;
  if (!readPressurePa(pa)) return false;
  hPa = pa / 100.0f;
  return true;
}

bool Yfrobot_SPA06::readPressureTemperatureHpa(float &hPa, float &c)
{
  float pa = 0.0f;
  if (!readPressureTemperature(pa, c)) return false;
  hPa = pa / 100.0f;
  return true;
}

bool Yfrobot_SPA06::readTemperatureC(float &c)
{
  if (!waitStatus(SPA06_MEAS_TMP_RDY, 1500)) return false;

  int32_t tRaw = 0;
  if (!readRawTemperature(tRaw)) return false;

  c = compensateTemperature(tRaw);
  return true;
}

/* ------------------------------ 海拔换算 ------------------------------ */

/* Altitude = 44330 * (1 - (P / P0)^(1/5.255))  （手册 5.3） */
float Yfrobot_SPA06::calcAltitude(float pa, float seaLevelPa)
{
  if (seaLevelPa <= 0.0f || pa <= 0.0f) return 0.0f;
  return 44330.0f * (1.0f - powf(pa / seaLevelPa, 1.0f / 5.255f));
}

/* P0 = p * (1 - altitude / 44330)^5.255  （手册 5.3） */
float Yfrobot_SPA06::calcSeaLevelPressure(float pa, float altitudeM)
{
  return pa / powf(1.0f - altitudeM / 44330.0f, 5.255f);
}

void Yfrobot_SPA06::printCoefficients(Stream &s)
{
  s.println(F("---- SPA06-003 calibration coefficients ----"));
  s.print(F("c0  = ")); s.println(_c0);
  s.print(F("c1  = ")); s.println(_c1);
  s.print(F("c00 = ")); s.println(_c00);
  s.print(F("c10 = ")); s.println(_c10);
  s.print(F("c01 = ")); s.println(_c01);
  s.print(F("c11 = ")); s.println(_c11);
  s.print(F("c20 = ")); s.println(_c20);
  s.print(F("c21 = ")); s.println(_c21);
  s.print(F("c30 = ")); s.println(_c30);
  s.print(F("c31 = ")); s.println(_c31);
  s.print(F("c40 = ")); s.println(_c40);
  s.print(F("kP  = ")); s.println(_kP, 0);
  s.print(F("kT  = ")); s.println(_kT, 0);
  s.println(F("-------------------------------------------"));
}
