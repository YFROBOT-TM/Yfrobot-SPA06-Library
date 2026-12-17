/**************************************************************************
   Yfrobot_SPA06.h

   YFROBOT 气压传感器（SPA06-003）Arduino 库
   ------------------------------------------------------------------------
   芯片      : Goertek(歌尔) SPA06-003 数字气压传感器
   接口      : I2C（默认 7 位地址 0x77，SDO 接地时为 0x76）
   测量量    : 气压 300~1100 hPa、温度 -40~+85 ℃
   依据      : SPA06-003 Datasheet Ver2.0（寄存器表、系数表、补偿公式）

   说明
   - 本库只使用 I2C，不使用 SPI 与 FIFO（教学场景不需要）。
   - 使用后台连续测量模式（Background Mode），读取前检查 PRS_RDY / TMP_RDY。
   - 补偿公式中的 kP / kT 缩放因子按实际过采样率自动选取。
   - AVR(UNO) 上 double 等同 float，补偿结果保留约 0.01 hPa 级分辨率，
     足够课堂实验使用；如需更高精度请改用 32 位平台。

   版本      : V1.0.0  2026-12-17
   维护      : YFROBOT
 **************************************************************************/
#ifndef YFROBOT_SPA06_H
#define YFROBOT_SPA06_H

#include <Arduino.h>
#include <Wire.h>

/* ------------------------- 寄存器地址（手册 Table 7） ------------------------- */
#define SPA06_REG_PSR_B2   0x00   // 气压原始值 高字节
#define SPA06_REG_PSR_B1   0x01   // 气压原始值 中字节
#define SPA06_REG_PSR_B0   0x02   // 气压原始值 低字节
#define SPA06_REG_TMP_B2   0x03   // 温度原始值 高字节
#define SPA06_REG_TMP_B1   0x04   // 温度原始值 中字节
#define SPA06_REG_TMP_B0   0x05   // 温度原始值 低字节
#define SPA06_REG_PRS_CFG  0x06   // 气压采样率 / 过采样
#define SPA06_REG_TMP_CFG  0x07   // 温度采样率 / 过采样
#define SPA06_REG_MEAS_CFG 0x08   // 工作模式与状态
#define SPA06_REG_CFG_REG  0x09   // 中断 / 移位 / FIFO
#define SPA06_REG_INT_STS  0x0A
#define SPA06_REG_FIFO_STS 0x0B
#define SPA06_REG_RESET    0x0C   // FIFO 清空 / 软复位
#define SPA06_REG_ID       0x0D   // 产品 ID / 版本 ID
#define SPA06_REG_COEF     0x10   // 校准系数起始地址
#define SPA06_COEF_LEN     21     // 0x10 ~ 0x24 共 21 字节

/* ------------------------- MEAS_CFG 位定义 ------------------------- */
#define SPA06_MEAS_COEF_RDY   0x80  // bit7 系数可读
#define SPA06_MEAS_SENSOR_RDY 0x40  // bit6 自初始化完成
#define SPA06_MEAS_TMP_RDY    0x20  // bit5 温度数据就绪（读取后清零）
#define SPA06_MEAS_PRS_RDY    0x10  // bit4 气压数据就绪（读取后清零）

/* ------------------------- CFG_REG 位定义 ------------------------- */
#define SPA06_CFG_T_SHIFT     0x08  // bit3 温度结果右移（过采样 >8 次必须置 1）
#define SPA06_CFG_P_SHIFT     0x04  // bit2 气压结果右移（过采样 >8 次必须置 1）
#define SPA06_CFG_FIFO_EN     0x02  // bit1 FIFO 使能（本库不使用）

/* ------------------------- 工作模式（MEAS_CTRL[2:0]） ------------------------- */
#define SPA06_MODE_IDLE            0x00  // 待机 / 停止后台测量
#define SPA06_MODE_CMD_PRS         0x01  // 命令模式：单次气压
#define SPA06_MODE_CMD_TMP         0x02  // 命令模式：单次温度
#define SPA06_MODE_BG_PRS          0x05  // 后台：连续气压
#define SPA06_MODE_BG_TMP          0x06  // 后台：连续温度
#define SPA06_MODE_BG_PRS_TMP      0x07  // 后台：连续气压 + 温度

/* ------------------------- 采样率（PM_RATE / TMP_RATE） ------------------------- */
#define SPA06_RATE_1HZ    0x00
#define SPA06_RATE_2HZ    0x01
#define SPA06_RATE_4HZ    0x02
#define SPA06_RATE_8HZ    0x03
#define SPA06_RATE_16HZ   0x04
#define SPA06_RATE_32HZ   0x05
#define SPA06_RATE_64HZ   0x06
#define SPA06_RATE_128HZ  0x07
#define SPA06_RATE_25_16  0x08   // 25/16 Hz
#define SPA06_RATE_25_8   0x09   // 25/8 Hz
#define SPA06_RATE_25_4   0x0A   // 25/4 Hz
#define SPA06_RATE_25_2   0x0B   // 25/2 Hz
#define SPA06_RATE_25HZ   0x0C
#define SPA06_RATE_50HZ   0x0D
#define SPA06_RATE_100HZ  0x0E
#define SPA06_RATE_200HZ  0x0F

/* ------------------------- 过采样率（PM_PRC / TMP_PRC） ------------------------- */
#define SPA06_PRC_1X    0x00   // 单次（低精度）
#define SPA06_PRC_2X    0x01   // 2 次（低功耗）
#define SPA06_PRC_4X    0x02
#define SPA06_PRC_8X    0x03
#define SPA06_PRC_16X   0x04   // 16 次（标准）
#define SPA06_PRC_32X   0x05
#define SPA06_PRC_64X   0x06   // 64 次（高精度）
#define SPA06_PRC_128X  0x07

/* 默认 I2C 地址 */
#define SPA06_ADDR_DEFAULT  0x77
#define SPA06_ADDR_ALT      0x76

class Yfrobot_SPA06
{
  public:
    Yfrobot_SPA06();

    /* 初始化：探测器件、软复位、读取系数、写入默认配置并启动后台连续测量。
       addr 默认 0x77；返回 false 表示未检测到器件或系数未就绪。 */
    bool begin(uint8_t addr = SPA06_ADDR_DEFAULT, TwoWire &wire = Wire);

    /* 手动配置采样率与过采样率。调用后需重新调用 startBackground()。
       注意：过采样 > 8 次时库会自动置位 P_SHIFT / T_SHIFT。 */
    bool configure(uint8_t prsRate, uint8_t prsPrc, uint8_t tmpRate, uint8_t tmpPrc);

    /* 启动 / 停止后台连续测量 */
    bool startBackground();
    bool stop();

    /* 读取产品 ID 寄存器原始值（复位值 0x11） */
    uint8_t readId();

    /* 读取补偿后的气压（单位 Pa）与温度（单位 ℃）。返回 false 表示数据未就绪或通信失败。 */
    bool readPressurePa(float &pa);
    bool readTemperatureC(float &c);
    bool readPressureTemperature(float &pa, float &c);

    /* 读取补偿后的气压（单位 hPa），气象/教学显示常用 */
    bool readPressureHpa(float &hPa);
    bool readPressureTemperatureHpa(float &hPa, float &c);

    /* 读取 24 位原始值（调试 / 教学演示用） */
    bool readRawPressure(int32_t &raw);
    bool readRawTemperature(int32_t &raw);

    /* 海拔换算：pa 为当前气压(Pa)，seaLevelPa 为海平面参考气压(Pa)。
       默认按标准大气 101325 Pa 计算，结果为相对海平面高度（米）。 */
    static float calcAltitude(float pa, float seaLevelPa = 101325.0f);

    /* 由当前气压与已知海拔反推海平面气压（Pa），用于标定参考气压 */
    static float calcSeaLevelPressure(float pa, float altitudeM);

    /* 打印校准系数到串口（调试用） */
    void printCoefficients(Stream &s);

    bool isConnected();

  private:
    TwoWire *_wire;
    uint8_t  _addr;
    float    _kP;        // 气压缩放因子
    float    _kT;        // 温度缩放因子
    uint8_t  _prsRate, _prsPrc, _tmpRate, _tmpPrc;

    /* 校准系数（全部为有符号数） */
    int32_t _c0, _c1;                       // 12 bit
    int32_t _c00, _c10;                     // 20 bit
    int32_t _c01, _c11, _c20, _c21, _c30;   // 16 bit
    int32_t _c31, _c40;                     // 12 bit

    bool writeReg(uint8_t reg, uint8_t val);
    bool readRegs(uint8_t reg, uint8_t *buf, uint8_t len);
    bool readReg(uint8_t reg, uint8_t &val);
    bool softReset();
    bool readCoefficients();
    bool waitStatus(uint8_t mask, uint16_t timeoutMs);
    bool readRaw24(uint8_t reg, int32_t &raw);
    float  compensatePressure(int32_t pRaw, int32_t tRaw);
    float  compensateTemperature(int32_t tRaw);
    static float scaleFactorOf(uint8_t prc);
    static int32_t signExtend(int32_t value, uint8_t bits);
};

#endif // YFROBOT_SPA06_H
