#pragma once

// ============================================================================
// 集中配置：硬件引脚 / 驱动参数 / 编码器参数 / 控制周期
//
// 目标模组：ESP32-WROOM（无 PSRAM，GPIO16/17 可用）
// 数据来源：W2 电气方案实测接线（TB6612FNG 双路驱动 + 双路霍尔编码器）
// 状态：待团队确认。按 firmware/README.md 约定，本文件的引脚与参数
//       须经人工核对实物、编译并实测后才可作为最终版本。
// ============================================================================

#include <stdint.h>

namespace cfg {

// ============================ PWM ============================
// TB6612FNG 的 PWM 上限 100 kHz。取 20 kHz：超出人耳范围，电机不啸叫，
// 开关损耗也在模块可接受范围内。
constexpr uint32_t PWM_FREQ_HZ  = 20000;
constexpr uint8_t  PWM_RES_BITS = 8;                          // 0 ~ 255
constexpr uint16_t PWM_FULL     = (1u << PWM_RES_BITS) - 1;   // 255

// ================== 电机 A（左轮，AO1/AO2） ==================
constexpr uint8_t PIN_PWMA = 25;   // D25  调速
constexpr uint8_t PIN_AIN1 = 26;   // D26  方向 1
constexpr uint8_t PIN_AIN2 = 27;   // D27  方向 2

// ================== 电机 B（右轮，BO1/BO2） ==================
constexpr uint8_t PIN_PWMB = 13;   // D13  调速
constexpr uint8_t PIN_BIN1 = 16;   // D16  方向 1
constexpr uint8_t PIN_BIN2 = 17;   // D17  方向 2

// ======================= 驱动公共 =======================
constexpr uint8_t PIN_STBY = 14;   // D14  STBY，高电平使能输出

// ======================== 编码器 ========================
// 四倍频计数：A/B 两相都挂中断，按 AB 状态跳变查表累加
constexpr uint8_t PIN_ENC1_A = 18; // D18  电机 1 编码器 A
constexpr uint8_t PIN_ENC1_B = 19; // D19  电机 1 编码器 B
constexpr uint8_t PIN_ENC2_A = 21; // D21  电机 2 编码器 A
constexpr uint8_t PIN_ENC2_B = 22; // D22  电机 2 编码器 B

// ======================= 注意事项 =======================
// 1. 本工程模组为 ESP32-WROOM（无 PSRAM），GPIO16 / GPIO17 空闲可用，
//    故电机 B 的方向脚直接占用这两脚。若后续更换为 ESP32-WROVER（带 PSRAM），
//    PIN_BIN1 / PIN_BIN2 必须改到其它可用引脚，否则会与 PSRAM 冲突。
// 2. 编码器 VCC 建议接 3.3V。ESP32 的 GPIO 不耐 5V，若编码器用 5V 供电，
//    A/B 输出需分压或电平转换后才能接入 GPIO。
// 3. D21 / D22 是 ESP32 默认 I2C 引脚。本工程暂不使用 I2C 外设时可占用；
//    后续若增加 OLED 等 I2C 器件，需重新分配编码器引脚。
// 4. 编码器采用 GPIO 输入寄存器直读，要求引脚编号 < 32，上述四脚均满足。

// ===================== 待实测后补充 =====================
// TODO(电机): 电机 1 / 电机 2 与 A/B 通道的对应关系，需上电确认转向后固定。
// TODO(编码器): 每转脉冲数 = 编码器线数 × 减速比，需实测标定后填写。
//               当前未知，故不设默认值，避免转速换算出错。
// constexpr float ENC_PPR_M1 = 0.0f;
// constexpr float ENC_PPR_M2 = 0.0f;
//
// TODO(控制): 闭环控制周期（如 10 ms / 20 ms）待 motion 模块设计时确定。
// constexpr uint32_t CONTROL_PERIOD_MS = 0;

}  // namespace cfg
