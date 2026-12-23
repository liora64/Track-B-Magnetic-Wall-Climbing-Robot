
#include "safety.h"
#include "motor.h"
#include "motion.h"
#include "lift_motor.h"

// 最近一次心跳时间
static uint32_t lastHeartbeatTime = 0;

// 是否收到过心跳
static bool heartbeatReceived = false;

// 是否处于超时状态
static bool timeoutActive = true;

// 初始化安全模块
bool safetyBegin() {

    lastHeartbeatTime = 0;
    heartbeatReceived = false;
    timeoutActive = true;

    // 启动时立即停止电机
    motionStop();
    liftMotorStop();

    // 关闭 TB6612FNG 输出
    motorSetStandby(false);

    Serial.println("[SAFETY] Initialized.");
    Serial.println("[SAFETY] Motion locked until heartbeat.");

    return true;
}

// 收到有效心跳
void safetyHeartbeat() {

    lastHeartbeatTime = millis();
    heartbeatReceived = true;

    // 心跳恢复只解除通信超时标记，
    // 不会自动恢复之前的电机运动
    timeoutActive = false;
}

// 判断通信是否超时
bool safetyIsTimedOut() {

    if (!heartbeatReceived) {
        return true;
    }

    return (uint32_t)(millis() - lastHeartbeatTime)
           >= SAFETY_TIMEOUT_MS;
}

// 判断当前是否允许运动
bool safetyIsSafe() {

    return heartbeatReceived
           && !timeoutActive
           && !safetyIsTimedOut();
}

// 主循环中持续调用
void safetyUpdate() {

    if (safetyIsTimedOut()) {

        if (!timeoutActive) {

            Serial.println("[SAFETY] Heartbeat timeout!");
            Serial.println("[SAFETY] Stopping motors.");

            // 停止两侧电机
            motionStop();
            liftMotorStop();

            // 关闭驱动器
            motorSetStandby(false);
        }

        timeoutActive = true;
    }
}

// 强制停止
void safetyStop() {

    motionStop();
    liftMotorStop();

    // 关闭驱动器
    motorSetStandby(false);

    heartbeatReceived = false;
    timeoutActive = true;

    Serial.println("[SAFETY] Forced stop.");
}
