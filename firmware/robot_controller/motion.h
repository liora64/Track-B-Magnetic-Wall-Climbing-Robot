
#pragma once

#include <Arduino.h>

// 初始化运动控制模块
bool motionBegin();

// 设置默认运动速度：0~255
void motionSetSpeed(int speed);

// 获取当前默认速度
int motionGetSpeed();

// 前进
void motionForward();

// 后退
void motionBackward();

// 左转
void motionTurnLeft();

// 右转
void motionTurnRight();

// 独立设置左右轮速度：-255~255
void motionSetWheels(int leftSpeed, int rightSpeed);

// 停止
void motionStop();
