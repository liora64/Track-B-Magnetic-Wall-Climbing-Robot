
#include "mission.h"
#include "safety.h"
#include "motor.h"

// 当前运行状态
static MissionState currentMissionState = MissionState::BOOT;

// 初始化
bool missionBegin() {

    currentMissionState = MissionState::SAFETY_LOCKED;

    Serial.println("[MISSION] Initialization successful.");
    Serial.println("[MISSION] Waiting for valid heartbeat.");

    return true;
}

// 主循环更新
void missionUpdate() {

    // 更新通信超时保护
    safetyUpdate();

    // 根据安全模块状态更新机器人状态
    if (!safetyIsSafe()) {
        currentMissionState = MissionState::SAFETY_LOCKED;
    } else if (motorGetLeftSpeed() != 0 || motorGetRightSpeed() != 0) {
        currentMissionState = MissionState::MOVING;
    } else {
        currentMissionState = MissionState::READY;
    }
}

// 获取当前状态
MissionState missionGetState() {
    return currentMissionState;
}
