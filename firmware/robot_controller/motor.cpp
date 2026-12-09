
#include "motor.h"
#include "config.h"

// 电机模块内部状态
static bool motorReady = false;
static bool standbyEnabled = false;

static int currentLeftSpeed = 0;
static int currentRightSpeed = 0;

// 限制速度范围
static int clampSpeed(int speed) {
    if (speed > cfg::PWM_FULL) {
        return cfg::PWM_FULL;
    }

    if (speed < -static_cast<int>(cfg::PWM_FULL)) {
        return -static_cast<int>(cfg::PWM_FULL);
    }

    return speed;
}

// 底层电机输出
static void writeMotor(
    uint8_t in1,
    uint8_t in2,
    uint8_t pwmPin,
    int speed
) {
    speed = clampSpeed(speed);

    // 未初始化或驱动器处于待机状态
    if (!motorReady || !standbyEnabled) {
        digitalWrite(in1, LOW);
        digitalWrite(in2, LOW);
        ledcWrite(pwmPin, 0);
        return;
    }

    if (speed > 0) {
        digitalWrite(in1, HIGH);
        digitalWrite(in2, LOW);
        ledcWrite(pwmPin, speed);
    }
    else if (speed < 0) {
        digitalWrite(in1, LOW);
        digitalWrite(in2, HIGH);
        ledcWrite(pwmPin, -speed);
    }
    else {
        digitalWrite(in1, LOW);
        digitalWrite(in2, LOW);
        ledcWrite(pwmPin, 0);
    }
}

// 初始化
bool motorBegin() {
    // 首先关闭驱动器
    pinMode(cfg::PIN_STBY, OUTPUT);
    digitalWrite(cfg::PIN_STBY, LOW);

    standbyEnabled = false;
    motorReady = false;

    // 配置方向引脚
    pinMode(cfg::PIN_AIN1, OUTPUT);
    pinMode(cfg::PIN_AIN2, OUTPUT);
    pinMode(cfg::PIN_BIN1, OUTPUT);
    pinMode(cfg::PIN_BIN2, OUTPUT);

    digitalWrite(cfg::PIN_AIN1, LOW);
    digitalWrite(cfg::PIN_AIN2, LOW);
    digitalWrite(cfg::PIN_BIN1, LOW);
    digitalWrite(cfg::PIN_BIN2, LOW);

    // ESP32 Arduino Core 3.x PWM 初始化
    bool pwmAReady = ledcAttach(
        cfg::PIN_PWMA,
        cfg::PWM_FREQ_HZ,
        cfg::PWM_RES_BITS
    );

    bool pwmBReady = ledcAttach(
        cfg::PIN_PWMB,
        cfg::PWM_FREQ_HZ,
        cfg::PWM_RES_BITS
    );

    if (!pwmAReady || !pwmBReady) {
        Serial.println("[MOTOR] PWM initialization failed!");
        return false;
    }

    // 初始化 PWM 为 0
    ledcWrite(cfg::PIN_PWMA, 0);
    ledcWrite(cfg::PIN_PWMB, 0);

    currentLeftSpeed = 0;
    currentRightSpeed = 0;

    motorReady = true;

    Serial.println("[MOTOR] Initialization successful.");
    Serial.println("[MOTOR] STBY is LOW.");

    return true;
}

// 设置左电机
void motorSetLeft(int speed) {
    currentLeftSpeed = clampSpeed(speed);

    writeMotor(
        cfg::PIN_AIN1,
        cfg::PIN_AIN2,
        cfg::PIN_PWMA,
        currentLeftSpeed
    );
}

// 设置右电机
void motorSetRight(int speed) {
    currentRightSpeed = clampSpeed(speed);

    writeMotor(
        cfg::PIN_BIN1,
        cfg::PIN_BIN2,
        cfg::PIN_PWMB,
        currentRightSpeed
    );
}

// 同时设置左右电机
void motorSetSpeeds(int leftSpeed, int rightSpeed) {
    motorSetLeft(leftSpeed);
    motorSetRight(rightSpeed);
}

// 停止电机
void motorStop() {
    currentLeftSpeed = 0;
    currentRightSpeed = 0;

    if (motorReady) {
        ledcWrite(cfg::PIN_PWMA, 0);
        ledcWrite(cfg::PIN_PWMB, 0);
    }

    digitalWrite(cfg::PIN_AIN1, LOW);
    digitalWrite(cfg::PIN_AIN2, LOW);
    digitalWrite(cfg::PIN_BIN1, LOW);
    digitalWrite(cfg::PIN_BIN2, LOW);
}

// 控制 STBY
void motorSetStandby(bool enabled) {
    if (!motorReady) {
        digitalWrite(cfg::PIN_STBY, LOW);
        standbyEnabled = false;
        return;
    }

    if (!enabled) {
        motorStop();
        digitalWrite(cfg::PIN_STBY, LOW);
        standbyEnabled = false;
        return;
    }

    // 先确保 PWM 为零，再使能驱动器
    motorStop();

    digitalWrite(cfg::PIN_STBY, HIGH);
    standbyEnabled = true;
}

// 查询当前左右轮 PWM 指令
int motorGetLeftSpeed() {
    return currentLeftSpeed;
}

int motorGetRightSpeed() {
    return currentRightSpeed;
}

// 查询初始化状态
bool motorIsReady() {
    return motorReady;
}
