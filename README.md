# Yfrobot-SPA06-Library

Arduino library for the YFROBOT / IntelliFun barometric pressure sensor module based on the **Goertek SPA06-003** digital pressure and temperature sensor (I2C).

## 特性 Features

- 仅依赖 `Wire`，无需额外第三方库
- I2C 接口，默认地址 `0x77`（SDO 接地时 `0x76`）
- 气压量程 300~1100 hPa，温度量程 -40~+85 ℃
- 内置出厂校准系数读取与多项式补偿（含 c31 / c40 高阶项）
- 支持气压（Pa / hPa）、温度、相对高度换算
- 自动按过采样率选择缩放因子 kP / kT，过采样 >8 次时自动置位 SHIFT
- 软件复位、产品 ID 校验、上电首帧丢弃，避免输出 0 值对应的假气压
- 附带 3 个由浅入深的示例程序

## 支持的硬件 Supported Hardware

| 模块 | 主控 | 验证状态 |
| --- | --- | --- |
| IntelliFun 气压传感器（SPA06-003） | Arduino UNO R3（5V，I2C A4/A5） | 实机验证（I2C 0x77、ID 0x11、温压读数正常） |

模块需板载 3.3V 稳压与 I2C 电平转换，才能直接接 5V 主控。裸芯片 VDD 为 1.7~3.6V，不能直接接 5V。

## 安装 Installation

Arduino IDE：**项目 → 加载库 → 添加 .ZIP 库**，或通过 Arduino Library Manager 搜索 `Yfrobot-SPA06-Library` 安装。

也可直接把本文件夹复制到 `Documents/Arduino/libraries/` 下。

## 接线 Wiring（Arduino UNO R3）

| 模块引脚 | UNO 引脚 |
| --- | --- |
| G | GND |
| V | 5V |
| SDA | A4 |
| SCL | A5 |

串口波特率 `115200`。

## 示例 Examples

| 示例 | 定位 | 说明 |
| --- | --- | --- |
| `Yfrobot_SPA06_Scan` | 接线排查 / 模块体检 | 扫描 I2C、识别地址、解码 ID 与关键寄存器、打印校准系数、输出一次样本（含 Praw / Traw） |
| `Yfrobot_SPA06_Basic` | 基础使用 | 每秒串口输出气压（hPa）与温度（℃） |
| `Yfrobot_SPA06_Altitude` | 高级使用 | 开机多次采样取平均设基准 + EMA 平滑，输出气压/温度/相对高度；串口发 `r` 重新归零 |

## 快速开始 Quick Start

```cpp
#include <Wire.h>
#include <Yfrobot_SPA06.h>

Yfrobot_SPA06 spa06;

void setup() {
  Serial.begin(115200);
  if (!spa06.begin(SPA06_ADDR_DEFAULT)) {
    Serial.println("SPA06-003 init failed.");
    while (1);
  }
}

void loop() {
  float hPa = 0.0f, c = 0.0f;
  if (spa06.readPressureTemperatureHpa(hPa, c)) {
    Serial.print(hPa, 2); Serial.print(" hPa, ");
    Serial.print(c, 2);   Serial.println(" C");
  }
  delay(1000);
}
```

## API

| 函数 | 说明 |
| --- | --- |
| `begin(addr = 0x77, wire = Wire)` | 探测 → 校验产品 ID → 软复位 → 读系数 → 默认配置 → 启动后台连续测量 |
| `configure(prsRate, prsPrc, tmpRate, tmpPrc)` | 手动设置采样率与过采样率（过采样 >8 次自动置位 SHIFT） |
| `startBackground()` / `stop()` | 启动 / 停止后台连续测量 |
| `readPressurePa(float &pa)` | 读补偿后气压，单位 Pa |
| `readTemperatureC(float &c)` | 读补偿后温度，单位 ℃ |
| `readPressureTemperature(float &pa, float &c)` | 一次读出气压（Pa）与温度（℃） |
| `readPressureHpa(float &hPa)` | 读气压，单位 hPa |
| `readPressureTemperatureHpa(float &hPa, float &c)` | 一次读出气压（hPa）与温度（℃） |
| `readRawPressure(int32_t &)` / `readRawTemperature(int32_t &)` | 读 24 位原始值（Praw / Traw） |
| `calcAltitude(pa, seaLevelPa = 101325)` | 气压换算高度（m） |
| `calcSeaLevelPressure(pa, altitudeM)` | 由已知海拔反推海平面气压（Pa） |
| `printCoefficients(Stream &)` | 打印 11 个校准系数与 kP / kT |
| `readId()` / `isConnected()` | 读 ID 寄存器（复位值 0x11）/ 在线检测 |

默认配置：气压 1 Hz / 16 次过采样（标准），温度 1 Hz / 单次过采样。

## 说明 Notes

- 气压原始值 `Praw`、温度原始值 `Traw` 为 24 位有符号整数，需除以缩放因子 kP / kT 后再代入补偿公式；`Praw` 为负数属正常现象。
- `hPa` 是气象与教材常用单位：`1 hPa = 100 Pa = 0.1 kPa`，标准大气压约 1013.25 hPa。
- 相对高度估算中 `1 hPa ≈ 8.4 m`，传感器噪声约 ±0.03 hPa（约 ±0.25 m），高度出现 0.1~0.4 m 波动属正常现象；建议用 1 m 以上的变化做实验。
- UNO（AVR）上 `double` 等同 `float`，补偿分辨率约 0.01 hPa，适合教学实验，不建议用于计量。
- 不同模块可能存在少量固定偏移，需要高准确度时请与标准气压计比对，或用 `calcSeaLevelPressure()` 做基准校准。

## 更新日志 Release Note

- V1.0.0  2026-12-17  首次发布：SPA06-003 I2C 驱动、系数补偿、气压/温度/高度接口、3 个示例程序。

## 许可 License

BSD License，详见 `license.txt`。Copyright (c) 2026, YFROBOT.
