
#pragma once

#include <Arduino.h>

// 通信超时时间
constexpr uint32_t SAFETY_TIMEOUT_MS = 500;

// 初始化安全模块
bool safetyBegin();

// 接收到有效通信心跳时调用
void safetyHeartbeat();

// 在主循环中持续调用
void safetyUpdate();

// 判断当前是否允许运动
bool safetyIsSafe();

// 判断通信是否超时
bool safetyIsTimedOut();

// 强制停止并进入安全状态
void safetyStop();
