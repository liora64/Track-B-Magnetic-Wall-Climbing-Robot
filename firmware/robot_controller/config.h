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

// ================== 第二块 TB6612FNG（轭片升降） ==================
// 第二块驱动板的 PWMA、PWMB、STBY 均由外部固定接 ESP32 3.3V。
// 仅使用四根方向控制线；两台升降电机同步动作。
//
// 上电自转问题（已定位）：
//   GPIO5 是绑带脚，复位默认内部上拉为高电平；PWM/STBY 又恒高，
//   于是在 liftMotorBegin() 把方向脚拉低之前，AIN1=HIGH、AIN2 悬空
//   会构成「正转 + 100% 占空比」，轭片电机一上电就全速转。
//   软件已把 liftMotorBegin() 提到 setup() 最前面，但 bootloader 阶段
//   软件无法覆盖，必须配合以下任一硬件措施才能彻底消除：
//     1) AIN1/AIN2/BIN1/BIN2 各接 10kΩ 下拉到 GND（推荐，四根都接）；
//     2) 或把 AIN1 从 D5 改到非绑带脚，改线后同步修改 PIN_LIFT_AIN1；
//     3) 或取消 STBY 硬接 3.3V，改由 GPIO 控制，初始化完成后再使能。
constexpr uint8_t PIN_LIFT_AIN1 = 5;   // D5  -> 第二块驱动 AIN1
constexpr uint8_t PIN_LIFT_AIN2 = 23;  // D23 -> 第二块驱动 AIN2
constexpr uint8_t PIN_LIFT_BIN1 = 32;  // D32 -> 第二块驱动 BIN1
constexpr uint8_t PIN_LIFT_BIN2 = 33;  // D33 -> 第二块驱动 BIN2

// 两台升降电机的安装/绕线方向不一致时，用软件把其中一路取反，
// 代替「断电后交换该电机 AO1/AO2 或 BO1/BO2 两根输出线」的硬件改法。
// true = 该通道方向取反；false = 保持原方向。
// 当前按实测现象：B 通道（BO1/BO2 那台）与 A 通道相反，故 B 取反。
// 若取反后变成 A 通道反了，把 LIFT_A_REVERSED 改为 true、LIFT_B_REVERSED 改回 false。
constexpr bool LIFT_A_REVERSED = false;
constexpr bool LIFT_B_REVERSED = true;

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
