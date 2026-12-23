
#pragma once

#include <Arduino.h>

// 启动 ESP32 Wi-Fi 热点和网页服务器
bool wifiControlBegin();

// 在主循环中持续调用，处理网页请求
void wifiControlUpdate();

// 获取 Wi-Fi 热点运行状态
bool wifiControlIsReady();
