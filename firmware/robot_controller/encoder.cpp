#include "encoder.h"
#include "config.h"

#include "driver/gpio.h"

// 两台电机的编码器计数
static volatile int32_t leftEncoderCount = 0;
static volatile int32_t rightEncoderCount = 0;

// 上一次 AB 相状态
static volatile uint8_t leftPreviousState = 0;
static volatile uint8_t rightPreviousState = 0;

// ESP32 中断保护锁
static portMUX_TYPE encoderMux = portMUX_INITIALIZER_UNLOCKED;

// ISR 中读取 AB 相状态。
// 使用 ESP-IDF GPIO 读取接口，避免在中断中调用 Arduino 高层 digitalRead。
static inline uint8_t IRAM_ATTR readEncoderState(uint8_t pinA, uint8_t pinB) {
    uint8_t a = static_cast<uint8_t>(gpio_get_level(static_cast<gpio_num_t>(pinA)));
    uint8_t b = static_cast<uint8_t>(gpio_get_level(static_cast<gpio_num_t>(pinB)));
    return (a << 1) | b;
}

// 根据 AB 相变化更新计数
static inline void IRAM_ATTR updateEncoder(
    volatile int32_t &count,
    volatile uint8_t &previousState,
    uint8_t currentState
) {
    uint8_t transition = (previousState << 2) | currentState;

    switch (transition) {
        case 0b0001:
        case 0b0111:
        case 0b1110:
        case 0b1000:
            count++;
            break;

        case 0b0010:
        case 0b1011:
        case 0b1101:
        case 0b0100:
            count--;
            break;

        default:
            break;
    }

    previousState = currentState;
}

// 电机1编码器中断
static void IRAM_ATTR leftEncoderISR() {
    portENTER_CRITICAL_ISR(&encoderMux);

    uint8_t state = readEncoderState(
        cfg::PIN_ENC1_A,
        cfg::PIN_ENC1_B
    );

    updateEncoder(leftEncoderCount, leftPreviousState, state);

    portEXIT_CRITICAL_ISR(&encoderMux);
}

// 电机2编码器中断
static void IRAM_ATTR rightEncoderISR() {
    portENTER_CRITICAL_ISR(&encoderMux);

    uint8_t state = readEncoderState(
        cfg::PIN_ENC2_A,
        cfg::PIN_ENC2_B
    );

    updateEncoder(rightEncoderCount, rightPreviousState, state);

    portEXIT_CRITICAL_ISR(&encoderMux);
}

// 初始化编码器
bool encoderBegin() {
    pinMode(cfg::PIN_ENC1_A, INPUT_PULLUP);
    pinMode(cfg::PIN_ENC1_B, INPUT_PULLUP);
    pinMode(cfg::PIN_ENC2_A, INPUT_PULLUP);
    pinMode(cfg::PIN_ENC2_B, INPUT_PULLUP);

    portENTER_CRITICAL(&encoderMux);

    leftEncoderCount = 0;
    rightEncoderCount = 0;

    leftPreviousState = readEncoderState(
        cfg::PIN_ENC1_A,
        cfg::PIN_ENC1_B
    );

    rightPreviousState = readEncoderState(
        cfg::PIN_ENC2_A,
        cfg::PIN_ENC2_B
    );

    portEXIT_CRITICAL(&encoderMux);

    attachInterrupt(
        digitalPinToInterrupt(cfg::PIN_ENC1_A),
        leftEncoderISR,
        CHANGE
    );

    attachInterrupt(
        digitalPinToInterrupt(cfg::PIN_ENC1_B),
        leftEncoderISR,
        CHANGE
    );

    attachInterrupt(
        digitalPinToInterrupt(cfg::PIN_ENC2_A),
        rightEncoderISR,
        CHANGE
    );

    attachInterrupt(
        digitalPinToInterrupt(cfg::PIN_ENC2_B),
        rightEncoderISR,
        CHANGE
    );

    Serial.println("[ENCODER] Initialization successful");
    return true;
}

// 读取电机1计数
int32_t encoderGetLeftCount() {
    int32_t value;
    portENTER_CRITICAL(&encoderMux);
    value = leftEncoderCount;
    portEXIT_CRITICAL(&encoderMux);
    return value;
}

// 读取电机2计数
int32_t encoderGetRightCount() {
    int32_t value;
    portENTER_CRITICAL(&encoderMux);
    value = rightEncoderCount;
    portEXIT_CRITICAL(&encoderMux);
    return value;
}

// 同时读取两台电机计数
void encoderGetCounts(int32_t &left, int32_t &right) {
    portENTER_CRITICAL(&encoderMux);
    left = leftEncoderCount;
    right = rightEncoderCount;
    portEXIT_CRITICAL(&encoderMux);
}

// 清零计数
void encoderResetCounts() {
    portENTER_CRITICAL(&encoderMux);

    leftEncoderCount = 0;
    rightEncoderCount = 0;

    leftPreviousState = readEncoderState(
        cfg::PIN_ENC1_A,
        cfg::PIN_ENC1_B
    );

    rightPreviousState = readEncoderState(
        cfg::PIN_ENC2_A,
        cfg::PIN_ENC2_B
    );

    portEXIT_CRITICAL(&encoderMux);
}
