
#pragma once

#include <Arduino.h>

// 初始化 TB6612FNG
// 初始化后 STBY 保持 LOW，电机不启动
bool motorBegin();

// 设置左右电机速度
// 范围：-255 ~ 255
// 正数和负数代表相反方向
void motorSetSpeeds(int leftSpeed, int rightSpeed);

// 单独设置左电机
void motorSetLeft(int speed);

// 单独设置右电机
void motorSetRight(int speed);

// 停止两侧电机
void motorStop();

// 控制驱动器待机状态
// true：允许驱动器工作
// false：关闭驱动器输出
void motorSetStandby(bool enabled);

// 查询当前左右轮 PWM 指令（-255~255；不是实测转速）
int motorGetLeftSpeed();
int motorGetRightSpeed();

// 查询初始化状态
bool motorIsReady();
