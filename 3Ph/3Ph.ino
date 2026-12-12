#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_INA219.h>
#include "driver/mcpwm.h"

// =========================================================
// 1. تعريف أطراف الهاردوير (PWM, UART2, ADC)
//    يحدد جميع البنات المستخدمة للـ 6 موسفت، الاتصال، وقراءة الجهد
// =========================================================
#ifndef LED_BUILTIN
  #define LED_BUILTIN 2
#endif
const int PIN_STATUS_LED = LED_BUILTIN; // ليد الحالة (HIGH = يعمل, LOW = متوقف)

// أطراف PWM للـ 3 فازات (High-Side و Low-Side لكل فازة)
const int PIN_PWM_A_H = 26;             // Phase A (U) High-Side (MCPWM0A)
const int PIN_PWM_A_L = 25;             // Phase A (U) Low-Side  (MCPWM0B)
const int PIN_PWM_B_H = 27;             // Phase B (V) High-Side (MCPWM1A)
const int PIN_PWM_B_L = 14;             // Phase B (V) Low-Side  (MCPWM1B)
const int PIN_PWM_C_H = 32;             // Phase C (W) High-Side (MCPWM2A)
const int PIN_PWM_C_L = 33;             // Phase C (W) Low-Side  (MCPWM2B)

// إعدادات اتصال UART2 مع شاشة الـ TFT (RX2=16, TX2=17)
#define UART2_RX_PIN    16              // طرف الاستقبال المتصل بـ TX2 للشاشة
#define UART2_TX_PIN    17              // طرف الإرسال المتصل بـ RX2 للشاشة
#define UART2_BAUD      115200          // سرعة الاتصال (bps)
#define UART_TIMEOUT_MS 3000            // مهلة انقطاع الاتصال قبل التحويل التلقائي لـ USB (ms)

// أطراف قياس الجهد (ADC) من الدائرة بين خرج الموسفت و GND
const int PIN_ADC_VA = 39;              // قراءة جهد فازة A (VN)
const int PIN_ADC_VB = 36;              // قراءة جهد فازة B (VP)
const int PIN_ADC_VN = 34;              // قراءة جهد النيوترال (G34)

// أطراف I2C لحساس التيار INA219 (الافتراضية في ESP32)
const int PIN_I2C_SDA = 21;
const int PIN_I2C_SCL = 22;

Adafruit_INA219 Ina219;
bool Ina219Ready = false;

// معامل تكبير مجزئ الجهد: (RH + RL) / RL = (100k + 10k) / 10k = 11.0
const float VOLTAGE_DIVIDER_RATIO = (100.0f + 10.0f) / 10.0f;
// معامل معايرة القياس الأساسي (الذي أُخذت به قراءات المعايرة)
const float VOLTAGE_CAL_FACTOR    = 1.759f;
const float INV_SQRT3             = 0.57735027f; // 1 / sqrt(3)
const float MEAS_EMA_ALPHA        = 0.25f;       // معامل تنعيم EMA لتثبيت القراءة ومنع التذبذب

// =========================================================
// 2. متغيرات القياسات وحساب الـ RMS
//    تُستخدم لتجميع عينات الجهد وحساب القيم الفعالة وإرسالها للشاشة
// =========================================================
double   SumSqVA     = 0.0;             // مجموع مربعات عينات VA (0.0 .. ∞)
double   SumSqVB     = 0.0;             // مجموع مربعات عينات VB (0.0 .. ∞)
double   SumSqVN     = 0.0;             // مجموع مربعات عينات VN (0.0 .. ∞)
double   SumSqVAB    = 0.0;             // مجموع مربعات عينات VAB (0.0 .. ∞)
double   SumSqVAN    = 0.0;             // مجموع مربعات عينات VAN (0.0 .. ∞)
uint32_t SampleCount = 0;               // عدد العينات خلال 500ms (0 .. ~1000)

float RmsVA  = 0.0f;                    // القيمة الفعالة لجهد VA (0.0 .. ~36.3 V)
float RmsVB  = 0.0f;                    // القيمة الفعالة لجهد VB (0.0 .. ~36.3 V)
float RmsVN  = 0.0f;                    // القيمة الفعالة لجهد VN (0.0 .. ~36.3 V)
float RmsVAB = 0.0f;                    // القيمة الفعالة للجهد الخطي VAB (V)
float RmsVAN = 0.0f;                    // القيمة الفعالة لجهد الفازة VAN (V)

// متغيرات القياسات المرسلة عبر UART2 (متوافقة مع TFT.ino)
float VanVolt   = 0.0f;                 // قيمة VAN المرسلة للشاشة (V)
float VabVolt   = 0.0f;                 // قيمة VAB المرسلة للشاشة (V)
float IdcAmpere = 0.0f;                 // تيار الدخل DC المقاس عبر INA219 (A)
float VacAmpere = 0.0f;                 // تيار الخرج AC (محجوز مستقبلاً: 0.0)

// =========================================================
// 3. متغيرات أوضاع التشغيل والتحكم والاتصال
//    تحفظ حالة الإنفرتر، المود المختار، الترددات، وبافر السيريال
// =========================================================
enum ModulationMode {
  MODE_SPWM,
  MODE_SVPWM,
  MODE_SQUARE,
  MODE_SQUARE_120
};

ModulationMode CurrentMode = MODE_SPWM; // وضع التعديل الفعلي (SPWM/SVPWM/SQ180/SQ120)
int  Active3PhMode  = 0;                // رقم المود من الشاشة (0=NONE, 1=SVM, 2=SPWM, 3=SQ180, 4=SQ120)
bool IsSinglePhase  = false;            // هل التشغيل حالياً في وضع Single Phase (true / false)
int  SinglePhMode   = 0;                // مود الـ 1-Phase (0=NONE, 1=SPWM, 2=UNIPOLAR, 3=SQUARE)
uint8_t SinglePhMask = 0x03;            // قناع الفازات النشطة في 1-Phase (bit0=A, bit1=B, bit2=C)
bool PhaseActive[3] = { false, false, false }; // حالة تفعيل كل فازة (true=PWM, false=High-Z/LOW)

uint32_t SwitchingFreq = 31250;         // تردد الـ Carrier بالهرتز (100 .. 100000 Hz)
float    OutputFreq    = 50.0f;         // تردد موجة الخرج بالهرتز (1.0 .. 200.0 Hz)
float    ModIndex      = 0.86f;         // معامل التعديل (0.00 .. 1.00)
uint32_t DeadtimeVal   = 6;             // زمن الميت بوحدة 100ns (2 .. 50 => 200ns .. 5000ns)
int      Direction     = 1;             // اتجاه الدوران (1 = A-B-C, -1 = A-C-B)
volatile bool IsRunning     = false;         // حالة تشغيل الإنفرتر (true = يعمل, false = متوقف)
bool          AutoPrint     = false;         // تفعيل الطباعة التلقائية للجهود (false افتراضياً)
portMUX_TYPE  McpwmMux      = portMUX_INITIALIZER_UNLOCKED; // قفل تزامن MCPWM بين Core 0 و Core 1

enum InverterRampState {
  RAMP_IDLE      = 0,                   // الإنفرتر متوقف (0%)
  RAMP_STARTING  = 1,                   // إقلاع تدريجي Soft Start (0% -> 100%)
  RAMP_RUNNING   = 2,                   // يعمل بكامل القيمة (100%)
  RAMP_BRAKING   = 3,                   // إيقاف تدريجي Braking (100% -> 0%)
  RAMP_REVERSING = 4                    // عكس تتابع تدريجي (نزول -> عكس -> صعود)
};

int               SoftStartSec     = 2;     // زمن الإقلاع التدريجي بالثواني (0 .. 10 s)
int               BrakingSec       = 2;     // زمن الإيقاف التدريجي بالثواني (0 .. 10 s)
bool              VfModeEnabled    = false; // تفعيل ثبات نسبة الجهد للتردد V/f (true / false)
bool              SquareChopEnabled = false; // true = PWM-chopped (Mod+Fsw), false = Pure Square
float             RampGain         = 0.0f;  // معامل التدريج الحالي (0.00 .. 1.00)
InverterRampState RampState        = RAMP_IDLE; // حالة التدريج الحالية
int               PendingDirection = 1;     // الاتجاه المطلوب بعد التوقف التدريجي (1 / -1)
unsigned long     LastRampSendMs   = 0;     // آخر وقت إرسال حالة التدريج للشاشة (ms)

enum ControlSource {
  CTRL_UART2 = 0,                       // التحكم من شاشة الـ TFT عبر UART2
  CTRL_USB   = 1                        // التحكم من اللاب عبر USB Serial
};

ControlSource ActiveControl   = CTRL_UART2; // مصدر التحكم النشط حالياً (UART2 / USB)
bool          ForceUsbMode    = false;      // قفل التحكم يدوياً على اللاب وتجاهل UART2
unsigned long BootWaitStartMs = 0;          // وقت انتهاء فترة أمان البداية لفحص UART2 (ms)

String        SerialBuffer    = "";     // بافر أوامر USB Serial
char          UartRxBuf[96];            // بافر استقبال حزم UART2 من الشاشة
uint8_t       UartRxLen       = 0;      // طول البيانات الحالية في بافر UART2 (0 .. 95)
unsigned long LastUartRxTime  = 0;      // آخر وقت استقبال رسالة صالحة من الشاشة (ms)
bool          HasUartRx       = false;  // هل تم استلام أي رسالة عبر UART2 (true / false)
bool          UartConnected   = false;  // حالة اتصال UART2 الحالية (true / false)
bool          HasSystemFault  = false;  // وجود خطأ في النظام (أولوية قصوى: Blink 500ms)

// =========================================================
// 4. دوال التحكم في المخارج والـ MCPWM (Start / Stop / Deadtime)
//    تتحكم في تشغيل وإيقاف البوابات الستة وتطبيق الـ Deadtime بأمان
// =========================================================
void stopInverter() {
  portENTER_CRITICAL(&McpwmMux);
  IsRunning = false;
  RampGain  = 0.0f;
  RampState = RAMP_IDLE;
  mcpwm_timer_t Timers[3] = { MCPWM_TIMER_0, MCPWM_TIMER_1, MCPWM_TIMER_2 };
  for (int Index = 0; Index < 3; Index++) {
    mcpwm_deadtime_disable(MCPWM_UNIT_0, Timers[Index]);
    mcpwm_set_signal_low(MCPWM_UNIT_0, Timers[Index], MCPWM_OPR_A);
    mcpwm_set_signal_low(MCPWM_UNIT_0, Timers[Index], MCPWM_OPR_B);
    PhaseActive[Index] = false;
  }
  portEXIT_CRITICAL(&McpwmMux);
  Serial.println("\n>>> INVERTER STOPPED (All 6 Gates LOW) <<<");
}

void startInverter() {
  portENTER_CRITICAL(&McpwmMux);
  mcpwm_timer_t Timers[3] = { MCPWM_TIMER_0, MCPWM_TIMER_1, MCPWM_TIMER_2 };
  for (int Index = 0; Index < 3; Index++) {
    mcpwm_set_duty_type(MCPWM_UNIT_0, Timers[Index], MCPWM_OPR_A, MCPWM_DUTY_MODE_0);
    mcpwm_set_duty_type(MCPWM_UNIT_0, Timers[Index], MCPWM_OPR_B, MCPWM_DUTY_MODE_0);
    mcpwm_deadtime_enable(MCPWM_UNIT_0, Timers[Index], MCPWM_ACTIVE_HIGH_COMPLIMENT_MODE, DeadtimeVal, DeadtimeVal);
    PhaseActive[Index] = true;
  }
  IsRunning = true;
  if (SoftStartSec > 0) {
    if (RampState == RAMP_IDLE) RampGain = 0.0f;
    RampState = RAMP_STARTING;
  } else {
    RampGain  = 1.0f;
    RampState = RAMP_RUNNING;
  }
  portEXIT_CRITICAL(&McpwmMux);
  Serial.println("\n>>> INVERTER RUNNING <<<");
}

void requestStopInverter() {
  if (!IsRunning) return;
  if (BrakingSec > 0) {
    RampState = RAMP_BRAKING;
  } else {
    stopInverter();
  }
}

void applyDeadtime(uint32_t NewDeadtime) {
  DeadtimeVal = NewDeadtime;
  if (IsRunning) {
    mcpwm_timer_t Timers[3] = { MCPWM_TIMER_0, MCPWM_TIMER_1, MCPWM_TIMER_2 };
    for (int Index = 0; Index < 3; Index++) {
      if (PhaseActive[Index]) {
        mcpwm_deadtime_enable(MCPWM_UNIT_0, Timers[Index], MCPWM_ACTIVE_HIGH_COMPLIMENT_MODE, DeadtimeVal, DeadtimeVal);
      }
    }
  }
}

void setPhaseOutput(int PhaseIdx, mcpwm_timer_t Timer, bool Active, float Duty) {
  if (!Active) {
    if (PhaseActive[PhaseIdx]) {
      mcpwm_deadtime_disable(MCPWM_UNIT_0, Timer);
      mcpwm_set_signal_low(MCPWM_UNIT_0, Timer, MCPWM_OPR_A);
      mcpwm_set_signal_low(MCPWM_UNIT_0, Timer, MCPWM_OPR_B);
      PhaseActive[PhaseIdx] = false;
    }
    return;
  }

  if (!PhaseActive[PhaseIdx]) {
    mcpwm_set_duty(MCPWM_UNIT_0, Timer, MCPWM_OPR_A, Duty);
    mcpwm_set_duty_type(MCPWM_UNIT_0, Timer, MCPWM_OPR_A, MCPWM_DUTY_MODE_0);
    mcpwm_set_duty_type(MCPWM_UNIT_0, Timer, MCPWM_OPR_B, MCPWM_DUTY_MODE_0);
    mcpwm_deadtime_enable(MCPWM_UNIT_0, Timer, MCPWM_ACTIVE_HIGH_COMPLIMENT_MODE, DeadtimeVal, DeadtimeVal);
    PhaseActive[PhaseIdx] = true;
    return;
  }
  mcpwm_set_duty(MCPWM_UNIT_0, Timer, MCPWM_OPR_A, Duty);
}

float wrapAngle2Pi(float Angle) {
  Angle = fmodf(Angle, 2.0f * PI);
  if (Angle < 0.0f) Angle += 2.0f * PI;
  return Angle;
}

// =========================================================
// 5. دوال الطباعة والمراقبة عبر USB Serial
//    تعرض قيم الجهود الفعالة وحالة التشغيل الحالية على الـ Serial Monitor
// =========================================================
void printVoltages() {
  Serial.print("[VOLTAGES RMS]  ");
  Serial.print("VA: ");   Serial.print(RmsVA, 2);  Serial.print(" V  |  ");
  Serial.print("VB: ");   Serial.print(RmsVB, 2);  Serial.print(" V  |  ");
  Serial.print("VN: ");   Serial.print(RmsVN, 2);  Serial.print(" V  |  ");
  Serial.print("VAB: ");  Serial.print(RmsVAB, 2); Serial.print(" V  |  ");
  Serial.print("VAN: ");  Serial.print(RmsVAN, 2);    Serial.print(" V  |  ");
  Serial.print("IDC: ");  Serial.print(IdcAmpere, 2); Serial.println(" A");
}

void printManual() {
  Serial.println("\n================ USB CONTROL MANUAL ================");
  Serial.println(" [SOURCE]   usb        = Switch to PC (disconnect TFT)");
  Serial.println("            uart       = Switch to TFT (UART2)");
  Serial.println(" [POWER]    on / start = Start Inverter");
  Serial.println("            off / stop = Stop Inverter (All Gates LOW)");
  Serial.println(" [MODES]    spwm | svpwm | sq180 | sq120");
  Serial.println(" [TUNING]   mod 80     = Mod Index 80%    (10..100)");
  Serial.println("            freq 10000 = Sw. Freq 10kHz   (100..100000)");
  Serial.println("            out 50     = Out Freq 50Hz    (1..200)");
  Serial.println("            dead 6     = Deadtime 600ns   (2..50 x100ns)");
  Serial.println("            rev        = Reverse Phase Direction");
  Serial.println(" [INFO]     print      = Toggle Auto Voltage Print");
  Serial.println("            status     = Show Current Status");
  Serial.println("            help       = Show This Manual");
  Serial.println("====================================================\n");
}

void resetSettingsToDefault() {
  CurrentMode      = MODE_SPWM;
  Active3PhMode    = 0;
  IsSinglePhase    = false;
  SinglePhMode     = 0;
  SinglePhMask     = 0x03;
  SwitchingFreq    = 31250;
  mcpwm_set_frequency(MCPWM_UNIT_0, MCPWM_TIMER_0, SwitchingFreq);
  mcpwm_set_frequency(MCPWM_UNIT_0, MCPWM_TIMER_1, SwitchingFreq);
  mcpwm_set_frequency(MCPWM_UNIT_0, MCPWM_TIMER_2, SwitchingFreq);
  OutputFreq       = 50.0f;
  ModIndex         = 0.86f;
  Direction        = 1;
  PendingDirection = 1;
  SoftStartSec     = 2;
  BrakingSec       = 2;
  VfModeEnabled    = false;
  RampGain         = 0.0f;
  RampState        = RAMP_IDLE;
}

void switchToUsbControl(bool IsForced, const char* Reason) {
  if (IsRunning) stopInverter();
  resetSettingsToDefault();
  ForceUsbMode  = IsForced;
  ActiveControl = CTRL_USB;
  Serial.print("\n[MODE] ");
  Serial.println(Reason);
  printManual();
}

void switchToUart2Control(const char* Reason) {
  if (IsRunning) stopInverter();
  ForceUsbMode    = false;
  HasUartRx       = false;
  ActiveControl   = CTRL_UART2;
  BootWaitStartMs = millis();
  Serial.print("\n[MODE] ");
  Serial.println(Reason);
  printManual();
}

void printStatus() {
  Serial.println("\n================ INVERTER STATUS ================");
  Serial.print("Control Source   : ");
  if (ActiveControl == CTRL_UART2) Serial.println("UART2 (TFT Screen)");
  else Serial.println(ForceUsbMode ? "USB (PC - Forced)" : "USB (PC - Auto Fallback)");
  Serial.print("State            : "); Serial.println(IsRunning ? "RUNNING" : "STOPPED");
  Serial.print("Topology         : ");
  if (IsSinglePhase) {
    Serial.print("SINGLE PHASE (Mask: ");
    Serial.print((SinglePhMask & 0x01) ? "A" : "-");
    Serial.print((SinglePhMask & 0x02) ? "B" : "-");
    Serial.print((SinglePhMask & 0x04) ? "C" : "-");
    Serial.println(")");
  } else {
    Serial.println("3-PHASE");
  }
  Serial.print("Modulation Mode  : ");
  if (IsSinglePhase) {
    if (SinglePhMode == 1)      Serial.println("1PH SPWM (Bipolar)");
    else if (SinglePhMode == 2) Serial.println("1PH UNIPOLAR SPWM");
    else if (SinglePhMode == 3) Serial.println("1PH SQUARE WAVE");
    else                        Serial.println("NONE");
  } else {
    if (CurrentMode == MODE_SPWM)        Serial.println("SPWM");
    else if (CurrentMode == MODE_SVPWM)  Serial.println("SVPWM (Space Vector)");
    else if (CurrentMode == MODE_SQUARE) Serial.println("SQUARE WAVE (180 deg)");
    else                                 Serial.println("SQUARE WAVE (120 deg)");
  }
  Serial.print("Output Frequency : "); Serial.print(OutputFreq, 1); Serial.println(" Hz");
  Serial.print("Switching Freq   : "); Serial.print(SwitchingFreq); Serial.println(" Hz (Fsw)");
  Serial.print("Modulation Index : "); Serial.print(ModIndex * 100.0f, 0); Serial.println(" %");
  Serial.print("V/f Mode         : "); Serial.println(VfModeEnabled ? "ON" : "OFF");
  Serial.print("Square PWM Chop  : "); Serial.println(SquareChopEnabled ? "ON (Mod+Fsw, max 95%)" : "OFF (Pure Square)");
  Serial.print("SoftStart/Brake  : "); Serial.print(SoftStartSec); Serial.print(" s / "); Serial.print(BrakingSec); Serial.println(" s");
  Serial.print("Deadtime         : "); Serial.print(DeadtimeVal * 100); Serial.println(" ns");
  Serial.print("Direction        : "); Serial.println(Direction == 1 ? "FORWARD (A-B-C)" : "REVERSE (A-C-B)");
  Serial.println("-------------------------------------------------");
  printVoltages();
  Serial.println("=================================================\n");
}

// =========================================================
// 6. معالجة أوامر USB Serial
//    تستقبل وتنفذ أوامر الاختبار اليدوية من الكمبيوتر (s, v, q, w, f, m, c, d, r, x, o, p, ?)
// =========================================================
void processCommand(String Cmd) {
  Cmd.trim();
  if (Cmd.length() == 0) return;

  String LowerCmd = Cmd;
  LowerCmd.toLowerCase();

  // أوامر متاحة في أي وقت: التحويل بين اللاب والشاشة، المانيوال، والحالة
  if (LowerCmd == "usb") {
    switchToUsbControl(true, "Forced USB Control (UART2 disconnected).");
    return;
  } else if (LowerCmd == "uart") {
    switchToUart2Control("Switched to UART2 (Waiting 3s for TFT...).");
    return;
  } else if (LowerCmd == "h" || LowerCmd == "help") {
    printManual();
    return;
  } else if (LowerCmd == "?" || LowerCmd == "status") {
    printStatus();
    return;
  }

  // أوامر التحكم في الإنفرتر مسموحة فقط في وضع الـ USB
  if (ActiveControl != CTRL_USB) {
    Serial.println("[LOCKED] System is in UART2 (TFT) mode. Type 'usb' to take control from PC.");
    return;
  }

  char   Key    = LowerCmd.charAt(0);
  String ValStr = Cmd.substring(1);

  if (LowerCmd == "spwm" || LowerCmd == "s") {
    CurrentMode = MODE_SPWM;
    Serial.println("[CMD] Mode -> SPWM");
    printStatus();
  } else if (LowerCmd == "svpwm" || LowerCmd == "v") {
    CurrentMode = MODE_SVPWM;
    Serial.println("[CMD] Mode -> SVPWM (Space Vector Modulation)");
    printStatus();
  } else if (LowerCmd == "sq180" || LowerCmd == "q") {
    CurrentMode = MODE_SQUARE;
    Serial.println("[CMD] Mode -> SQUARE WAVE (180 deg)");
    printStatus();
  } else if (LowerCmd == "sq120" || LowerCmd == "w") {
    CurrentMode = MODE_SQUARE_120;
    Serial.println("[CMD] Mode -> SQUARE WAVE (120 deg)");
    printStatus();
  } else if (LowerCmd == "off" || LowerCmd == "stop" || LowerCmd == "x") {
    stopInverter();
  } else if (LowerCmd == "on" || LowerCmd == "start" || LowerCmd == "o") {
    if (!IsRunning) startInverter();
    else Serial.println("[INFO] Already running.");
  } else if (LowerCmd == "rev" || LowerCmd == "r") {
    Direction = -Direction;
    Serial.println(Direction == 1 ? "[CMD] Direction -> FORWARD (A-B-C)" : "[CMD] Direction -> REVERSE (A-C-B)");
  } else if (LowerCmd == "print" || LowerCmd == "p") {
    AutoPrint = !AutoPrint;
    Serial.print("[CMD] Auto Voltage Print -> "); Serial.println(AutoPrint ? "ON" : "OFF");
  } else if (LowerCmd.startsWith("out") || Key == 'f') {
    String NumStr = LowerCmd.startsWith("out") ? Cmd.substring(3) : ValStr;
    NumStr.trim();
    float NewFreq = NumStr.toFloat();
    if (NewFreq >= 1.0f && NewFreq <= 200.0f) {
      OutputFreq = NewFreq;
      Serial.print("[CMD] Output Freq -> "); Serial.print(OutputFreq, 1); Serial.println(" Hz");
    } else {
      Serial.println("[ERR] Invalid! Use 'out 50' (1 to 200 Hz).");
    }
  } else if (LowerCmd.startsWith("mod") || Key == 'm') {
    String NumStr = LowerCmd.startsWith("mod") ? Cmd.substring(3) : ValStr;
    NumStr.trim();
    float NewMod = NumStr.toFloat();
    if (NewMod >= 10.0f && NewMod <= 100.0f) {
      ModIndex = NewMod / 100.0f;
      Serial.print("[CMD] Modulation Index -> "); Serial.print(NewMod, 0); Serial.println(" %");
    } else {
      Serial.println("[ERR] Invalid! Use 'mod 80' (10 to 100 %).");
    }
  } else if (LowerCmd.startsWith("dead") || Key == 'd') {
    String NumStr = LowerCmd.startsWith("dead") ? Cmd.substring(4) : ValStr;
    NumStr.trim();
    long NewDead = NumStr.toInt();
    if (NewDead >= 2 && NewDead <= 50) {
      applyDeadtime((uint32_t)NewDead);
      Serial.print("[CMD] Deadtime -> "); Serial.print(DeadtimeVal * 100); Serial.println(" ns");
    } else {
      Serial.println("[ERR] Invalid! Use 'dead 6' (2 to 50 => 200ns to 5000ns).");
    }
  } else if (LowerCmd.startsWith("freq") || Key == 'c' || isDigit(Key)) {
    String NumStr = LowerCmd.startsWith("freq") ? Cmd.substring(4) : ((Key == 'c') ? ValStr : Cmd);
    NumStr.trim();
    long NewCarrier = NumStr.toInt();
    if (NewCarrier >= 100 && NewCarrier <= 100000) {
      SwitchingFreq = (uint32_t)NewCarrier;
      mcpwm_set_frequency(MCPWM_UNIT_0, MCPWM_TIMER_0, SwitchingFreq);
      mcpwm_set_frequency(MCPWM_UNIT_0, MCPWM_TIMER_1, SwitchingFreq);
      mcpwm_set_frequency(MCPWM_UNIT_0, MCPWM_TIMER_2, SwitchingFreq);
      Serial.print("[CMD] Switching Freq -> "); Serial.print(SwitchingFreq); Serial.println(" Hz");
    } else {
      Serial.println("[ERR] Invalid! Use 'freq 10000' (100 to 100000 Hz).");
    }
  } else {
    Serial.println("[ERR] Unknown command. Type 'help' for manual or 'status' for info.");
  }
}

void handleSerial() {
  while (Serial.available() > 0) {
    char Ch = Serial.read();
    if (Ch == '\n' || Ch == '\r') {
      if (SerialBuffer.length() > 0) {
        processCommand(SerialBuffer);
        SerialBuffer = "";
      }
    } else {
      SerialBuffer += Ch;
    }
  }
}

// =========================================================
// 7. بروتوكول اتصال UART2 مع شاشة الـ TFT
//    يدير استقبال PING وأوامر CTRL وإرسال الردود وحزم القياسات MEAS
// =========================================================
void sendMeasPacket() {
  char Packet[64];
  snprintf(Packet, sizeof(Packet), "MEAS,%.2f,%.2f,%.2f,%.2f",
           VanVolt, VabVolt, IdcAmpere, VacAmpere);
  Serial2.println(Packet);
}

void handleUart2Line(const char* Line) {
  // الرد على PING بحالة النظام الحالية حتى لو كان التحكم مقفولاً على USB
  if (strcmp(Line, "PING") == 0) {
    if (HasSystemFault) {
      Serial2.println("STAT,ERR");
      return;
    }
    if (ForceUsbMode) {
      Serial2.println("STAT,USB");
      return;
    }
    HasUartRx = true;
    LastUartRxTime = millis();
    if (ActiveControl != CTRL_UART2) {
      switchToUart2Control("UART2 detected -> Switched to TFT Control.");
    }
    Serial2.println("PONG");
    return;
  }

  // تجاهل أوامر CTRL تماماً أثناء القفل اليدوي على اللاب
  if (ForceUsbMode) return;

  if (strncmp(Line, "CTRL,", 5) == 0) {
    int  RunVal  = 0;                   // 0 = إيقاف, 1 = تشغيل
    int  ModeVal = 0;                   // 0..4
    int  ModVal  = 0;                   // 0..100 (%)
    long FreqVal = 0;                   // 100..60000 (Hz)
    int  ChopVal = SquareChopEnabled ? 1 : 0;

    int Parsed = sscanf(Line + 5, "RUN=%d,MODE=%d,MOD=%d,FREQ=%ld,CHOP=%d",
                        &RunVal, &ModeVal, &ModVal, &FreqVal, &ChopVal);
    if (Parsed >= 4) {
      if (Parsed == 5) {
        SquareChopEnabled = (ChopVal != 0);
      }
      HasUartRx = true;
      LastUartRxTime = millis();
      if (ActiveControl != CTRL_UART2) {
        switchToUart2Control("UART2 CTRL received -> Switched to TFT Control.");
      }
      bool ModeChanged = IsSinglePhase || (Active3PhMode != ModeVal);
      IsSinglePhase = false;
      Active3PhMode = ModeVal;

      if (ModVal >= 0 && ModVal <= 100) {
        ModIndex = ModVal / 100.0f;
      }

      if (FreqVal >= 100 && FreqVal <= 60000 && (uint32_t)FreqVal != SwitchingFreq) {
        SwitchingFreq = (uint32_t)FreqVal;
        mcpwm_set_frequency(MCPWM_UNIT_0, MCPWM_TIMER_0, SwitchingFreq);
        mcpwm_set_frequency(MCPWM_UNIT_0, MCPWM_TIMER_1, SwitchingFreq);
        mcpwm_set_frequency(MCPWM_UNIT_0, MCPWM_TIMER_2, SwitchingFreq);
      }

      if (ModeVal == 1) {
        CurrentMode = MODE_SVPWM;
      } else if (ModeVal == 2) {
        CurrentMode = MODE_SPWM;
      } else if (ModeVal == 3) {
        CurrentMode = MODE_SQUARE;
      } else if (ModeVal == 4) {
        CurrentMode = MODE_SQUARE_120;
      }

      // التشغيل فقط إذا كان RUN=1 ومود مختار (1..4)
      if (RunVal == 1 && ModeVal >= 1 && ModeVal <= 4) {
        if (!IsRunning || RampState == RAMP_BRAKING) startInverter();
      } else {
        requestStopInverter();
      }

      if (ModeChanged) {
        Serial.println("\n[MODE CHANGE - UART2 3PH]");
        printStatus();
      }

      Serial2.println("ACK");
    }
    return;
  }

  if (strncmp(Line, "1PH,", 4) == 0) {
    int  RunVal  = 0;
    int  ModeVal = 0;
    int  MaskVal = 0;
    int  ModVal  = 0;
    long FreqVal = 0;
    int  ChopVal = SquareChopEnabled ? 1 : 0;

    int Parsed = sscanf(Line + 4, "RUN=%d,MODE=%d,MASK=%d,MOD=%d,FREQ=%ld,CHOP=%d",
                        &RunVal, &ModeVal, &MaskVal, &ModVal, &FreqVal, &ChopVal);
    if (Parsed >= 5) {
      if (Parsed == 6) {
        SquareChopEnabled = (ChopVal != 0);
      }
      HasUartRx = true;
      LastUartRxTime = millis();
      if (ActiveControl != CTRL_UART2) {
        switchToUart2Control("UART2 1PH received -> Switched to TFT Control.");
      }

      int  NewSingleMode = constrain(ModeVal, 0, 3);
      bool ModeChanged   = (!IsSinglePhase) || (SinglePhMode != NewSingleMode);
      IsSinglePhase = true;
      SinglePhMode  = NewSingleMode;
      SinglePhMask  = (uint8_t)constrain(MaskVal, 0, 7);

      if (ModVal >= 0 && ModVal <= 100) {
        ModIndex = ModVal / 100.0f;
      }

      if (FreqVal >= 100 && FreqVal <= 60000 && (uint32_t)FreqVal != SwitchingFreq) {
        SwitchingFreq = (uint32_t)FreqVal;
        mcpwm_set_frequency(MCPWM_UNIT_0, MCPWM_TIMER_0, SwitchingFreq);
        mcpwm_set_frequency(MCPWM_UNIT_0, MCPWM_TIMER_1, SwitchingFreq);
        mcpwm_set_frequency(MCPWM_UNIT_0, MCPWM_TIMER_2, SwitchingFreq);
      }

      if (RunVal == 1 && SinglePhMode >= 1 && SinglePhMode <= 3 && SinglePhMask != 0) {
        if (!IsRunning || RampState == RAMP_BRAKING) startInverter();
      } else {
        requestStopInverter();
      }

      if (ModeChanged) {
        Serial.println("\n[MODE CHANGE - UART2 1PH]");
        printStatus();
      }

      Serial2.println("ACK");
    }
    return;
  }

  if (strncmp(Line, "SET,", 4) == 0) {
    float NewOutFreq = 50.0f;
    int   NewDir     = 1;

    if (sscanf(Line + 4, "OUTFREQ=%f,DIR=%d", &NewOutFreq, &NewDir) == 2) {
      HasUartRx = true;
      LastUartRxTime = millis();
      if (ActiveControl != CTRL_UART2) {
        switchToUart2Control("UART2 SET received -> Switched to TFT Control.");
      }

      if (NewOutFreq >= 1.0f && NewOutFreq <= 200.0f) {
        OutputFreq = NewOutFreq;
      }
      if ((NewDir == 1 || NewDir == -1) && NewDir != Direction) {
        PendingDirection = NewDir;
        if (IsRunning && (BrakingSec > 0 || SoftStartSec > 0)) {
          RampState = RAMP_REVERSING;
        } else {
          Direction = NewDir;
        }
      }

      Serial2.println("ACK");
    }
    return;
  }

  if (strncmp(Line, "ADV,", 4) == 0) {
    int NewStart = 2;
    int NewBrake = 2;
    int NewVf    = 0;

    if (sscanf(Line + 4, "START=%d,BRAKE=%d,VF=%d", &NewStart, &NewBrake, &NewVf) == 3) {
      HasUartRx = true;
      LastUartRxTime = millis();
      SoftStartSec  = constrain(NewStart, 0, 10);
      BrakingSec    = constrain(NewBrake, 0, 10);
      VfModeEnabled = (NewVf != 0);
      Serial2.println("ACK");
    }
  }
}

void processUart2Rx() {
  while (Serial2.available() > 0) {
    char Ch = (char)Serial2.read();
    if (Ch == '\r') continue;

    if (Ch == '\n') {
      if (UartRxLen > 0) {
        UartRxBuf[UartRxLen] = '\0';
        handleUart2Line(UartRxBuf);
        UartRxLen = 0;
      }
    } else if (UartRxLen < sizeof(UartRxBuf) - 1) {
      UartRxBuf[UartRxLen++] = Ch;
    } else {
      UartRxLen = 0;
    }
  }
}

// =========================================================
// 7B. إدارة مصدر التحكم (UART2 / USB) وليد الحالة (Built-in LED)
//     1) خطأ نظام = Blink 0.5s | 2) USB = تشغيل 2s وإطفاء 0.5s | 3) UART2 = منور ثابت
// =========================================================
void updateControlSource() {
  unsigned long Now = millis();
  UartConnected = HasUartRx && ((Now - LastUartRxTime) <= UART_TIMEOUT_MS);

  if (ForceUsbMode) {
    ActiveControl = CTRL_USB;
    return;
  }

  if (ActiveControl == CTRL_UART2) {
    if (HasUartRx && !UartConnected) {
      switchToUsbControl(false, "UART2 lost for 3s -> Switched to USB Control.");
    } else if (!HasUartRx && (Now - BootWaitStartMs >= UART_TIMEOUT_MS)) {
      switchToUsbControl(false, "No UART2 for 3s -> Switched to USB Control.");
    }
  }
}

void updateStatusLed() {
  unsigned long Now = millis();

  if (HasSystemFault) {
    // الأولوية 1: خطأ بالنظام -> Blink كل نصف ثانية
    bool LedOn = ((Now / 500UL) % 2UL) == 0;
    digitalWrite(PIN_STATUS_LED, LedOn ? HIGH : LOW);
  } else if (ActiveControl == CTRL_USB) {
    // الأولوية 2: وضع اللاب (USB) -> منور ثانيتين ومطفي نصف ثانية
    unsigned long CycleMs = Now % 2500UL;
    digitalWrite(PIN_STATUS_LED, (CycleMs < 2000UL) ? HIGH : LOW);
  } else {
    // الأولوية 3: وضع الشاشة (UART2) سليم -> منور باستمرار
    digitalWrite(PIN_STATUS_LED, HIGH);
  }
}

// =========================================================
// 8. أخذ عينات الجهد (ADC Sampling)
//    يقرأ الجهود اللحظية بين خرج الموسفت و GND ويجمع مربعاتها لحساب RMS
// =========================================================
void sampleVoltages() {
  const float VoltScale = VOLTAGE_DIVIDER_RATIO * VOLTAGE_CAL_FACTOR;
  // أخذ 4 عينات سريعة متتالية في كل Tick لمضاعفة عدد العينات (4x) وتقليل ضوضاء حواف الـ PWM
  for (int i = 0; i < 4; i++) {
    float VaInst  = (analogReadMilliVolts(PIN_ADC_VA) / 1000.0f) * VoltScale;
    float VbInst  = (analogReadMilliVolts(PIN_ADC_VB) / 1000.0f) * VoltScale;
    float VnInst  = (analogReadMilliVolts(PIN_ADC_VN) / 1000.0f) * VoltScale;

    float VabInst = VaInst - VbInst;
    float VanInst = VaInst - VnInst;

    SumSqVA  += (double)VaInst  * VaInst;
    SumSqVB  += (double)VbInst  * VbInst;
    SumSqVN  += (double)VnInst  * VnInst;
    SumSqVAB += (double)VabInst * VabInst;
    SumSqVAN += (double)VanInst * VanInst;
    SampleCount++;
  }
}

void applyVoltageCalibration(float RawVab, float RawVan, float &OutVab, float &OutVan) {
  if (!IsRunning || RawVab < 0.5f) {
    OutVab = 0.0f;
    OutVan = 0.0f;
    return;
  }

  // معادلات المعايرة الخطية (Linear Regression) لكل مود بناءً على قياسات الأفوميتر
  float Slope  = 1.420f;  // SVM & SPWM (R^2 = 0.9973)
  float Offset = -2.427f;

  if (!IsSinglePhase) {
    if (CurrentMode == MODE_SQUARE) {
      Slope  = 1.368f;    // Square 180 (R^2 = 0.9537)
      Offset = -0.655f;
    } else if (CurrentMode == MODE_SQUARE_120) {
      Slope  = 0.936f;    // Square 120 (R^2 = 0.9761)
      Offset = -0.021f;
    }
  }

  OutVab = max(0.0f, (Slope * RawVab) + Offset);
  if (!IsSinglePhase) {
    // في 3-Phase المتزن: VAN = VAB / sqrt(3) أدق بكثير من بنة النيوترال المعرّضة للضوضاء
    OutVan = OutVab * INV_SQRT3;
  } else {
    OutVan = max(0.0f, (Slope * RawVan) + Offset);
  }
}

// =========================================================
// 9. التهيئة الابتدائية (Setup)
//    تؤمّن المخارج LOW عند الإقلاع وتهيئ السيريال والـ ADC ووحدة MCPWM0
// =========================================================
void setup() {
  // 1. إجبار كل البنات والليد على LOW في أول سطر قبل أي شيء لمنع الـ Floating
  pinMode(PIN_STATUS_LED, OUTPUT);
  digitalWrite(PIN_STATUS_LED, LOW);

  const int PwmPins[6] = {
    PIN_PWM_A_H, PIN_PWM_A_L,
    PIN_PWM_B_H, PIN_PWM_B_L,
    PIN_PWM_C_H, PIN_PWM_C_L
  };
  for (int Index = 0; Index < 6; Index++) {
    pinMode(PwmPins[Index], OUTPUT);
    digitalWrite(PwmPins[Index], LOW);
  }

  // إعداد دقة الـ ADC
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);

  Serial.begin(115200);
  Serial2.begin(UART2_BAUD, SERIAL_8N1, UART2_RX_PIN, UART2_TX_PIN);

  // تهيئة I2C وحساس التيار INA219
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Ina219Ready = Ina219.begin();
  Serial.println(Ina219Ready ? "[INA219] Ready." : "[INA219] Not found! Check wiring (SDA=21, SCL=22).");
  Serial.println("\n=================================================");
  Serial.println("  3-Phase Inverter Ready (SPWM / SVPWM / Square) ");
  Serial.println("=================================================");
  printManual();
  Serial.println("Waiting 3 seconds (All 6 Gates LOW)...");

  // 2. الانتظار 3 ثواني وكل المخارج LOW بالفعل
  delay(3000);

  // 3. تهيئة التايمرات وإيقاف المخارج قبل ربط البنات بوحدة MCPWM0 لمنع أي نبضة لحظية
  mcpwm_config_t PwmConfig;
  PwmConfig.frequency    = SwitchingFreq;          // تردد الإشارة الحاملة (Carrier)
  PwmConfig.cmpr_a       = 0.0;                    // نسبة التشغيل المبدئية A
  PwmConfig.cmpr_b       = 0.0;                    // نسبة التشغيل المبدئية B
  PwmConfig.counter_mode = MCPWM_UP_DOWN_COUNTER;  // وضع Phase Correct PWM (ضروري للـ SVPWM)
  PwmConfig.duty_mode    = MCPWM_DUTY_MODE_0;      // Active High

  mcpwm_init(MCPWM_UNIT_0, MCPWM_TIMER_0, &PwmConfig);
  mcpwm_init(MCPWM_UNIT_0, MCPWM_TIMER_1, &PwmConfig);
  mcpwm_init(MCPWM_UNIT_0, MCPWM_TIMER_2, &PwmConfig);
  stopInverter();

  // 4. ربط البنات بوحدة MCPWM0 للـ 3 فازات بعد التأمين
  mcpwm_gpio_init(MCPWM_UNIT_0, MCPWM0A, PIN_PWM_A_H);
  mcpwm_gpio_init(MCPWM_UNIT_0, MCPWM0B, PIN_PWM_A_L);

  mcpwm_gpio_init(MCPWM_UNIT_0, MCPWM1A, PIN_PWM_B_H);
  mcpwm_gpio_init(MCPWM_UNIT_0, MCPWM1B, PIN_PWM_B_L);

  mcpwm_gpio_init(MCPWM_UNIT_0, MCPWM2A, PIN_PWM_C_H);
  mcpwm_gpio_init(MCPWM_UNIT_0, MCPWM2B, PIN_PWM_C_L);

  // 5. فحص UART2 لمدة 3 ثواني وتشغيل مهمة القياسات والاتصال على Core 0
  BootWaitStartMs = millis();
  printStatus();
  xTaskCreatePinnedToCore(commsAndMeasTask, "CommsMeasTask", 4096, NULL, 1, NULL, 0);
}

// =========================================================
// 10. الحلقة الرئيسية (Main Loop)
//     تدير استقبال الأوامر، فحص مصدر التحكم، أخذ عينات الجهد (2kHz)، وتحديث الـ PWM (5kHz)
// =========================================================
void sendRampStatusPacket() {
  if (ForceUsbMode) return;
  unsigned long Now = millis();
  static InverterRampState LastSentState = RAMP_IDLE;
  if ((Now - LastRampSendMs < 200UL) && (RampState == LastSentState)) return;

  LastRampSendMs = Now;
  LastSentState  = RampState;

  const char* StateNames[5] = { "IDLE", "STARTING", "RUNNING", "BRAKING", "REVERSING" };
  int Pct = constrain((int)roundf(RampGain * 100.0f), 0, 100);

  char Packet[48];
  snprintf(Packet, sizeof(Packet), "RAMP,%s,%d", StateNames[(int)RampState], Pct);
  Serial2.println(Packet);
}

void commsAndMeasTask(void* PvParameters) {
  (void)PvParameters;
  unsigned long LastPrintMillis = millis();

  for (;;) {
    handleSerial();
    processUart2Rx();
    updateControlSource();
    updateStatusLed();
    sendRampStatusPacket();

    // أخذ عينة جهد كل ~1ms (1kHz على Core 0) وحساب وإرسال الـ RMS كل 500ms
    sampleVoltages();

    unsigned long NowMillis = millis();
    if (NowMillis - LastPrintMillis >= 500) {
      LastPrintMillis = NowMillis;
      if (SampleCount > 0) {
        RmsVA  = sqrt(SumSqVA  / SampleCount);
        RmsVB  = sqrt(SumSqVB  / SampleCount);
        RmsVN  = sqrt(SumSqVN  / SampleCount);
        RmsVAB = sqrt(SumSqVAB / SampleCount);
        RmsVAN = sqrt(SumSqVAN / SampleCount);

        // تصفير ضوضاء السكون الخاصة بـ ESP32 ADC (< 1.65V) على جميع القيم المرسلة
        if (RmsVA  < 1.65f) RmsVA  = 0.0f;
        if (RmsVB  < 1.65f) RmsVB  = 0.0f;
        if (RmsVN  < 1.65f) RmsVN  = 0.0f;
        if (RmsVAB < 1.65f) RmsVAB = 0.0f;
        if (RmsVAN < 1.65f) RmsVAN = 0.0f;

        SumSqVA = SumSqVB = SumSqVN = SumSqVAB = SumSqVAN = 0.0;
        SampleCount = 0;

        static float FiltVab = 0.0f;
        static float FiltVan = 0.0f;
        float CalVab = 0.0f;
        float CalVan = 0.0f;
        applyVoltageCalibration(RmsVAB, RmsVAN, CalVab, CalVan);

        if (!IsRunning || CalVab < 0.05f) {
          FiltVab = 0.0f;
          FiltVan = 0.0f;
        } else if (FiltVab < 0.05f) {
          FiltVab = CalVab;
          FiltVan = CalVan;
        } else {
          FiltVab += MEAS_EMA_ALPHA * (CalVab - FiltVab);
          FiltVan += MEAS_EMA_ALPHA * (CalVan - FiltVan);
        }

        VanVolt   = FiltVan;
        VabVolt   = FiltVab;
        IdcAmpere = Ina219Ready ? (Ina219.getCurrent_mA() / 1000.0f) : 0.0f;
        sendMeasPacket();

        if (AutoPrint) {
          printVoltages();
        }
      }
    }

    vTaskDelay(1);
  }
}

void loop() {
  if (!IsRunning) return;

  static float         PhaseAngle = 0.0f;   // زاوية الطور الحالية بالراديان (0.0 .. 2*PI)
  static unsigned long LastMicros = 0;      // آخر وقت تحديث للـ PWM (us)
  unsigned long NowPwmMicros = micros();

  // منع قفزة التعويض عند إعادة التشغيل بعد فترة توقف
  if ((NowPwmMicros - LastMicros) > 2000UL) {
    LastMicros = NowPwmMicros - 200UL;
  }

  // تحديث كل 200 ميكروثانية (معدل تحديث 5kHz)
  const float StepDt = 0.0002f;             // 200us بالثانية
  if (NowPwmMicros - LastMicros >= 200) {
    LastMicros += 200;

    // تحديث حالة الإقلاع والإيقاف التدريجي وعكس الاتجاه
    if (RampState == RAMP_STARTING) {
      if (SoftStartSec <= 0) {
        RampGain  = 1.0f;
        RampState = RAMP_RUNNING;
      } else {
        RampGain += StepDt / (float)SoftStartSec;
        if (RampGain >= 1.0f) {
          RampGain  = 1.0f;
          RampState = RAMP_RUNNING;
        }
      }
    } else if (RampState == RAMP_BRAKING) {
      if (BrakingSec <= 0) {
        stopInverter();
        return;
      }
      RampGain -= StepDt / (float)BrakingSec;
      if (RampGain <= 0.0f) {
        stopInverter();
        return;
      }
    } else if (RampState == RAMP_REVERSING) {
      if (BrakingSec <= 0) {
        RampGain = 0.0f;
      } else {
        RampGain -= StepDt / (float)BrakingSec;
      }
      if (RampGain <= 0.0f) {
        RampGain  = 0.0f;
        Direction = PendingDirection;
        if (SoftStartSec > 0) {
          RampState = RAMP_STARTING;
        } else {
          RampGain  = 1.0f;
          RampState = RAMP_RUNNING;
        }
      }
    }

    float EffectiveMod = ModIndex;
    if (VfModeEnabled) {
      EffectiveMod *= constrain(OutputFreq / 50.0f, 0.1f, 1.0f);
    }
    EffectiveMod *= RampGain;

    // تحريك الزاوية حسب تردد الخرج والاتجاه
    PhaseAngle += Direction * (2.0f * PI * OutputFreq * StepDt);
    if (PhaseAngle >= 2.0f * PI) PhaseAngle -= 2.0f * PI;
    if (PhaseAngle < 0.0f)       PhaseAngle += 2.0f * PI;

    float AngA = PhaseAngle;
    float AngB = PhaseAngle - (2.0f * PI / 3.0f); // -120 درجة
    float AngC = PhaseAngle - (4.0f * PI / 3.0f); // -240 درجة

    float DutyA   = 50.0f, DutyB   = 50.0f, DutyC   = 50.0f; // نسب التشغيل (0.0 .. 100.0 %)
    bool  ActiveA = true,  ActiveB = true,  ActiveC = true;  // تفعيل الفازات

    if (IsSinglePhase) {
      float* Duties[3]  = { &DutyA, &DutyB, &DutyC };
      bool*  Actives[3] = { &ActiveA, &ActiveB, &ActiveC };
      int Leg1 = -1;
      int Leg2 = -1;

      for (int Idx = 0; Idx < 3; Idx++) {
        *Actives[Idx] = false;
        *Duties[Idx]  = 0.0f;
        if (SinglePhMask & (1 << Idx)) {
          if (Leg1 < 0) Leg1 = Idx;
          else if (Leg2 < 0) Leg2 = Idx;
        }
      }

      if (Leg1 >= 0) {
        float SinVal = sin(PhaseAngle);
        if (SinglePhMode == 1) {
          // Single-Phase Bipolar SPWM
          *Actives[Leg1] = true;
          *Duties[Leg1]  = 50.0f + (50.0f * EffectiveMod * SinVal);
          if (Leg2 >= 0) {
            *Actives[Leg2] = true;
            *Duties[Leg2]  = 50.0f - (50.0f * EffectiveMod * SinVal);
          }
        } else if (SinglePhMode == 2) {
          // Single-Phase Unipolar SPWM (3 مستويات في حالة H-Bridge)
          if (Leg2 >= 0) {
            *Actives[Leg1] = true;
            *Actives[Leg2] = true;
            if (SinVal >= 0.0f) {
              *Duties[Leg1] = 100.0f * EffectiveMod * SinVal;
              *Duties[Leg2] = 0.0f;
            } else {
              *Duties[Leg1] = 0.0f;
              *Duties[Leg2] = 100.0f * EffectiveMod * (-SinVal);
            }
          } else {
            *Actives[Leg1] = true;
            *Duties[Leg1]  = 50.0f + (50.0f * EffectiveMod * SinVal);
          }
        } else {
          // Single-Phase Square Wave (Pure أو PWM-chopped مع حد أقصى 95% لحماية الـ Bootstrap)
          if (SquareChopEnabled) {
            float ChopMod  = min(EffectiveMod, 0.90f);
            float DutyHigh = 50.0f + (50.0f * ChopMod);
            float DutyLow  = 50.0f - (50.0f * ChopMod);
            *Actives[Leg1] = true;
            *Duties[Leg1]  = (SinVal >= 0.0f) ? DutyHigh : DutyLow;
            if (Leg2 >= 0) {
              *Actives[Leg2] = true;
              *Duties[Leg2]  = (SinVal >= 0.0f) ? DutyLow : DutyHigh;
            }
          } else {
            *Actives[Leg1] = true;
            *Duties[Leg1]  = (SinVal >= 0.0f) ? 100.0f : 0.0f;
            if (Leg2 >= 0) {
              *Actives[Leg2] = true;
              *Duties[Leg2]  = (SinVal >= 0.0f) ? 0.0f : 100.0f;
            }
          }
        }
      }
    } else if (CurrentMode == MODE_SPWM) {
      // SPWM عادي
      DutyA = 50.0f + (50.0f * EffectiveMod * sin(AngA));
      DutyB = 50.0f + (50.0f * EffectiveMod * sin(AngB));
      DutyC = 50.0f + (50.0f * EffectiveMod * sin(AngC));

    } else if (CurrentMode == MODE_SVPWM) {
      // SVPWM (Space Vector Modulation باستخدام Min-Max Zero-Sequence Injection)
      // معامل 1.1547 = (2 / sqrt(3)) لاستغلال كامل جهد الـ DC Bus
      const float SvGain = 1.1547005f * EffectiveMod;
      float Va = SvGain * sin(AngA);
      float Vb = SvGain * sin(AngB);
      float Vc = SvGain * sin(AngC);

      float VMax    = max(Va, max(Vb, Vc));
      float VMin    = min(Va, min(Vb, Vc));
      float VOffset = -0.5f * (VMax + VMin);

      DutyA = constrain(50.0f + 50.0f * (Va + VOffset), 0.0f, 100.0f);
      DutyB = constrain(50.0f + 50.0f * (Vb + VOffset), 0.0f, 100.0f);
      DutyC = constrain(50.0f + 50.0f * (Vc + VOffset), 0.0f, 100.0f);

    } else if (CurrentMode == MODE_SQUARE) {
      // Square Wave (180-deg): Pure (بدون Fsw/Mod) أو PWM-chopped (مع حد أقصى 95% / أدنى 5% للـ Bootstrap)
      if (SquareChopEnabled) {
        float ChopMod  = min(EffectiveMod, 0.90f);
        float DutyHigh = 50.0f + (50.0f * ChopMod);
        float DutyLow  = 50.0f - (50.0f * ChopMod);
        DutyA = (sin(AngA) >= 0.0f) ? DutyHigh : DutyLow;
        DutyB = (sin(AngB) >= 0.0f) ? DutyHigh : DutyLow;
        DutyC = (sin(AngC) >= 0.0f) ? DutyHigh : DutyLow;
      } else {
        DutyA = (sin(AngA) >= 0.0f) ? 100.0f : 0.0f;
        DutyB = (sin(AngB) >= 0.0f) ? 100.0f : 0.0f;
        DutyC = (sin(AngC) >= 0.0f) ? 100.0f : 0.0f;
      }

    } else {
      // Square Wave (120-deg): Pure (100%) أو PWM-chopped (مع حد أقصى 95% للـ Bootstrap)
      float  Angles[3]  = { wrapAngle2Pi(AngA), wrapAngle2Pi(AngB), wrapAngle2Pi(AngC) };
      float* Duties[3]  = { &DutyA, &DutyB, &DutyC };
      bool*  Actives[3] = { &ActiveA, &ActiveB, &ActiveC };
      float  ActiveDuty = SquareChopEnabled ? min(100.0f * EffectiveMod, 95.0f) : 100.0f;

      for (int Index = 0; Index < 3; Index++) {
        if (Angles[Index] < (2.0f * PI / 3.0f)) {
          *Actives[Index] = true;
          *Duties[Index]  = ActiveDuty;
        } else if (Angles[Index] >= PI && Angles[Index] < (5.0f * PI / 3.0f)) {
          *Actives[Index] = true;
          *Duties[Index]  = 0.0f;
        } else {
          *Actives[Index] = false;
          *Duties[Index]  = 0.0f;
        }
      }
    }

    // تحديث مخارج الـ 3 فازات بأمان مع تزامن Core 0
    portENTER_CRITICAL(&McpwmMux);
    if (IsRunning) {
      setPhaseOutput(0, MCPWM_TIMER_0, ActiveA, DutyA);
      setPhaseOutput(1, MCPWM_TIMER_1, ActiveB, DutyB);
      setPhaseOutput(2, MCPWM_TIMER_2, ActiveC, DutyC);
    }
    portEXIT_CRITICAL(&McpwmMux);
  }
}