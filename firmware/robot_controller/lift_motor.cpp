#include "lift_motor.h"
#include "config.h"

static bool liftReady = false;

static void writeLiftDirection(bool up) {
    if (!liftReady) return;

    // 两台电机共用同一个「上升/下降」命令，但允许按通道独立取反，
    // 用来修正两台电机安装/绕线方向相反导致的「一侧升、一侧降」。
    // 取反开关在 config.h：LIFT_A_REVERSED / LIFT_B_REVERSED。
    const bool dirA = cfg::LIFT_A_REVERSED ? !up : up;
    const bool dirB = cfg::LIFT_B_REVERSED ? !up : up;

    digitalWrite(cfg::PIN_LIFT_AIN1, dirA ? HIGH : LOW);
    digitalWrite(cfg::PIN_LIFT_AIN2, dirA ? LOW : HIGH);
    digitalWrite(cfg::PIN_LIFT_BIN1, dirB ? HIGH : LOW);
    digitalWrite(cfg::PIN_LIFT_BIN2, dirB ? LOW : HIGH);
}

bool liftMotorBegin() {
    // 顺序很重要：先写输出锁存器为 LOW，再切换为输出模式。
    // 反过来（先 pinMode 再 digitalWrite）时，GPIO5 在切为输出的瞬间
    // 可能先按复位默认上拉输出高电平，多产生一次全速脉冲。
    digitalWrite(cfg::PIN_LIFT_AIN1, LOW);
    digitalWrite(cfg::PIN_LIFT_AIN2, LOW);
    digitalWrite(cfg::PIN_LIFT_BIN1, LOW);
    digitalWrite(cfg::PIN_LIFT_BIN2, LOW);

    pinMode(cfg::PIN_LIFT_AIN1, OUTPUT);
    pinMode(cfg::PIN_LIFT_AIN2, OUTPUT);
    pinMode(cfg::PIN_LIFT_BIN1, OUTPUT);
    pinMode(cfg::PIN_LIFT_BIN2, OUTPUT);

    liftReady = true;

    // 再显式停一次，确保两个通道都是 (IN1, IN2) = (LOW, LOW)。
    liftMotorStop();

    Serial.println("[LIFT] Two lift motors initialized; PWM/STBY are externally tied HIGH.");
    return true;
}

void liftMotorUp() {
    writeLiftDirection(true);
}

void liftMotorDown() {
    writeLiftDirection(false);
}

void liftMotorStop() {
    if (!liftReady) return;
    // 纠正原注释：TB6612FNG 真值表中 IN1=IN2=LOW 是停止（输出高阻，电机自由滑行），
    // 不是短刹车；短刹车需要 IN1=IN2=HIGH。
    // 本板 PWM/STBY 固定接 3.3V，停止后轭片可能因自重回落。
    // 若需要停止时抱闸保持位置，把下面四行全部改成 HIGH，
    // 但需先确认电机堵转电流、驱动发热和机构受力可接受。
    digitalWrite(cfg::PIN_LIFT_AIN1, LOW);
    digitalWrite(cfg::PIN_LIFT_AIN2, LOW);
    digitalWrite(cfg::PIN_LIFT_BIN1, LOW);
    digitalWrite(cfg::PIN_LIFT_BIN2, LOW);
}
