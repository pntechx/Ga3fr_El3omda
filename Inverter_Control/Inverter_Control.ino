#include <Arduino.h>
#include "driver/mcpwm.h"

#ifndef LED_BUILTIN
  #define LED_BUILTIN 2
#endif
const int PIN_STATUS_LED = LED_BUILTIN;

// تعريف البنات المطلوبة للـ 3 فازات (High-Side و Low-Side لكل فازة)
// Phase A (U)
const int PIN_PWM_A_H = 26;
const int PIN_PWM_A_L = 25;
// Phase B (V)
const int PIN_PWM_B_H = 27;
const int PIN_PWM_B_L = 14;
// Phase C (W)
const int PIN_PWM_C_H = 32;
const int PIN_PWM_C_L = 33;

// تعريف بنات قياس الجهد (ADC) من الدائرة
const int PIN_ADC_VA = 39; // VN (Phase A)
const int PIN_ADC_VB = 36; // VP (Phase B)
const int PIN_ADC_VN = 34; // G34 (Neutral)

// معامل تكبير مجزئ الجهد: (RH + RL) / RL = (100k + 10k) / 10k = 11.0
const float VOLTAGE_DIVIDER_RATIO = (100.0 + 10.0) / 10.0;

// متغيرات حساب الـ RMS للجهود
double sumSq_VA  = 0.0;
double sumSq_VB  = 0.0;
double sumSq_VN  = 0.0;
double sumSq_VAB = 0.0;
double sumSq_VAN = 0.0;
uint32_t sampleCount = 0;

float rms_VA  = 0.0;
float rms_VB  = 0.0;
float rms_VN  = 0.0;
float rms_VAB = 0.0;
float rms_VAN = 0.0;

// أوضاع التشغيل
enum ModulationMode { MODE_SPWM, MODE_SVPWM, MODE_SQUARE };
ModulationMode currentMode = MODE_SPWM;

// متغيرات التحكم
uint32_t switchingFreq = 31250; // تردد الـ Carrier (Hz)
float outputFreq = 50.0;        // تردد الخرج (Hz)
float modIndex = 0.86;          // نسبة التعديل (0.10 إلى 1.00)
uint32_t deadtimeVal = 6;       // بوحدة 100ns (6 = 600ns)
int direction = 1;              // 1 = Forward (A-B-C), -1 = Reverse (A-C-B)
bool isRunning = false;         // حالة التشغيل (Run / Stop)
bool autoPrint = true;          // تفعيل/إيقاف الطباعة التلقائية للجهود

String serialBuffer = "";

// إيقاف فوري وآمن للـ 6 موسفت (كل المخارج LOW)
void stopInverter() {
  isRunning = false;
  mcpwm_timer_t timers[3] = {MCPWM_TIMER_0, MCPWM_TIMER_1, MCPWM_TIMER_2};
  for (int i = 0; i < 3; i++) {
    mcpwm_deadtime_disable(MCPWM_UNIT_0, timers[i]);
    mcpwm_set_signal_low(MCPWM_UNIT_0, timers[i], MCPWM_OPR_A);
    mcpwm_set_signal_low(MCPWM_UNIT_0, timers[i], MCPWM_OPR_B);
  }
  digitalWrite(PIN_STATUS_LED, LOW);
  Serial.println("\n>>> INVERTER STOPPED (All 6 Gates LOW) <<<");
}

// إعادة تشغيل المخارج مع الـ Deadtime
void startInverter() {
  mcpwm_timer_t timers[3] = {MCPWM_TIMER_0, MCPWM_TIMER_1, MCPWM_TIMER_2};
  for (int i = 0; i < 3; i++) {
    mcpwm_set_duty_type(MCPWM_UNIT_0, timers[i], MCPWM_OPR_A, MCPWM_DUTY_MODE_0);
    mcpwm_set_duty_type(MCPWM_UNIT_0, timers[i], MCPWM_OPR_B, MCPWM_DUTY_MODE_0);
    mcpwm_deadtime_enable(MCPWM_UNIT_0, timers[i], MCPWM_ACTIVE_HIGH_COMPLIMENT_MODE, deadtimeVal, deadtimeVal);
  }
  isRunning = true;
  digitalWrite(PIN_STATUS_LED, HIGH);
  Serial.println("\n>>> INVERTER RUNNING <<<");
}

// تحديث الـ Deadtime للـ 3 تايمرات
void applyDeadtime(uint32_t dt) {
  deadtimeVal = dt;
  if (isRunning) {
    mcpwm_deadtime_enable(MCPWM_UNIT_0, MCPWM_TIMER_0, MCPWM_ACTIVE_HIGH_COMPLIMENT_MODE, deadtimeVal, deadtimeVal);
    mcpwm_deadtime_enable(MCPWM_UNIT_0, MCPWM_TIMER_1, MCPWM_ACTIVE_HIGH_COMPLIMENT_MODE, deadtimeVal, deadtimeVal);
    mcpwm_deadtime_enable(MCPWM_UNIT_0, MCPWM_TIMER_2, MCPWM_ACTIVE_HIGH_COMPLIMENT_MODE, deadtimeVal, deadtimeVal);
  }
}

// دالة قراءة وعرض الجهود بشكل منظم
void printVoltages() {
  Serial.print("[VOLTAGES RMS]  ");
  Serial.print("VA: ");   Serial.print(rms_VA, 2);  Serial.print(" V  |  ");
  Serial.print("VB: ");   Serial.print(rms_VB, 2);  Serial.print(" V  |  ");
  Serial.print("VN: ");   Serial.print(rms_VN, 2);  Serial.print(" V  |  ");
  Serial.print("VAB: ");  Serial.print(rms_VAB, 2); Serial.print(" V  |  ");
  Serial.print("VAN: ");  Serial.print(rms_VAN, 2); Serial.println(" V");
}

// طباعة الحالة الحالية
void printStatus() {
  Serial.println("\n================ INVERTER STATUS ================");
  Serial.print("State            : "); Serial.println(isRunning ? "RUNNING" : "STOPPED");
  Serial.print("Modulation Mode  : ");
  if (currentMode == MODE_SPWM)        Serial.println("SPWM");
  else if (currentMode == MODE_SVPWM)  Serial.println("SVPWM (Space Vector)");
  else                                 Serial.println("SQUARE WAVE (180 deg)");
  Serial.print("Output Frequency : "); Serial.print(outputFreq, 1); Serial.println(" Hz");
  Serial.print("Modulation Index : "); Serial.print(modIndex * 100.0, 0); Serial.println(" %");
  Serial.print("Switching Freq   : "); Serial.print(switchingFreq); Serial.println(" Hz");
  Serial.print("Deadtime         : "); Serial.print(deadtimeVal * 100); Serial.println(" ns");
  Serial.print("Direction        : "); Serial.println(direction == 1 ? "FORWARD (A-B-C)" : "REVERSE (A-C-B)");
  Serial.println("-------------------------------------------------");
  printVoltages();
  Serial.println("=================================================\n");
}

void processCommand(String cmd) {
  cmd.trim();
  if (cmd.length() == 0) return;

  char key = tolower(cmd.charAt(0));
  String valStr = cmd.substring(1);

  if (key == 's') {
    currentMode = MODE_SPWM;
    Serial.println("[CMD] Mode -> SPWM");
  } else if (key == 'v') {
    currentMode = MODE_SVPWM;
    Serial.println("[CMD] Mode -> SVPWM (Space Vector Modulation)");
  } else if (key == 'q') {
    currentMode = MODE_SQUARE;
    Serial.println("[CMD] Mode -> SQUARE WAVE");
  } else if (key == 'x') {
    stopInverter();
  } else if (key == 'o') {
    if (!isRunning) startInverter();
    else Serial.println("[INFO] Already running.");
  } else if (key == 'r') {
    direction = -direction;
    Serial.println(direction == 1 ? "[CMD] Direction -> FORWARD (A-B-C)" : "[CMD] Direction -> REVERSE (A-C-B)");
  } else if (key == 'p') {
    autoPrint = !autoPrint;
    Serial.print("[CMD] Auto Voltage Print -> "); Serial.println(autoPrint ? "ON" : "OFF");
  } else if (key == '?') {
    printStatus();
  } else if (key == 'f') {
    float newF = valStr.toFloat();
    if (newF >= 1.0 && newF <= 200.0) {
      outputFreq = newF;
      Serial.print("[CMD] Output Freq -> "); Serial.print(outputFreq, 1); Serial.println(" Hz");
    } else {
      Serial.println("[ERR] Invalid! Use f1 to f200 (Hz).");
    }
  } else if (key == 'm') {
    float newM = valStr.toFloat();
    if (newM >= 10.0 && newM <= 100.0) {
      modIndex = newM / 100.0;
      Serial.print("[CMD] Modulation Index -> "); Serial.print(newM, 0); Serial.println(" %");
    } else {
      Serial.println("[ERR] Invalid! Use m10 to m100 (%).");
    }
  } else if (key == 'd') {
    long newD = valStr.toInt();
    if (newD >= 2 && newD <= 50) {
      applyDeadtime((uint32_t)newD);
      Serial.print("[CMD] Deadtime -> "); Serial.print(deadtimeVal * 100); Serial.println(" ns");
    } else {
      Serial.println("[ERR] Invalid! Use d2 to d50 (200ns to 5000ns).");
    }
  } else if (key == 'c' || isDigit(key)) {
    long newFreq = (key == 'c') ? valStr.toInt() : cmd.toInt();
    if (newFreq >= 1000 && newFreq <= 100000) {
      switchingFreq = (uint32_t)newFreq;
      mcpwm_set_frequency(MCPWM_UNIT_0, MCPWM_TIMER_0, switchingFreq);
      mcpwm_set_frequency(MCPWM_UNIT_0, MCPWM_TIMER_1, switchingFreq);
      mcpwm_set_frequency(MCPWM_UNIT_0, MCPWM_TIMER_2, switchingFreq);
      Serial.print("[CMD] Switching Freq -> "); Serial.print(switchingFreq); Serial.println(" Hz");
    } else {
      Serial.println("[ERR] Invalid! Carrier freq must be 1000 to 100000 Hz.");
    }
  } else {
    Serial.println("[ERR] Unknown command. Send '?' for status.");
  }
}

void handleSerial() {
  while (Serial.available() > 0) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (serialBuffer.length() > 0) {
        processCommand(serialBuffer);
        serialBuffer = "";
      }
    } else {
      serialBuffer += c;
    }
  }
}

// أخذ عينات الجهد وحساب قيم الـ RMS مباشرة بدون أي Offset أو Gain
void sampleVoltages() {
  float va_inst = (analogReadMilliVolts(PIN_ADC_VA) / 1000.0) * VOLTAGE_DIVIDER_RATIO;
  float vb_inst = (analogReadMilliVolts(PIN_ADC_VB) / 1000.0) * VOLTAGE_DIVIDER_RATIO;
  float vn_inst = (analogReadMilliVolts(PIN_ADC_VN) / 1000.0) * VOLTAGE_DIVIDER_RATIO;

  float vab_inst = va_inst - vb_inst;
  float van_inst = va_inst - vn_inst;

  sumSq_VA  += (double)va_inst  * va_inst;
  sumSq_VB  += (double)vb_inst  * vb_inst;
  sumSq_VN  += (double)vn_inst  * vn_inst;
  sumSq_VAB += (double)vab_inst * vab_inst;
  sumSq_VAN += (double)van_inst * van_inst;
  sampleCount++;
}

void setup() {
  // 1. إجبار كل البنات والليد على LOW في أول سطر قبل أي حاجة لمنع الـ Floating
  pinMode(PIN_STATUS_LED, OUTPUT);
  digitalWrite(PIN_STATUS_LED, LOW);

  const int pwmPins[6] = {PIN_PWM_A_H, PIN_PWM_A_L, PIN_PWM_B_H, PIN_PWM_B_L, PIN_PWM_C_H, PIN_PWM_C_L};
  for (int i = 0; i < 6; i++) {
    pinMode(pwmPins[i], OUTPUT);
    digitalWrite(pwmPins[i], LOW);
  }

  // إعداد دقة الـ ADC
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);

  Serial.begin(115200);
  Serial.println("\n=================================================");
  Serial.println("  3-Phase Inverter Ready (SPWM / SVPWM / Square) ");
  Serial.println("=================================================");
  Serial.println("Commands: s, v, q, f<Hz>, m<%>, c<Hz>, d<x100ns>, r, x, o, p (toggle print), ?");
  Serial.println("Waiting 3 seconds (All 6 Gates LOW)...");

  // 2. الانتظار 3 ثواني وكل المخارج LOW بالفعل
  delay(3000);

  // 3. ربط البنات بوحدة MCPWM0 للـ 3 فازات
  mcpwm_gpio_init(MCPWM_UNIT_0, MCPWM0A, PIN_PWM_A_H);
  mcpwm_gpio_init(MCPWM_UNIT_0, MCPWM0B, PIN_PWM_A_L);

  mcpwm_gpio_init(MCPWM_UNIT_0, MCPWM1A, PIN_PWM_B_H);
  mcpwm_gpio_init(MCPWM_UNIT_0, MCPWM1B, PIN_PWM_B_L);

  mcpwm_gpio_init(MCPWM_UNIT_0, MCPWM2A, PIN_PWM_C_H);
  mcpwm_gpio_init(MCPWM_UNIT_0, MCPWM2B, PIN_PWM_C_L);

  // 4. إعدادات التايمرات وتردد الـ PWM
  mcpwm_config_t pwm_config;
  pwm_config.frequency = switchingFreq;            // تردد الإشارة الحاملة (Carrier)
  pwm_config.cmpr_a = 50.0;                        // نسبة التشغيل المبدئية A
  pwm_config.cmpr_b = 50.0;                        // نسبة التشغيل المبدئية B
  pwm_config.counter_mode = MCPWM_UP_DOWN_COUNTER; // وضع Phase Correct PWM (ضروري للـ SVPWM)
  pwm_config.duty_mode = MCPWM_DUTY_MODE_0;        // Active High

  mcpwm_init(MCPWM_UNIT_0, MCPWM_TIMER_0, &pwm_config);
  mcpwm_init(MCPWM_UNIT_0, MCPWM_TIMER_1, &pwm_config);
  mcpwm_init(MCPWM_UNIT_0, MCPWM_TIMER_2, &pwm_config);

  // 5. تشغيل الـ Built-in LED وتفعيل المخارج والـ Deadtime
  startInverter();
  printStatus();
}

void loop() {
  handleSerial();

  static unsigned long lastSampleMicros = 0;
  static unsigned long lastPrintMillis = 0;
  unsigned long nowMicros = micros();
  unsigned long nowMillis = millis();

  // أخذ عينة جهد كل 500 ميكروثانية (2kHz) سواء الإنفرتر يعمل أو متوقف
  if (nowMicros - lastSampleMicros >= 500) {
    lastSampleMicros = nowMicros;
    sampleVoltages();
  }

  // حساب وطباعة الـ RMS كل 500 مللي ثانية (نصف ثانية)
  if (nowMillis - lastPrintMillis >= 500) {
    lastPrintMillis = nowMillis;
    if (sampleCount > 0) {
      rms_VA  = sqrt(sumSq_VA  / sampleCount);
      rms_VB  = sqrt(sumSq_VB  / sampleCount);
      rms_VN  = sqrt(sumSq_VN  / sampleCount);
      rms_VAB = sqrt(sumSq_VAB / sampleCount);
      rms_VAN = sqrt(sumSq_VAN / sampleCount);

      // تصفير ضوضاء السكون الخاصة بـ ESP32 ADC (< 1.65V) فقط بدون التأثير على التشغيل
      if (rms_VA < 1.65) rms_VA = 0.0;
      if (rms_VB < 1.65) rms_VB = 0.0;
      if (rms_VN < 1.65) rms_VN = 0.0;

      sumSq_VA = sumSq_VB = sumSq_VN = sumSq_VAB = sumSq_VAN = 0.0;
      sampleCount = 0;

      if (autoPrint) {
        printVoltages();
      }
    }
  }

  if (!isRunning) return;

  static float phaseAngle = 0.0;
  static unsigned long lastMicros = 0;
  unsigned long now = micros();

  // تحديث كل 200 ميكروثانية (معدل تحديث 5kHz)
  const float dt = 0.0002; // 200us بالثانية
  if (now - lastMicros >= 200) {
    lastMicros += 200;

    // تحريك الزاوية حسب تردد الخرج والاتجاه
    phaseAngle += direction * (2.0 * PI * outputFreq * dt);
    if (phaseAngle >= 2.0 * PI) phaseAngle -= 2.0 * PI;
    if (phaseAngle < 0.0)       phaseAngle += 2.0 * PI;

    float angA = phaseAngle;
    float angB = phaseAngle - (2.0 * PI / 3.0); // -120 درجة
    float angC = phaseAngle - (4.0 * PI / 3.0); // -240 درجة

    float dutyA = 50.0, dutyB = 50.0, dutyC = 50.0;

    if (currentMode == MODE_SPWM) {
      // SPWM عادي
      dutyA = 50.0 + (50.0 * modIndex * sin(angA));
      dutyB = 50.0 + (50.0 * modIndex * sin(angB));
      dutyC = 50.0 + (50.0 * modIndex * sin(angC));

    } else if (currentMode == MODE_SVPWM) {
      // SVPWM (Space Vector Modulation باستخدام Min-Max Zero-Sequence Injection)
      // معامل 1.1547 = (2 / sqrt(3)) لاستغلال كامل جهد الـ DC Bus
      const float svGain = 1.1547005 * modIndex;
      float va = svGain * sin(angA);
      float vb = svGain * sin(angB);
      float vc = svGain * sin(angC);

      float vMax = max(va, max(vb, vc));
      float vMin = min(va, min(vb, vc));
      float vOffset = -0.5 * (vMax + vMin);

      dutyA = constrain(50.0 + 50.0 * (va + vOffset), 0.0, 100.0);
      dutyB = constrain(50.0 + 50.0 * (vb + vOffset), 0.0, 100.0);
      dutyC = constrain(50.0 + 50.0 * (vc + vOffset), 0.0, 100.0);

    } else {
      // Square Wave (180-degree conduction)
      dutyA = (sin(angA) >= 0.0) ? 100.0 : 0.0;
      dutyB = (sin(angB) >= 0.0) ? 100.0 : 0.0;
      dutyC = (sin(angC) >= 0.0) ? 100.0 : 0.0;
    }

    // تحديث نسبة التشغيل للـ 3 فازات
    mcpwm_set_duty(MCPWM_UNIT_0, MCPWM_TIMER_0, MCPWM_OPR_A, dutyA);
    mcpwm_set_duty(MCPWM_UNIT_0, MCPWM_TIMER_1, MCPWM_OPR_A, dutyB);
    mcpwm_set_duty(MCPWM_UNIT_0, MCPWM_TIMER_2, MCPWM_OPR_A, dutyC);
  }
}
