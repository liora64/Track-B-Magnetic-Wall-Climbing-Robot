
#pragma once

#include <Arduino.h>

// 初始化双路编码器
bool encoderBegin();

// 获取电机1编码器累计计数
int32_t encoderGetLeftCount();

// 获取电机2编码器累计计数
int32_t encoderGetRightCount();

// 同时获取两路计数
void encoderGetCounts(int32_t &left, int32_t &right);

// 清零两路编码器计数
void encoderResetCounts();
