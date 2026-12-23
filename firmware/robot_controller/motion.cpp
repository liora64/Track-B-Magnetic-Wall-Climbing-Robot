
#include "motion.h"
#include "motor.h"

// 默认速度
static int defaultSpeed = 120;

// 限制速度范围
static int clampMotionSpeed(int speed) {
    if (speed > 255) return 255;
    if (speed < -255) return -255;
    return speed;
}

// 初始化运动控制模块
bool motionBegin() {
    defaultSpeed = 120;

    // 电机模块必须先初始化
    if (!motorIsReady()) {
        Serial.println("[MOTION] Motor is not ready!");
        return false;
    }

    motorStop();

    Serial.println("[MOTION] Initialization successful.");

    return true;
}

// 设置默认速度
void motionSetSpeed(int speed) {
    if (speed < 0) speed = 0;
    if (speed > 255) speed = 255;

    defaultSpeed = speed;
}

// 获取默认速度
int motionGetSpeed() {
    return defaultSpeed;
}

// 前进：左右轮同向
void motionForward() {
    motorSetSpeeds(defaultSpeed, defaultSpeed);
}

// 后退：左右轮反向
void motionBackward() {
    motorSetSpeeds(-defaultSpeed, -defaultSpeed);
}

// 按当前实车反馈修正转向映射：左转、右转与旧版本相反。
// 不改变左右轮 GPIO、驱动接线或前进/后退映射。
void motionTurnLeft() {
    motorSetSpeeds(defaultSpeed, -defaultSpeed);
}

// 右转：左轮反转，右轮正转
void motionTurnRight() {
    motorSetSpeeds(-defaultSpeed, defaultSpeed);
}

// 独立控制左右轮
void motionSetWheels(int leftSpeed, int rightSpeed) {
    leftSpeed = clampMotionSpeed(leftSpeed);
    rightSpeed = clampMotionSpeed(rightSpeed);

    motorSetSpeeds(leftSpeed, rightSpeed);
}

// 停止
void motionStop() {
    motorStop();
}
