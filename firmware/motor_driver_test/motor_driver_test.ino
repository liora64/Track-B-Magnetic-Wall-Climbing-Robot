/* =============================================================
 *  TB6612FNG 双电机驱动验证程序 —— 对应 Issue #20
 * -------------------------------------------------------------
 *  目的：按 #20 的测试任务逐项跑一遍，串口直接输出 CSV，
 *        粘贴进 docs/test/motor_driver_data.csv 即可。
 *
 *  流程（全自动，约 55 秒）：
 *    A 通道 正转 5 档 -> 反转 5 档 -> 停止
 *    B 通道 正转 5 档 -> 反转 5 档 -> 停止
 *    双电机 同正 / 同反 / 分别停 / 同时停
 *
 *  PWM 档位：50 / 100 / 150 / 200 / 255（8bit，255 = 100%）
 *  每档持续 1500ms，档间停车 500ms
 * -------------------------------------------------------------
 *  烧录：Arduino IDE 选 ESP32-WROOM-32，波特率 115200
 *  注意：电机务必台架固定；首次测试用低压限流电源；
 *        不得人为堵转（#20 明确禁止）
 * ============================================================= */

#include <Arduino.h>

/* ---------------- 引脚（与 robot_controller/config.h 一致） ---------------- */
#define PIN_PWMA  25
#define PIN_AIN1  26
#define PIN_AIN2  27

#define PIN_PWMB  13
#define PIN_BIN1  16
#define PIN_BIN2  17

#define PIN_STBY  14

#define ENC_A_PIN 18   // 电机 A 编码器 A 相
#define ENC_B_PIN 19   // 电机 A 编码器 B 相
#define ENC_C_PIN 21   // 电机 B 编码器 A 相
#define ENC_D_PIN 22   // 电机 B 编码器 B 相

/* ---------------- PWM ---------------- */
#define PWM_FREQ_HZ 20000
#define PWM_RES_BIT 8
#define PWM_FULL    ((1 << PWM_RES_BIT) - 1)
#define CH_A 0
#define CH_B 1

/* ---------------- 编码器（四倍频） ---------------- */
volatile int32_t encACount = 0;
volatile int32_t encBCount = 0;
volatile uint8_t encAPrev = 0;
volatile uint8_t encBPrev = 0;

static const int8_t QUAD[16] = {
   0, -1,  1,  0,
   1,  0,  0, -1,
  -1,  0,  0,  1,
   0,  1, -1,  0
};

void IRAM_ATTR isrEncA() {
  uint8_t cur = (uint8_t)((digitalRead(ENC_A_PIN) << 1) | digitalRead(ENC_B_PIN));
  encACount += QUAD[(encAPrev << 2) | cur];
  encAPrev = cur;
}

void IRAM_ATTR isrEncB() {
  uint8_t cur = (uint8_t)((digitalRead(ENC_C_PIN) << 1) | digitalRead(ENC_D_PIN));
  encBCount += QUAD[(encBPrev << 2) | cur];
  encBPrev = cur;
}

/* ---------------- PWM 兼容层 ---------------- */
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
  static inline void pwmInit(uint8_t pin, uint8_t ch) { ledcAttach(pin, PWM_FREQ_HZ, PWM_RES_BIT); }
  static inline void pwmOut(uint8_t pin, uint8_t ch, uint8_t v) { ledcWrite(pin, v); }
#else
  static inline void pwmInit(uint8_t pin, uint8_t ch) {
    ledcSetup(ch, PWM_FREQ_HZ, PWM_RES_BIT);
    ledcAttachPin(pin, ch);
  }
  static inline void pwmOut(uint8_t pin, uint8_t ch, uint8_t v) { ledcWrite(ch, v); }
#endif

/* ---------------- 底层输出 ---------------- */
void setMotorA(int duty) {
  if (duty >  PWM_FULL) duty =  PWM_FULL;
  if (duty < -PWM_FULL) duty = -PWM_FULL;
  if (duty >= 0) {
    digitalWrite(PIN_AIN1, HIGH); digitalWrite(PIN_AIN2, LOW);
    pwmOut(PIN_PWMA, CH_A, (uint8_t)duty);
  } else {
    digitalWrite(PIN_AIN1, LOW);  digitalWrite(PIN_AIN2, HIGH);
    pwmOut(PIN_PWMA, CH_A, (uint8_t)(-duty));
  }
}

void setMotorB(int duty) {
  if (duty >  PWM_FULL) duty =  PWM_FULL;
  if (duty < -PWM_FULL) duty = -PWM_FULL;
  if (duty >= 0) {
    digitalWrite(PIN_BIN1, HIGH); digitalWrite(PIN_BIN2, LOW);
    pwmOut(PIN_PWMB, CH_B, (uint8_t)duty);
  } else {
    digitalWrite(PIN_BIN1, LOW);  digitalWrite(PIN_BIN2, HIGH);
    pwmOut(PIN_PWMB, CH_B, (uint8_t)(-duty));
  }
}

void stopAll() {
  setMotorA(0);
  setMotorB(0);
}

/* ---------------- 单步测试 + CSV 输出 ---------------- */
// ch: 'A' / 'B'；dir: +1 正转 / -1 反转 / 0 停止
void stepSingle(char ch, int dir, int pwm, uint16_t ms) {
  int32_t c0 = (ch == 'A') ? encACount : encBCount;

  int duty = dir * pwm;
  if (ch == 'A') setMotorA(duty); else setMotorB(duty);

  uint32_t t0 = millis();
  while (millis() - t0 < ms) delay(5);
  uint32_t dt = millis() - t0;

  int32_t pulses = ((ch == 'A') ? encACount : encBCount) - c0;
  float pps = (dt > 0) ? (pulses * 1000.0f / (float)dt) : 0.0f;

  const char* dirStr = (dir > 0) ? "forward" : ((dir < 0) ? "reverse" : "stop");

  Serial.printf("%c,%s,%d,%lu,%ld,%.1f,\n",
                ch, dirStr, pwm, (unsigned long)dt, (long)pulses, pps);

  if (dir != 0) {           // 档间停车
    if (ch == 'A') setMotorA(0); else setMotorB(0);
    delay(500);
  }
}

/* ---------------- 双电机测试 ---------------- */
void stepBoth(int dutyA, int dutyB, const char* note, uint16_t ms) {
  int32_t a0 = encACount, b0 = encBCount;

  setMotorA(dutyA);
  setMotorB(dutyB);

  uint32_t t0 = millis();
  while (millis() - t0 < ms) delay(5);
  uint32_t dt = millis() - t0;

  int32_t pa = encACount - a0;
  int32_t pb = encBCount - b0;
  float ppsA = (dt > 0) ? (pa * 1000.0f / (float)dt) : 0.0f;
  float ppsB = (dt > 0) ? (pb * 1000.0f / (float)dt) : 0.0f;

  // 双电机工况拆成两行输出，保证每列都是纯数值，方便 Excel 直接分析
  Serial.printf("A,%s,%d,%lu,%ld,%.1f,%s\n",
                (dutyA > 0) ? "forward" : ((dutyA < 0) ? "reverse" : "stop"),
                abs(dutyA), (unsigned long)dt, (long)pa, ppsA, note);
  Serial.printf("B,%s,%d,%lu,%ld,%.1f,%s\n",
                (dutyB > 0) ? "forward" : ((dutyB < 0) ? "reverse" : "stop"),
                abs(dutyB), (unsigned long)dt, (long)pb, ppsB, note);
}

/* ---------------- 全流程 ---------------- */
const int PWM_LEVELS[5] = {50, 100, 150, 200, 255};

void runAll() {
  // ---- A 通道 ----
  for (int d = 0; d < 2; d++) {
    int dir = (d == 0) ? 1 : -1;
    for (int i = 0; i < 5; i++) stepSingle('A', dir, PWM_LEVELS[i], 1500);
  }
  stepSingle('A', 0, 0, 500);

  // ---- B 通道 ----
  for (int d = 0; d < 2; d++) {
    int dir = (d == 0) ? 1 : -1;
    for (int i = 0; i < 5; i++) stepSingle('B', dir, PWM_LEVELS[i], 1500);
  }
  stepSingle('B', 0, 0, 500);

  // ---- 双电机 ----
  stepBoth(150, 150, "both_forward", 2000);
  stepBoth(-150, -150, "both_reverse", 2000);
  stepBoth(0, 150, "A_stop_B_run", 2000);
  stepBoth(0, 0, "both_stop", 2000);
}

/* ---------------- 入口 ---------------- */
void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(PIN_AIN1, OUTPUT); digitalWrite(PIN_AIN1, LOW);
  pinMode(PIN_AIN2, OUTPUT); digitalWrite(PIN_AIN2, LOW);
  pinMode(PIN_BIN1, OUTPUT); digitalWrite(PIN_BIN1, LOW);
  pinMode(PIN_BIN2, OUTPUT); digitalWrite(PIN_BIN2, LOW);

  pinMode(PIN_STBY, OUTPUT);
  digitalWrite(PIN_STBY, HIGH);      // 使能驱动

  pwmInit(PIN_PWMA, CH_A);
  pwmInit(PIN_PWMB, CH_B);
  pwmOut(PIN_PWMA, CH_A, 0);
  pwmOut(PIN_PWMB, CH_B, 0);

  pinMode(ENC_A_PIN, INPUT_PULLUP);
  pinMode(ENC_B_PIN, INPUT_PULLUP);
  pinMode(ENC_C_PIN, INPUT_PULLUP);
  pinMode(ENC_D_PIN, INPUT_PULLUP);
  encAPrev = (uint8_t)((digitalRead(ENC_A_PIN) << 1) | digitalRead(ENC_B_PIN));
  encBPrev = (uint8_t)((digitalRead(ENC_C_PIN) << 1) | digitalRead(ENC_D_PIN));

  attachInterrupt(digitalPinToInterrupt(ENC_A_PIN), isrEncA, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENC_B_PIN), isrEncA, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENC_C_PIN), isrEncB, CHANGE);
  attachInterrupt(digitalPinToInterrupt(ENC_D_PIN), isrEncB, CHANGE);

  Serial.println();
  Serial.println("# TB6612FNG dual motor driver test - Issue #20");
  Serial.println("# 3 秒后开始，请确认电机已台架固定");
  Serial.println("channel,dir,pwm_cmd,duration_ms,pulses,pps,note");
  delay(3000);

  runAll();

  Serial.println("# ALL DONE");
}

void loop() {
  // 测试在 setup 中一次性完成，loop 留空
  delay(1000);
}
