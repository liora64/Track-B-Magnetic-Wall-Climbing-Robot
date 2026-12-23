# Robot Controller V1.0 - Final Review Package

## Included modules
- ESP32-WROOM dual-wheel control using the existing GPIO assignments in `config.h`.
- TB6612FNG motor output, quadrature encoder counters, motion commands, Wi-Fi AP web control, heartbeat safety and mission state.
- Web dashboard: AP/client status, control-session state, mission state, PWM command values and encoder counts.
- Encoder reset is accepted only after the control session is disarmed and both commanded wheel outputs are zero.

## Review changes
- Added `MOVING` mission state, distinct from `READY` and `SAFETY_LOCKED`.
- Control session is invalidated and software stop is requested when heartbeat expires.
- Unknown commands and malformed/out-of-range speed values are rejected before enabling TB6612; invalid command requests also invalidate the session and stop.
- Status polling avoids overlapping requests and disables browser cache.
- The web page reports status-read failures as unknown rather than implying the robot is safe.
- Existing GPIO values and Wi-Fi AP credentials are unchanged.

## Limits and test status
- 已在 Arduino IDE 中编译通过，并完成实机烧录验证（ESP32-WROOM）。
- It has not been tested with the 12 V motor supply. Do not treat software review as proof of physical stopping performance.
- Encoder polarity, counts per wheel revolution, motor direction, and real communication-loss stopping time require bench tests.
- The 500 ms heartbeat timeout is software protection only; the physical emergency-stop switch remains necessary.
- Only the two TB6612-driven wheel motors are included. Lead-screw motors, IMU, closed-loop speed control and autonomous navigation are outside V1.0.


## 网页控制可靠性修复
- 修复控制请求建立期间重复点击被 `busy` 标志直接丢弃的问题：保留最新一次方向请求，完成当前请求后继续处理。
- 心跳改为上一请求完成后再安排下一次，避免定时请求重叠。
- 状态页刷新调整为每秒一次，并在建立运动控制时暂缓状态读取，减少网页请求争用。
- 保留按下运动、松开停车、停止按钮停车、页面失焦停车，以及 ESP32 端 500 ms 通信超时停车机制。


## 网页控制顺序修复
- 为每次方向切换和停车增加递增序号。
- ESP32 只接受最新动作的运动请求；迟到的旧心跳、旧运动和旧停车请求会被拒绝。
- 旧心跳被拒绝时不会误关闭新控制会话。


## 本次修正（基于 2026-12-16 用户反馈）
- 左转/右转的左右轮速度映射互换，以修正实车反馈的转向相反问题。
- 网页加载后提前同步控制动作序号，避免首次按键才进行序号查询而增加启动延迟。
- 保留按住运动、松开停车、心跳超时停车及旧请求序号保护。
- 未改变任何 GPIO、驱动板接线、Wi-Fi 名称/密码、网页地址或轭片升降控制。
- 前进时单轮不转不能仅凭软件 PWM 指令认定为代码问题；若网页状态显示左右 PWM 均为 120 而仍只有一轮转，需进一步检查该侧 TB6612 输出、电机供电和连接。当前环境未安装 Arduino CLI，未能在此处完成 Arduino 编译验证。


## 2026-12-16 网页响应优化（本次）
- 状态轮询由每 1 秒调整为每 2.5 秒，且仅在空闲状态运行。
- 当控制请求建立中、方向按钮按住期间（待执行命令或有效控制会话存在）、停车请求处理中，暂停状态查询。
- 停车请求完成后再触发一次状态刷新，避免状态读取与实时控制请求争用同步 WebServer。
- 保留 180 ms 心跳调度、500 ms ESP32 通信超时停车、控制动作序号保护、原 GPIO 和 Wi-Fi 配置。
- 本次修改仅降低非必要状态请求，不改变电机控制算法、PWM、转向映射或硬件接线。
- 尚未在本环境完成 Arduino IDE 编译、烧录和实机响应测试。

## 本次修正（2026-12-16：轭片电机上电自转）
- 原因：第二块 TB6612FNG 的 PWMA/PWMB/STBY 固定接 3.3V，AIN1 使用的 GPIO5 复位默认内部上拉为高，导致上电窗口内 AIN1=HIGH、AIN2 悬空，电机以 100% 占空比正转。
- `liftMotorBegin()` 提到 `setup()` 最前面，先于 500 ms 延时和行走电机初始化；`motorBegin()` 失败的提前返回分支补 `liftMotorStop()`。
- `liftMotorBegin()` 改为先 `digitalWrite(LOW)` 再 `pinMode(OUTPUT)`，并在末尾显式 `liftMotorStop()`。
- `safetyBegin()` 增加 `liftMotorStop()`。
- 纠正 `liftMotorStop()` 注释：(LOW, LOW) 是停止/高阻，不是短刹车；如需抱闸可改为 (HIGH, HIGH)。
- 引脚分配与网页控制逻辑未改动。bootloader 阶段软件无法覆盖，彻底消除上电自转需加 10kΩ 方向线下拉或把 STBY 改由 GPIO 控制。
- 本次修改未在本机重新编译，烧录前请在 Arduino IDE 执行“验证/编译”。

## 本次修正（2026-12-16：两台轭片升降电机方向相反）
- `config.h` 新增 `LIFT_A_REVERSED` / `LIFT_B_REVERSED` 两个方向取反开关。
- `writeLiftDirection()` 按通道独立取反；默认 `LIFT_B_REVERSED = true`，只反转 B 通道，使两台电机同向升降，无需交换电机输出线。
- 停止逻辑不变，四根方向脚仍输出全 LOW。
