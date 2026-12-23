
#include <Arduino.h>

#include "config.h"
#include "motor.h"
#include "lift_motor.h"
#include "encoder.h"
#include "motion.h"
#include "safety.h"
#include "mission.h"
#include "wifi_control.h"

// =====================================================
// 系统初始化
// =====================================================

void setup() {

    // 1. 串口只初始化、不等待，避免在拉低升降方向脚之前先耗掉 500 ms。
    Serial.begin(115200);

    // 2. 最先初始化第二块驱动板（轭片升降），把四个方向脚拉成 (LOW, LOW)。
    //    原因：该板 PWMA/PWMB/STBY 固定接 3.3V，一上电驱动器就已使能；
    //    而 AIN1 所在的 GPIO5 是绑带脚，复位默认内部上拉为高电平，
    //    所以只要还没执行到这里，AIN1=HIGH、AIN2 悬空就构成「正转 + 100% 占空比」。
    //    提前初始化只能把窗口缩短到 bootloader 阶段；
    //    要彻底消除上电自转，仍需在方向线上加 10kΩ 下拉电阻或把 STBY 改由 GPIO 控制。
    if (!liftMotorBegin()) {
        Serial.println("[ERROR] Lift motor initialization failed!");
        return;
    }

    delay(500);

    Serial.println();
    Serial.println("================================");
    Serial.println(" Wall Climbing Robot V1.0");
    Serial.println(" ESP32-WROOM");
    Serial.println("================================");

    // 3. 初始化行走电机驱动
    // 初始化后第一块 TB6612 STBY 保持 LOW
    if (!motorBegin()) {
        Serial.println("[ERROR] Motor initialization failed!");
        // 提前返回也必须保证轭片升降电机处于停止状态
        liftMotorStop();
        return;
    }

    // 4. 初始化双路编码器
    if (!encoderBegin()) {
        Serial.println("[ERROR] Encoder initialization failed!");
        return;
    }

    // 5. 初始化运动控制
    if (!motionBegin()) {
        Serial.println("[ERROR] Motion initialization failed!");
        return;
    }

    // 6. 初始化安全模块
    // 启动时禁止电机运动
    if (!safetyBegin()) {
        Serial.println("[ERROR] Safety initialization failed!");
        return;
    }

    // 7. 初始化任务状态
    if (!missionBegin()) {
        Serial.println("[ERROR] Mission initialization failed!");
        return;
    }

    // 8. 启动 Wi-Fi 热点和网页服务器
    if (!wifiControlBegin()) {
        Serial.println("[ERROR] WiFi initialization failed!");
        Serial.println("[SYSTEM] Robot remains locked.");
        return;
    }

    Serial.println();
    Serial.println("[SYSTEM] Initialization complete.");
    Serial.println("[SYSTEM] Robot is waiting for control.");
    Serial.println("[SYSTEM] WiFi: WallRobot-V1");
    Serial.println("[SYSTEM] IP: 192.168.4.1");
}

// =====================================================
// 系统主循环
// =====================================================

void loop() {

    // 1. 处理手机网页请求
    wifiControlUpdate();

    // 2. 更新任务状态和通信安全监测
    missionUpdate();

    // 避免主循环无间隔占用 CPU
    delay(2);
}
