
#pragma once

#include <Arduino.h>

// 机器人运行状态
enum class MissionState : uint8_t {
    BOOT,           // 启动中
    SAFETY_LOCKED,  // 安全锁定
    READY,          // 通信正常，待命
    MOVING          // 正在输出运动指令
};

// 初始化任务状态模块
bool missionBegin();

// 主循环持续调用
void missionUpdate();

// 获取当前任务状态
MissionState missionGetState();
