#pragma once

#include <Arduino.h>

// 第二块 TB6612FNG：PWMA、PWMB、STBY 均固定接 3.3V。
// 两台轭片升降电机作为一组同步动作；停止时方向输入均拉低。
bool liftMotorBegin();
void liftMotorUp();
void liftMotorDown();
void liftMotorStop();
