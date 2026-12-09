
#include <Arduino.h>

#include "config.h"
#include "motor.h"
#include "encoder.h"
#include "motion.h"
#include "safety.h"
#include "mission.h"
#include "wifi_control.h"

// =====================================================
// 系统初始化
// =====================================================

void setup() {

    // 1. 初始化串口
    Serial.begin(115200);
    delay(500);

    Serial.println();
    Serial.println("================================");
    Serial.println(" Wall Climbing Robot V1.0");
    Serial.println(" ESP32-WROOM");
    Serial.println("================================");

    // 2. 初始化电机驱动
    // 初始化后 TB6612 STBY 保持 LOW
    if (!motorBegin()) {
        Serial.println("[ERROR] Motor initialization failed!");
        return;
    }

    // 3. 初始化双路编码器
    if (!encoderBegin()) {
        Serial.println("[ERROR] Encoder initialization failed!");
        return;
    }

    // 4. 初始化运动控制
    if (!motionBegin()) {
        Serial.println("[ERROR] Motion initialization failed!");
        return;
    }

    // 5. 初始化安全模块
    // 启动时禁止电机运动
    if (!safetyBegin()) {
        Serial.println("[ERROR] Safety initialization failed!");
        return;
    }

    // 6. 初始化任务状态
    if (!missionBegin()) {
        Serial.println("[ERROR] Mission initialization failed!");
        return;
    }

    // 7. 启动 Wi-Fi 热点和网页服务器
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
