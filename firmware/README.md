# firmware

放：ESP32 固件、引脚表、烧录说明。
每个程序带 5 行运行说明（在哪、怎么烧、已知坑）。

## 目录结构

```text
firmware/
├── w2-serial-test/
│   ├── ESP32_Serial_Test.ino
│   └── README.md
│
├── robot_controller/
│   ├── robot_controller.ino
│   ├── config.h
│   ├── motor.cpp
│   ├── motor.h
│   ├── encoder.cpp
│   ├── encoder.h
│   ├── motion.cpp
│   ├── motion.h
│   ├── safety.cpp
│   ├── safety.h
│   ├── mission.cpp
│   ├── mission.h
│   ├── wifi_control.cpp
│   └── wifi_control.h
│
└── README.md
```

## 模块职责

- `w2-serial-test/`：W2 最小验证程序，确认 ESP32 工具链与串口输出。
- `robot_controller/`：机器人主控固件。
  - `robot_controller.ino`：程序入口，负责模块初始化与主循环调度。
  - `config.h`：集中管理硬件引脚、参数和编译配置。
  - `motor.*`：电机驱动与底层输出。
  - `encoder.*`：编码器采集及位置、速度换算。
  - `motion.*`：运动学与闭环运动控制。
  - `safety.*`：急停、通信超时和异常保护。
  - `mission.*`：任务状态机与高层任务流程。
  - `wifi_control.*`：Wi-Fi 通信、指令解析和状态反馈。

`robot_controller` 当前为开发骨架，尚未实现具体硬件控制。引脚、电机参数和通信协议需经团队确认后补充；AI 生成或修改的代码必须经过人工阅读、测试和安全检查。
