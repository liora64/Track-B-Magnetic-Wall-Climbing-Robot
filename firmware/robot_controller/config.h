#pragma once

// ============================================================================
// 集中配置：硬件引脚 / 驱动参数 / 编码器参数 / 控制周期
//
// 目标模组：ESP32-WROOM（无 PSRAM，GPIO16/17 可用）
// 数据来源：W2 电气方案实测接线（TB6612FNG 双路驱动 + 双路霍尔编码器）
// GPIO 接线沿用已确认的 ESP32-WROOM + TB6612FNG 双轮控制方案。
// 电机方向和编码器计数参数仍需在有电源时进行实物确认。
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
// 1. 编码器供电建议为 3.3V。ESP32 GPIO 不耐受 5V，编码器 A/B 输出
//    必须确保不超过 3.3V。
// 2. 编码器 ISR 使用 ESP-IDF GPIO 电平读取接口；当前四个编码器引脚均为普通 GPIO。
// 3. 编码器计数当前用于显示原始脉冲计数；每转计数值尚未标定，不进行距离换算。

}  // namespace cfg
