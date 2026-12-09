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
