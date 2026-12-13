#include <SPI.h>
#include <Preferences.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WebSocketsServer.h>
#include "ga3fr_img.h"    // ملف صورة جعفر العمدة (310x300)
#include "arabic_title.h" // ملف صورة جملة "تيم جعفر العمدة يرحب بكم" (140x120)
#include "mohanad_img.h"  // ملف صورة Mohanad The King (300x216)
#include "team_img.h"     // ملف صورة التيم (350x196)
#include "web_ui.h"
#include "esp32/rom/miniz.h"

// =========================================================
// 1. تعريف أطراف التاتش على قناة HSPI (محفوظة)
//    يحدد أطراف SPI للتاتش وقيم معايرة الضغط والإحداثيات
// =========================================================
#define T_CLK_PIN  14
#define T_DO_PIN   12  // MISO
#define T_DIN_PIN  13  // MOSI
#define T_CS_PIN   15

// عتبة الضغط ومعايرة التاتش (محفوظة)
#define MIN_PRESSURE 800
#define TS_MINX 300
#define TS_MAXX 3800
#define TS_MINY 200
#define TS_MAXY 3680

// =========================================================
// 1B. إعدادات اتصال UART2 مع ESP التحكم (RX2=16, TX2=17)
//     يحدد سرعة الاتصال، فترات الـ Ping/Timeout، ومؤشر الحالة
// =========================================================
#define UART2_RX_PIN         16
#define UART2_TX_PIN         17
#define UART2_BAUD           115200
#define UART_PING_INTERVAL_MS 1000
#define UART_TIMEOUT_MS      2500

#define UART_DOT_X           106
#define UART_DOT_Y           23
#define UART_DOT_R           8

// =========================================================
// 2. أبعاد الشاشة وثيم الألوان الأزرق واللبني المعتمد
// =========================================================
#define SCREEN_W 480
#define SCREEN_H 320

// باليت الألوان (Blue & Cyan Theme)
#define THEME_BG_DARK    0x08C5  // كحلي داكن جداً للخلفية (#0A192F)
#define THEME_PANEL_BLUE 0x1149  // أزرق متوسط للكروت واللوحات
#define THEME_SKY_BLUE   0x3DDF  // لبني ساطع للعناوين والحدود والـ NavBar (#38BDF8)
#define THEME_CYAN_LIGHT 0x87FF  // لبني فاتح للنصوص الثانوية
#define THEME_WHITE      0xFFFF  // أبيض ناصع
#define THEME_BTN_GREEN  0x0668  // أخضر زمردي أنيق لزرار Join (#00C853)
#define THEME_BTN_BORDER 0x87F0  // إطار أخضر فاتح للزرار
#define THEME_BTN_RED    0xD004  // أحمر واضح لزرار Stop System
#define THEME_RED_BORDER 0xFBCE  // إطار أحمر فاتح للزرار
#define THEME_MUTED_BLUE 0x226D  // لون باهت للأزرار غير النشطة في الـ NavBar
#define THEME_GRAY_BG    0x4228  // رمادي داكن للرسائل العائمة
#define THEME_GRAY_BD    0xAD55  // إطار رمادي فاتح للرسائل العائمة
#define THEME_GOLD       0xFEA0  // ذهبي ساطع لزرار Surprise والنصوص الملكية
#define THEME_GOLD_BD    0xFFF0  // إطار ذهبي فاتح

// =========================================================
// 3. إحداثيات شاشة البداية (محفوظة مع رفع الجملة وإضافة Surprise)
// =========================================================
#define TITLE_IMG_X 333
#define TITLE_IMG_Y 16

#define SURPRISE_BTN_X 338
#define SURPRISE_BTN_Y 164
#define SURPRISE_BTN_W 130
#define SURPRISE_BTN_H 48
#define SURPRISE_BTN_R 16

#define JOIN_BTN_X  338
#define JOIN_BTN_Y  236
#define JOIN_BTN_W  130
#define JOIN_BTN_H  52
#define JOIN_BTN_R  18

// =========================================================
// 4. إحداثيات الـ Nav Bar وأزرار المود الدائرية
// =========================================================
#define NAVBAR_H        46

// أزرار التنقل في الـ NavBar
#define BACK_BTN_X      8
#define BACK_BTN_Y      6
#define NAV_BTN_W       38
#define NAV_BTN_H       34

#define FWD_BTN_X       52
#define FWD_BTN_Y       6

// زرار الـ Home المكبر على اليمين لسهولة التاتش
#define HOME_BTN_W      52
#define HOME_BTN_H      36
#define HOME_BTN_X      (SCREEN_W - HOME_BTN_W - 6) // 422
#define HOME_BTN_Y      5

// منطقة استجابة التاتش الموسعة لزرار الـ Home (تغطي الزاوية اليمنى بالكامل)
#define HOME_HIT_X1     416
#define HOME_HIT_X2     480
#define HOME_HIT_Y1     0
#define HOME_HIT_Y2     56

// منطقة الأزرار الدائرية (تم ضبط الأبعاد لتكبير الزرار النشط بوضوح دون تداخل)
#define CIRCLE_X          52   // مركز الدوائر
#define CIRCLE_R_ACTIVE   41   // نصف قطر الزرار النشط (قطر 82px)
#define CIRCLE_R_INACTIVE 31   // نصف قطر الأزرار غير النشطة (قطر 62px)

#define BTN_MEAS_Y        95
#define BTN_3PH_Y         183
#define BTN_1PH_Y         271

// =========================================================
// 5. نظام إدارة الصفحات والمود (Navigation & State System)
//    يدير سجل الصفحات، المود الرئيسي، مود الـ 3-Phase، وحالة التشغيل
// =========================================================
enum PageID {
  PAGE_WELCOME     = 0,
  PAGE_MAIN        = 1,
  PAGE_SCOPE       = 2,
  PAGE_3PH_SVM     = 3,
  PAGE_3PH_SPWM    = 4,
  PAGE_3PH_SQ180     = 5,
  PAGE_3PH_SQ120     = 6,
  PAGE_3PH_SETTING   = 7,
  PAGE_3PH_ADV_SET   = 8,
  PAGE_1PH_SPWM      = 9,
  PAGE_1PH_UNIPOLAR  = 10,
  PAGE_1PH_SQUARE    = 11,
  PAGE_1PH_SETTING   = 12,
  PAGE_SURPRISE      = 13,
  PAGE_TEAM          = 14
  // أي صفحة جديدة هتتضاف مستقبلاً تتحط هنا في الـ enum
};

enum SystemMode {
  MODE_NONE         = 0,
  MODE_MEASUREMENTS = 1,
  MODE_THREE_PHASE  = 2,
  MODE_SINGLE_PHASE = 3
};

enum ThreePhaseSubMode {
  MOD_3PH_NONE  = 0,
  MOD_3PH_SVM   = 1,
  MOD_3PH_SPWM  = 2,
  MOD_3PH_SQ180 = 3,
  MOD_3PH_SQ120 = 4
};

enum SinglePhaseSubMode {
  MOD_1PH_NONE     = 0,
  MOD_1PH_SPWM     = 1,
  MOD_1PH_UNIPOLAR = 2,
  MOD_1PH_SQUARE   = 3
};

// سجل الصفحات (History Stack) للتنقل للأمام والخلف مثل المتصفح
#define MAX_HISTORY 20
PageID PageHistory[MAX_HISTORY];       // مصفوفة سجل الصفحات (0 .. MAX_HISTORY-1)
int HistoryIndex    = -1;              // المؤشر الحالي في السجل (-1 .. MAX_HISTORY-1)
int HistoryMaxIndex = -1;              // أقصى صفحة تم الوصول إليها للأمام (-1 .. MAX_HISTORY-1)

PageID             CurrentPage   = PAGE_WELCOME; // الصفحة المعروضة حالياً (PAGE_WELCOME .. PAGE_1PH_SQUARE)
SystemMode         CurrentMode   = MODE_NONE;    // المود الجانبي النشط (NONE / MEAS / 3PH / 1PH)
ThreePhaseSubMode  Active3PhMode = MOD_3PH_NONE; // مود الـ 3-Phase الفعال (0=NONE .. 4=SQ120)
SinglePhaseSubMode Active1PhMode = MOD_1PH_NONE; // مود الـ 1-Phase الفعال (0=NONE .. 3=SQUARE)
uint8_t            SinglePhMask  = 0x03;         // قناع الفازات المختارة في 1-Phase (bit0=A, bit1=B, bit2=C)
bool               Running3Ph    = false;        // حالة تشغيل وضع الـ 3-Phase
bool               Running1Ph    = false;        // حالة تشغيل وضع الـ 1-Phase
int               ForceStart    = 0;            // للتجربة: لو 1 يعمل Start بدون شروط الأمان
bool              ToastActive   = false;        // حالة ظهور رسالة الخطأ العائمة
unsigned long     ToastExpireMs = 0;            // وقت اختفاء رسالة الخطأ العائمة (ms)

struct ThreePhaseConfig {
  int ModIndex;      // 0 .. 100 (%)
  long SwitchFreqHz; // 100 .. 60000 (Hz)
};

// إعدادات كل مود من الـ 4 (SVM, SPWM, Square 180, Square 120)
ThreePhaseConfig ThreePhConfigs[4] = {
  { 80, 10000 }, // SVM
  { 80, 10000 }, // SPWM
  { 100, 1000 }, // Square 180
  { 100, 1000 }  // Square 120
};

// إعدادات كل مود من الـ 3 في Single Phase (SPWM, Unipolar, Square)
ThreePhaseConfig SinglePhConfigs[3] = {
  { 80, 10000 }, // 1Ph SPWM
  { 80, 10000 }, // 1Ph Unipolar
  { 100, 1000 }  // 1Ph Square
};

int  OutputFreqHz   = 50;    // تردد الخرج المشترك للـ 3-Phase (1 .. 200 Hz)
int  PhaseDirection = 1;     // اتجاه تتابع الفازات (1 = A-B-C, -1 = A-C-B)
int  SoftStartSec   = 2;     // زمن الإقلاع التدريجي بالثواني (0 .. 10 s)
int  BrakingSec     = 2;     // زمن الإيقاف التدريجي بالثواني (0 .. 10 s)
bool VfModeEnabled     = false; // تفعيل ثبات نسبة الجهد للتردد V/f (true / false)
bool SquareChopEnabled = false; // true = إدخال تأثير Mod و Fsw في السكوير، false = Pure Square

char RampStateText[16] = "IDLE"; // نص حالة التدريج الحالية من 3Ph
int  RampPercent       = 0;      // نسبة التدريج الحالية (0 .. 100 %)
bool ReversingActive   = false;  // هل عملية عكس الدوران شغالة حالياً حتى الـ Steady State
const char* CurrentNavTitle = "Ga3fr El3omda"; // عنوان الصفحة الحالية في الـ NavBar
char LastNavBannerKey[40]   = "";              // كاش لمنع إعادة رسم بانر الـ NavBar بدون تغيير
bool LastBannerWasPill      = false;           // هل آخر حالة مرسومة كانت كبسولة أم عنوان
uint16_t LastBannerPillBg   = 0;               // لون خلفية آخر كبسولة مرسومة
char NavNoticeText[32]      = "";              // نص إشعار الحالة المؤقت في الـ NavBar
uint16_t NavNoticeBg        = THEME_BTN_RED;   // لون خلفية الإشعار المؤقت
unsigned long NavNoticeExpireMs = 0;           // وقت انتهاء الإشعار المؤقت (ms)
int           TeamPairIdx       = 0;           // مؤشر شريط أسماء التيم الحالي (0 .. 3)
unsigned long LastTeamRotateMs  = 0;           // آخر وقت تبديل لأسماء التيم (ms)

// =========================================================
// 6. متغيرات القياسات (تُحدَّث دورياً عبر UART2 من ESP التحكم)
//    تحفظ آخر قيم RMS مستلمة لعرضها في كروت الـ Measure
// =========================================================
float VanVolt   = 0.0f; // جهد الفازة للنيوترال (V)
float VabVolt   = 0.0f; // الجهد الخطي بين فازتين (V)
float IdcAmpere = 0.0f; // تيار الدخل المستمر (A)
float VacAmpere = 0.0f; // تيار الخرج المتردد (A)
float PinWatt   = 0.0f; // قدرة الدخل المستمرة Pin = 18 * Idc (W)
float PoutWatt  = 0.0f; // قدرة الخرج الفعالة Pout (W)

// =========================================================
// 7. الكائنات والمتغيرات العامة
//    كائنات الشاشة والتاتش ومتغيرات توقيت اللمس وحالة اتصال UART2
// =========================================================
#define EEPROM_SAVE_DELAY_MS 600 // تأخير الحفظ بعد آخر تعديل لحماية الفلاش (ms)

Preferences   SettingsPrefs;              // كائن حفظ الإعدادات في ذاكرة NVS (EEPROM)
bool          SettingsDirty      = false; // هل توجد تعديلات غير محفوظة بعد (true / false)
unsigned long LastSettingsEditMs = 0;     // وقت آخر تعديل لإعدادات المستخدم (ms)

SPIClass TouchSpi(HSPI);
XPT2046_Touchscreen TouchScreen(T_CS_PIN);
TFT_eSPI TftDisplay = TFT_eSPI();

unsigned long LastTouchTime    = 0;     // آخر وقت استجابة للتاتش (ms)
unsigned long LastUartPingTime = 0;     // آخر وقت إرسال PING (ms)
unsigned long LastUartRxTime   = 0;     // آخر وقت استقبال رد من ESP التحكم (ms)
bool          HasUartRx        = false; // هل تم استلام أي بيانات من UART2 (true / false)
bool          UartConnected    = false; // حالة اتصال UART2 الحالية (true / false)
bool          RemoteUsbMode    = false; // هل ESP التحكم في وضع USB حالياً (true / false)
bool          RemoteSysError   = false; // هل يوجد خطأ نظام في ESP التحكم (true / false)
uint16_t      LastDotColor     = 0;     // آخر لون مرسوم لنقطة الحالة لمنع الوميض المتكرر

char    UartRxBuf[96];                  // بافر استقبال سطور UART2
uint8_t UartRxLen = 0;                  // طول السطر الحالي في البافر (0 .. 95)

// تعريفات مسبقة للدوال
void drawUartStatusDot();
void updateNavBarStatusBanner();
void sendControlPacket(int ConfigIdx);
void send1PhControlPacket(int ConfigIdx);
void processUartRx();
void updateUartLinkStatus();
void renderCurrentPage();
void navigateTo(PageID NewPage);
void goBack();
void goForward();
void drawMathSymbol(int CenterX, int CenterY, const char* MainChar, const char* SubText, uint16_t TextColor, uint16_t BgColor);
void drawMeasureCards();
void drawMeasureCard(int CardX, int CardY, int CardW, int CardH, const char* MainChar, const char* SubText, const char* Unit, float Value);
void drawDualMeasureCard(int CardX, int CardY, int CardW, int CardH, const char* Title, const char* Label1, float Value1, const char* Label2, float Value2, const char* Unit);
void drawThreePhaseCards();
void drawThreePhaseCard(int CardX, int CardY, int CardW, int CardH, const char* Title, bool IsOn);
void drawThreePhaseBottomButtons();
void drawSinglePhaseBottomButtons();
void drawGreenActionButton(const char* Label);
void updateMeasureValues();
void drawPlaceholderPanel(const char* Title);
void drawActiveModeContent();
void drawPlaceholderPage(const char* NavTitle, const char* PanelTitle, const char* SubTitle);
int getModPageIndex(PageID Page);
void drawModWaveform(int ModeIdx);
void drawModSliders(int ModeIdx);
void drawModDetailPage(PageID Page);
void updateSettingRampStatus();
void sendAdvSettingPacket();
void broadcastWebState();
void setupWebServer();

// فك ضغط الصور المضغوطة lossless (zlib) عبر ROM miniz بدون زيادة دائمة في الرام
static void streamZlibRgb565(const uint8_t* CompData, size_t CompLen, int W, int H,
                             void (*OnRow)(int RowY, const uint16_t* Row, int Width, void* Ctx), void* Ctx) {
  tinfl_decompressor* Dec = (tinfl_decompressor*)malloc(sizeof(tinfl_decompressor));
  uint8_t* Dict = (uint8_t*)malloc(TINFL_LZ_DICT_SIZE);
  if (!Dec || !Dict) {
    if (Dec) free(Dec);
    if (Dict) free(Dict);
    return;
  }
  tinfl_init(Dec);

  const uint8_t* InPtr = CompData;
  size_t InLeft = CompLen;
  size_t DictOfs = 0;

  uint8_t RowBuf[360 * 2];
  size_t RowBytes = (size_t)W * 2;
  size_t RowPos = 0;
  int RowY = 0;

  for (;;) {
    size_t InBytes = InLeft;
    size_t OutBytes = TINFL_LZ_DICT_SIZE - DictOfs;
    tinfl_status Status = tinfl_decompress(
        Dec, InPtr, &InBytes, Dict, Dict + DictOfs, &OutBytes,
        TINFL_FLAG_PARSE_ZLIB_HEADER | (InBytes < InLeft ? TINFL_FLAG_HAS_MORE_INPUT : 0));

    InPtr += InBytes;
    InLeft -= InBytes;

    for (size_t I = 0; I < OutBytes && RowY < H; I++) {
      RowBuf[RowPos++] = Dict[DictOfs + I];
      if (RowPos == RowBytes) {
        OnRow(RowY++, (const uint16_t*)RowBuf, W, Ctx);
        RowPos = 0;
      }
    }

    DictOfs = (DictOfs + OutBytes) & (TINFL_LZ_DICT_SIZE - 1);
    if (Status <= TINFL_STATUS_DONE || RowY >= H) break;
  }

  free(Dict);
  free(Dec);
}

static void tftRowCallback(int RowY, const uint16_t* Row, int Width, void* Ctx) {
  int* P = (int*)Ctx;
  TftDisplay.pushImage(P[0], P[1] + RowY, Width, 1, (uint16_t*)Row);
}

static void pushCompressedImage(int X, int Y, int W, int H, const uint8_t* ZData, size_t ZLen) {
  int Ctx[2] = { X, Y };
  streamZlibRgb565(ZData, ZLen, W, H, tftRowCallback, Ctx);
}

WebServer        webServer(80);
DNSServer        dnsServer;
WebSocketsServer webSocket(81);

void loadSettingsFromEeprom() {
  SettingsPrefs.begin("ga3fr_cfg", true);
  Active3PhMode = (ThreePhaseSubMode)constrain(SettingsPrefs.getInt("mode3ph", (int)MOD_3PH_NONE), 0, 4);

  const int  DefMod[4]  = { 80, 80, 100, 100 };
  const long DefFreq[4] = { 10000, 10000, 1000, 1000 };
  for (int Idx = 0; Idx < 4; Idx++) {
    char KeyM[8], KeyF[8];
    snprintf(KeyM, sizeof(KeyM), "m%d", Idx);
    snprintf(KeyF, sizeof(KeyF), "f%d", Idx);
    ThreePhConfigs[Idx].ModIndex     = constrain(SettingsPrefs.getInt(KeyM, DefMod[Idx]), 0, 100);
    ThreePhConfigs[Idx].SwitchFreqHz = constrain(SettingsPrefs.getLong(KeyF, DefFreq[Idx]), 100L, 60000L);
  }

  OutputFreqHz   = constrain(SettingsPrefs.getInt("outfreq", 50), 1, 200);
  PhaseDirection = (SettingsPrefs.getInt("dir", 1) == -1) ? -1 : 1;
  SoftStartSec   = constrain(SettingsPrefs.getInt("sstart", 2), 0, 10);
  BrakingSec     = constrain(SettingsPrefs.getInt("brake", 2), 0, 10);
  VfModeEnabled     = SettingsPrefs.getBool("vfmode", false);
  SquareChopEnabled = SettingsPrefs.getBool("sqchop", false);

  Active1PhMode  = (SinglePhaseSubMode)constrain(SettingsPrefs.getInt("mode1ph", (int)MOD_1PH_NONE), 0, 3);
  SinglePhMask   = (uint8_t)constrain(SettingsPrefs.getInt("mask1ph", 3), 0, 7);
  const int  Def1Mod[3]  = { 80, 80, 100 };
  const long Def1Freq[3] = { 10000, 10000, 1000 };
  for (int Idx = 0; Idx < 3; Idx++) {
    char KeyM[10], KeyF[10];
    snprintf(KeyM, sizeof(KeyM), "s1m%d", Idx);
    snprintf(KeyF, sizeof(KeyF), "s1f%d", Idx);
    SinglePhConfigs[Idx].ModIndex     = constrain(SettingsPrefs.getInt(KeyM, Def1Mod[Idx]), 0, 100);
    SinglePhConfigs[Idx].SwitchFreqHz = constrain(SettingsPrefs.getLong(KeyF, Def1Freq[Idx]), 100L, 60000L);
  }
  SettingsPrefs.end();

  // أمان: لا يُحفظ التشغيل أبداً ويبدأ الإنفرتر متوقفاً دائماً بعد أي Reset
  Running3Ph = false;
  Running1Ph = false;
}

void saveSettingsToEeprom() {
  SettingsPrefs.begin("ga3fr_cfg", false);
  SettingsPrefs.putInt("mode3ph", (int)Active3PhMode);
  for (int Idx = 0; Idx < 4; Idx++) {
    char KeyM[8], KeyF[8];
    snprintf(KeyM, sizeof(KeyM), "m%d", Idx);
    snprintf(KeyF, sizeof(KeyF), "f%d", Idx);
    SettingsPrefs.putInt(KeyM, ThreePhConfigs[Idx].ModIndex);
    SettingsPrefs.putLong(KeyF, ThreePhConfigs[Idx].SwitchFreqHz);
  }
  SettingsPrefs.putInt("outfreq", OutputFreqHz);
  SettingsPrefs.putInt("dir", PhaseDirection);
  SettingsPrefs.putInt("sstart", SoftStartSec);
  SettingsPrefs.putInt("brake", BrakingSec);
  SettingsPrefs.putBool("vfmode", VfModeEnabled);
  SettingsPrefs.putBool("sqchop", SquareChopEnabled);

  SettingsPrefs.putInt("mode1ph", (int)Active1PhMode);
  SettingsPrefs.putInt("mask1ph", (int)SinglePhMask);
  for (int Idx = 0; Idx < 3; Idx++) {
    char KeyM[10], KeyF[10];
    snprintf(KeyM, sizeof(KeyM), "s1m%d", Idx);
    snprintf(KeyF, sizeof(KeyF), "s1f%d", Idx);
    SettingsPrefs.putInt(KeyM, SinglePhConfigs[Idx].ModIndex);
    SettingsPrefs.putLong(KeyF, SinglePhConfigs[Idx].SwitchFreqHz);
  }
  SettingsPrefs.end();

  SettingsDirty = false;
}

void markSettingsDirty() {
  SettingsDirty = true;
  LastSettingsEditMs = millis();
}

void processPendingEepromSave() {
  if (SettingsDirty && (millis() - LastSettingsEditMs >= EEPROM_SAVE_DELAY_MS)) {
    saveSettingsToEeprom();
  }
}

void resetSettingsToDefault() {
  SettingsPrefs.begin("ga3fr_cfg", false);
  SettingsPrefs.clear();
  SettingsPrefs.end();
  SettingsDirty = false;

  Active3PhMode      = MOD_3PH_NONE;
  ThreePhConfigs[0]  = { 80, 10000 };
  ThreePhConfigs[1]  = { 80, 10000 };
  ThreePhConfigs[2]  = { 100, 1000 };
  ThreePhConfigs[3]  = { 100, 1000 };
  Active1PhMode      = MOD_1PH_NONE;
  SinglePhMask       = 0x03;
  SinglePhConfigs[0] = { 80, 10000 };
  SinglePhConfigs[1] = { 80, 10000 };
  SinglePhConfigs[2] = { 100, 1000 };
  OutputFreqHz       = 50;
  PhaseDirection     = 1;
  SoftStartSec       = 2;
  BrakingSec         = 2;
  VfModeEnabled      = false;
  SquareChopEnabled  = false;
  Running3Ph         = false;
  Running1Ph         = false;

  sendControlPacket(-1);
  sendSettingPacket();
  sendAdvSettingPacket();
}

// =========================================================
// 8. دالة قراءة التاتش المضبوطة (محفوظة)
// =========================================================
bool getTouchPoint(uint16_t *TouchX, uint16_t *TouchY) {
  if (!TouchScreen.touched()) return false;

  TS_Point Point = TouchScreen.getPoint();

  bool IsNearEdge = (Point.x >= 3550 || Point.x <= 450 || Point.y >= 3450 || Point.y <= 350);
  int  ReqPressure = IsNearEdge ? 450 : MIN_PRESSURE;

  if (Point.z < ReqPressure || Point.x < 30 || Point.x > 4090 || Point.y < 30 || Point.y > 4090) {
    return false;
  }

  int MappedX = map(Point.x, TS_MAXX, TS_MINX, 0, SCREEN_W);
  int MappedY = map(Point.y, TS_MAXY, TS_MINY, 0, SCREEN_H);

  *TouchX = constrain(MappedX, 0, SCREEN_W);
  *TouchY = constrain(MappedY, 0, SCREEN_H);

  return true;
}

// =========================================================
// 9. دوال إدارة التنقل (History Management)
// =========================================================
void navigateTo(PageID NewPage) {
  // شاشة الترحيب (Home) خارج سجل التنقل حتى لا يرجع إليها زر Back
  if (NewPage == PAGE_WELCOME) {
    CurrentPage = NewPage;
    renderCurrentPage();
    return;
  }

  if (HistoryIndex >= 0 && PageHistory[HistoryIndex] == NewPage) {
    CurrentPage = NewPage;
    renderCurrentPage();
    return;
  }

  if (HistoryIndex < MAX_HISTORY - 1) {
    HistoryIndex++;
    PageHistory[HistoryIndex] = NewPage;
    HistoryMaxIndex = HistoryIndex;
  } else {
    for (int Index = 0; Index < MAX_HISTORY - 1; Index++) {
      PageHistory[Index] = PageHistory[Index + 1];
    }
    PageHistory[MAX_HISTORY - 1] = NewPage;
    HistoryIndex = MAX_HISTORY - 1;
    HistoryMaxIndex = MAX_HISTORY - 1;
  }

  CurrentPage = NewPage;
  renderCurrentPage();
}

void sendControlPacket(int ConfigIdx) {
  int ModVal   = (ConfigIdx >= 0 && ConfigIdx < 4) ? ThreePhConfigs[ConfigIdx].ModIndex : 0;
  long FreqVal = (ConfigIdx >= 0 && ConfigIdx < 4) ? ThreePhConfigs[ConfigIdx].SwitchFreqHz : 0;

  char Packet[80];
  snprintf(Packet, sizeof(Packet), "CTRL,RUN=%d,MODE=%d,MOD=%d,FREQ=%ld,CHOP=%d",
           Running3Ph ? 1 : 0, (int)Active3PhMode, ModVal, FreqVal, SquareChopEnabled ? 1 : 0);

  Serial2.println(Packet);
  Serial.println(Packet);
  broadcastWebState();
}

void send1PhControlPacket(int ConfigIdx) {
  int ModVal   = (ConfigIdx >= 0 && ConfigIdx < 3) ? SinglePhConfigs[ConfigIdx].ModIndex : 0;
  long FreqVal = (ConfigIdx >= 0 && ConfigIdx < 3) ? SinglePhConfigs[ConfigIdx].SwitchFreqHz : 0;

  char Packet[80];
  snprintf(Packet, sizeof(Packet), "1PH,RUN=%d,MODE=%d,MASK=%d,MOD=%d,FREQ=%ld,CHOP=%d",
           Running1Ph ? 1 : 0, (int)Active1PhMode, (int)SinglePhMask, ModVal, FreqVal, SquareChopEnabled ? 1 : 0);

  Serial2.println(Packet);
  Serial.println(Packet);
  broadcastWebState();
}

void sendSettingPacket() {
  char Packet[48];
  snprintf(Packet, sizeof(Packet), "SET,OUTFREQ=%d,DIR=%d", OutputFreqHz, PhaseDirection);
  Serial2.println(Packet);
  Serial.println(Packet);
  broadcastWebState();
}

void sendAdvSettingPacket() {
  char Packet[48];
  snprintf(Packet, sizeof(Packet), "ADV,START=%d,BRAKE=%d,VF=%d",
           SoftStartSec, BrakingSec, VfModeEnabled ? 1 : 0);
  Serial2.println(Packet);
  Serial.println(Packet);
  broadcastWebState();
}

uint16_t getUartDotColor() {
  unsigned long Now = millis();
  if (!UartConnected || RemoteSysError) {
    // مشكلة في الاتصال أو خطأ عام -> Blink سريع كل 500ms
    return (((Now / 500UL) % 2UL) == 0) ? THEME_BTN_RED : THEME_BG_DARK;
  }
  if (RemoteUsbMode) {
    // ESP التحكم في وضع USB -> تشتغل ثانيتين وتفصل نص ثانية
    return ((Now % 2500UL) < 2000UL) ? THEME_BTN_GREEN : THEME_BG_DARK;
  }
  // الحالة الطبيعية (Steady State) -> أخضر ثابت
  return THEME_BTN_GREEN;
}

void drawUartStatusDot() {
  if (CurrentPage == PAGE_WELCOME) return;
  uint16_t DotColor = getUartDotColor();
  LastDotColor = DotColor;
  TftDisplay.fillCircle(UART_DOT_X, UART_DOT_Y, UART_DOT_R, DotColor);
  TftDisplay.drawCircle(UART_DOT_X, UART_DOT_Y, UART_DOT_R, THEME_WHITE);
}

void showErrorToast(const char* Msg) {
  int BoxX = 132;
  int BoxY = 126;
  int BoxW = 330;
  int BoxH = 74;

  // ظل خفيف أسفل الرسالة العائمة
  TftDisplay.fillRoundRect(BoxX + 3, BoxY + 3, BoxW, BoxH, 12, THEME_BG_DARK);
  TftDisplay.fillRoundRect(BoxX, BoxY, BoxW, BoxH, 12, THEME_GRAY_BG);
  TftDisplay.drawRoundRect(BoxX, BoxY, BoxW, BoxH, 12, THEME_GRAY_BD);

  // أيقونة Error (دائرة حمراء بعلامة !)
  int IconX = BoxX + 30;
  int IconY = BoxY + (BoxH / 2);
  TftDisplay.fillCircle(IconX, IconY, 17, THEME_BTN_RED);
  TftDisplay.drawCircle(IconX, IconY, 17, THEME_RED_BORDER);
  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_WHITE, THEME_BTN_RED);
  TftDisplay.drawString("!", IconX, IconY + 1, 4);

  // عنوان ونص الخطأ
  TftDisplay.setTextDatum(TL_DATUM);
  TftDisplay.setTextColor(THEME_RED_BORDER, THEME_GRAY_BG);
  TftDisplay.drawString("ERROR", BoxX + 58, BoxY + 12, 2);

  TftDisplay.setTextColor(THEME_WHITE, THEME_GRAY_BG);
  TftDisplay.drawString(Msg, BoxX + 58, BoxY + 36, 4);

  ToastActive   = true;
  ToastExpireMs = millis() + 2000UL;
}

void triggerNavNotice(const char* Text, uint16_t BgColor, unsigned long DurationMs = 3000UL) {
  strncpy(NavNoticeText, Text, sizeof(NavNoticeText) - 1);
  NavNoticeText[sizeof(NavNoticeText) - 1] = '\0';
  NavNoticeBg       = BgColor;
  NavNoticeExpireMs = millis() + DurationMs;
  updateNavBarStatusBanner();
}

void updateNavBarStatusBanner() {
  if (CurrentPage == PAGE_WELCOME || CurrentPage == PAGE_SURPRISE) return;

  char Key[40]   = "TITLE";
  char Label[40] = "";
  uint16_t PillBg    = THEME_BG_DARK;
  uint16_t BarColor  = THEME_BTN_GREEN;
  int      FillPct   = 0;
  bool     ShowBar   = false;
  bool     ShowPill  = true;

  if (ReversingActive && (strcmp(RampStateText, "REVERSING") == 0 || strcmp(RampStateText, "STARTING") == 0)) {
    snprintf(Key, sizeof(Key), "REV:%d:%d", PhaseDirection, RampPercent);
    snprintf(Label, sizeof(Label), "REV %s %d%%", (PhaseDirection == 1) ? "A-B-C" : "A-C-B", RampPercent);
    BarColor = THEME_SKY_BLUE;
    FillPct  = RampPercent;
    ShowBar  = true;
  } else if (strcmp(RampStateText, "STARTING") == 0) {
    float RemSec = ((100 - RampPercent) / 100.0f) * (float)SoftStartSec;
    snprintf(Key, sizeof(Key), "ST:%d:%.1f", RampPercent, RemSec);
    snprintf(Label, sizeof(Label), "START %d%% (%.1fs)", RampPercent, RemSec);
    BarColor = THEME_BTN_GREEN;
    FillPct  = RampPercent;
    ShowBar  = true;
  } else if (strcmp(RampStateText, "BRAKING") == 0) {
    float RemSec = (RampPercent / 100.0f) * (float)BrakingSec;
    snprintf(Key, sizeof(Key), "BR:%d:%.1f", RampPercent, RemSec);
    snprintf(Label, sizeof(Label), "BRAKE %d%% (%.1fs)", RampPercent, RemSec);
    BarColor = THEME_BTN_RED;
    FillPct  = RampPercent;
    ShowBar  = true;
  } else if (NavNoticeExpireMs > 0 && millis() < NavNoticeExpireMs) {
    snprintf(Key, sizeof(Key), "N:%s", NavNoticeText);
    snprintf(Label, sizeof(Label), "%s", NavNoticeText);
    PillBg = NavNoticeBg;
  } else {
    NavNoticeExpireMs = 0;
    ShowPill = false;
    snprintf(Key, sizeof(Key), "TITLE:%s", CurrentNavTitle);
  }

  if (strcmp(Key, LastNavBannerKey) == 0) return;
  strncpy(LastNavBannerKey, Key, sizeof(LastNavBannerKey) - 1);
  LastNavBannerKey[sizeof(LastNavBannerKey) - 1] = '\0';

  const int AreaX = 122;
  const int AreaY = 4;
  const int AreaW = 242;
  const int AreaH = 38;

  if (!ShowPill) {
    TftDisplay.fillRect(AreaX, AreaY, AreaW, AreaH, THEME_SKY_BLUE);
    TftDisplay.setTextDatum(MC_DATUM);
    TftDisplay.setTextColor(THEME_BG_DARK, THEME_SKY_BLUE);
    TftDisplay.drawString(CurrentNavTitle, SCREEN_W / 2, NAVBAR_H / 2 + 1, 4);
    LastBannerWasPill = false;
    return;
  }

  if (!LastBannerWasPill || PillBg != LastBannerPillBg) {
    if (!LastBannerWasPill) {
      TftDisplay.fillRect(AreaX, AreaY, AreaW, AreaH, THEME_SKY_BLUE);
    }
    TftDisplay.fillRoundRect(AreaX, AreaY + 2, AreaW, AreaH - 4, 8, PillBg);
    TftDisplay.drawRoundRect(AreaX, AreaY + 2, AreaW, AreaH - 4, 8, THEME_WHITE);
  } else {
    TftDisplay.fillRect(AreaX + 8, AreaY + 5, AreaW - 16, 18, PillBg);
  }
  LastBannerWasPill = true;
  LastBannerPillBg  = PillBg;

  if (ShowBar) {
    int BarX = AreaX + 10;
    int BarY = AreaY + AreaH - 11;
    int BarW = AreaW - 20;
    int BarH = 5;
    int FillW = constrain((BarW * FillPct) / 100, 0, BarW);
    TftDisplay.fillRoundRect(BarX, BarY, BarW, BarH, 2, THEME_MUTED_BLUE);
    if (FillW > 2) {
      TftDisplay.fillRoundRect(BarX, BarY, FillW, BarH, 2, BarColor);
    }
    TftDisplay.setTextDatum(MC_DATUM);
    TftDisplay.setTextColor(THEME_WHITE, PillBg);
    TftDisplay.drawString(Label, AreaX + (AreaW / 2), AreaY + 14, 2);
  } else {
    TftDisplay.setTextDatum(MC_DATUM);
    TftDisplay.setTextColor(THEME_WHITE, PillBg);
    TftDisplay.drawString(Label, AreaX + (AreaW / 2), AreaY + (AreaH / 2), 2);
  }
}

void forceSystemStopOnDisconnect() {
  if (Running3Ph || Running1Ph) {
    Running3Ph = false;
    Running1Ph = false;
    if (CurrentPage == PAGE_MAIN) {
      if (CurrentMode == MODE_THREE_PHASE) drawThreePhaseBottomButtons();
      else if (CurrentMode == MODE_SINGLE_PHASE) drawSinglePhaseBottomButtons();
    }
    broadcastWebState();
  }
}

void syncAllSettingsToController() {
  forceSystemStopOnDisconnect();
  if (CurrentMode == MODE_SINGLE_PHASE) {
    send1PhControlPacket((Active1PhMode >= 1 && Active1PhMode <= 3) ? (Active1PhMode - 1) : -1);
  } else {
    sendControlPacket((Active3PhMode >= 1 && Active3PhMode <= 4) ? (Active3PhMode - 1) : -1);
  }
  sendSettingPacket();
  sendAdvSettingPacket();
}

void handleUartLine(const char* Line) {
  if (strncmp(Line, "PONG", 4) == 0 || strncmp(Line, "ACK", 3) == 0) {
    HasUartRx = true;
    LastUartRxTime = millis();
    bool WasUsb = RemoteUsbMode;
    RemoteUsbMode = false;
    RemoteSysError = false;
    if (WasUsb) {
      syncAllSettingsToController();
    }
    updateNavBarStatusBanner();
    broadcastWebState();
    return;
  }

  if (strncmp(Line, "STAT,USB", 8) == 0) {
    HasUartRx = true;
    LastUartRxTime = millis();
    bool WasUsb = RemoteUsbMode;
    RemoteUsbMode = true;
    RemoteSysError = false;
    ReversingActive = false;
    forceSystemStopOnDisconnect();
    if (!WasUsb) {
      triggerNavNotice("USB MODE", THEME_PANEL_BLUE, 3000UL);
    }
    broadcastWebState();
    return;
  }

  if (strncmp(Line, "STAT,ERR", 8) == 0) {
    HasUartRx = true;
    LastUartRxTime = millis();
    bool WasErr = RemoteSysError;
    RemoteSysError = true;
    ReversingActive = false;
    if (!WasErr) {
      triggerNavNotice("SYS FAULT!", THEME_BTN_RED, 4000UL);
    }
    broadcastWebState();
    return;
  }

  if (strncmp(Line, "MEAS,", 5) == 0) {
    float Van = 0, Vab = 0, Idc = 0, Vac = 0, Pin = 0, Pout = 0;
    int Parsed = sscanf(Line + 5, "%f,%f,%f,%f,%f,%f", &Van, &Vab, &Idc, &Vac, &Pin, &Pout);
    if (Parsed >= 4) {
      HasUartRx = true;
      LastUartRxTime = millis();
      VanVolt   = Van;
      VabVolt   = Vab;
      IdcAmpere = Idc;
      VacAmpere = Vac;
      if (Parsed >= 6) {
        PinWatt  = Pin;
        PoutWatt = Pout;
      } else {
        PinWatt = 18.0f * max(0.0f, Idc);
        float MaxNet = 18.0f * max(0.0f, Idc - 0.16f);
        PoutWatt = (Running3Ph || Running1Ph) ? constrain(1.7320508f * Vab * Vac * 0.95f, 0.0f, MaxNet) : 0.0f;
      }
      updateMeasureValues();
      broadcastWebState();
    }
    return;
  }

  if (strncmp(Line, "RAMP,", 5) == 0) {
    char StateBuf[16] = "IDLE";
    int  PctVal       = 0;
    if (sscanf(Line + 5, "%15[^,],%d", StateBuf, &PctVal) == 2) {
      HasUartRx = true;
      LastUartRxTime = millis();
      strncpy(RampStateText, StateBuf, sizeof(RampStateText) - 1);
      RampStateText[sizeof(RampStateText) - 1] = '\0';
      RampPercent = constrain(PctVal, 0, 100);
      if (strcmp(RampStateText, "REVERSING") == 0) {
        ReversingActive = true;
      } else if (strcmp(RampStateText, "RUNNING") == 0 || strcmp(RampStateText, "IDLE") == 0) {
        ReversingActive = false;
      }
      updateNavBarStatusBanner();
      if (CurrentPage == PAGE_3PH_SETTING || CurrentPage == PAGE_1PH_SETTING) {
        updateSettingRampStatus();
      }
      broadcastWebState();
    }
  }
}

void processUartRx() {
  while (Serial2.available() > 0) {
    char Ch = (char)Serial2.read();
    if (Ch == '\r') continue;

    if (Ch == '\n') {
      if (UartRxLen > 0) {
        UartRxBuf[UartRxLen] = '\0';
        handleUartLine(UartRxBuf);
        UartRxLen = 0;
      }
    } else if (UartRxLen < sizeof(UartRxBuf) - 1) {
      UartRxBuf[UartRxLen++] = Ch;
    } else {
      UartRxLen = 0;
    }
  }
}

void updateUartLinkStatus() {
  unsigned long Now = millis();
  if (Now - LastUartPingTime >= UART_PING_INTERVAL_MS) {
    LastUartPingTime = Now;
    Serial2.println("PING");

    bool WasConnected = UartConnected;
    UartConnected = HasUartRx && ((Now - LastUartRxTime) <= UART_TIMEOUT_MS);
    if (WasConnected && !UartConnected) {
      ReversingActive = false;
      forceSystemStopOnDisconnect();
      triggerNavNotice("UART LOST", THEME_BTN_RED, 3000UL);
    }
    if (!WasConnected && UartConnected && !RemoteUsbMode) {
      // مزامنة الإعدادات المحفوظة مع ESP التحكم فور اتصال UART2 (مع بقاء RUN=0)
      NavNoticeExpireMs = 0;
      syncAllSettingsToController();
    }
    updateNavBarStatusBanner();
    if (WasConnected != UartConnected) {
      broadcastWebState();
    }
  }

  uint16_t TargetColor = getUartDotColor();
  if (TargetColor != LastDotColor) {
    drawUartStatusDot();
  }
}

void goBack() {
  if (HistoryIndex > 0) {
    HistoryIndex--;
    CurrentPage = PageHistory[HistoryIndex];
    renderCurrentPage();
  }
}

void goForward() {
  if (HistoryIndex < HistoryMaxIndex) {
    HistoryIndex++;
    CurrentPage = PageHistory[HistoryIndex];
    renderCurrentPage();
  }
}

// =========================================================
// 10. رسم شريط التنقل العلوي (Top Nav Bar)
// =========================================================
void drawNavBar(const char* Title) {
  TftDisplay.setSwapBytes(false); // التأكد من عدم عكس الألوان في دوال الرسم

  // خلفية الـ Nav Bar باللون اللبني الساطع
  TftDisplay.fillRect(0, 0, SCREEN_W, NAVBAR_H, THEME_SKY_BLUE);
  TftDisplay.drawFastHLine(0, NAVBAR_H, SCREEN_W, THEME_WHITE);

  // --- 1. زرار Back (<) على أقصى اليسار ---
  bool CanGoBack = (HistoryIndex > 0);
  uint16_t BackBg = CanGoBack ? THEME_BG_DARK : THEME_MUTED_BLUE;
  uint16_t BackFg = CanGoBack ? THEME_WHITE : THEME_SKY_BLUE;

  TftDisplay.fillRoundRect(BACK_BTN_X, BACK_BTN_Y, NAV_BTN_W, NAV_BTN_H, 8, BackBg);
  TftDisplay.drawRoundRect(BACK_BTN_X, BACK_BTN_Y, NAV_BTN_W, NAV_BTN_H, 8, THEME_WHITE);
  int BackCenterX = BACK_BTN_X + (NAV_BTN_W / 2);
  int BackCenterY = BACK_BTN_Y + (NAV_BTN_H / 2);
  TftDisplay.drawLine(BackCenterX + 4, BackCenterY - 7, BackCenterX - 4, BackCenterY, BackFg);
  TftDisplay.drawLine(BackCenterX - 4, BackCenterY, BackCenterX + 4, BackCenterY + 7, BackFg);
  TftDisplay.drawLine(BackCenterX + 5, BackCenterY - 7, BackCenterX - 3, BackCenterY, BackFg);
  TftDisplay.drawLine(BackCenterX - 3, BackCenterY, BackCenterX + 5, BackCenterY + 7, BackFg);

  // --- 2. زرار Forward (>) بجانب Back ---
  bool CanGoFwd = (HistoryIndex < HistoryMaxIndex);
  uint16_t FwdBg = CanGoFwd ? THEME_BG_DARK : THEME_MUTED_BLUE;
  uint16_t FwdFg = CanGoFwd ? THEME_WHITE : THEME_SKY_BLUE;

  TftDisplay.fillRoundRect(FWD_BTN_X, FWD_BTN_Y, NAV_BTN_W, NAV_BTN_H, 8, FwdBg);
  TftDisplay.drawRoundRect(FWD_BTN_X, FWD_BTN_Y, NAV_BTN_W, NAV_BTN_H, 8, THEME_WHITE);
  int FwdCenterX = FWD_BTN_X + (NAV_BTN_W / 2);
  int FwdCenterY = FWD_BTN_Y + (NAV_BTN_H / 2);
  TftDisplay.drawLine(FwdCenterX - 4, FwdCenterY - 7, FwdCenterX + 4, FwdCenterY, FwdFg);
  TftDisplay.drawLine(FwdCenterX + 4, FwdCenterY, FwdCenterX - 4, FwdCenterY + 7, FwdFg);
  TftDisplay.drawLine(FwdCenterX - 5, FwdCenterY - 7, FwdCenterX + 3, FwdCenterY, FwdFg);
  TftDisplay.drawLine(FwdCenterX + 3, FwdCenterY, FwdCenterX - 5, FwdCenterY + 7, FwdFg);

  // --- 3. عنوان الصفحة أو بانر الحالة في المنتصف ---
  if (CurrentPage == PAGE_SURPRISE) {
    TftDisplay.setTextDatum(MC_DATUM);
    TftDisplay.setTextColor(THEME_BG_DARK, THEME_SKY_BLUE);
    TftDisplay.drawString("Surprise", 206, NAVBAR_H / 2 + 1, 4);
  } else {
    CurrentNavTitle = Title;
    LastNavBannerKey[0] = '\0';
    LastBannerWasPill = false;
    updateNavBarStatusBanner();
  }

  // --- 4. أيقونة Home المكبرة والموحدة اللون على اليمين ---
  TftDisplay.fillRoundRect(HOME_BTN_X, HOME_BTN_Y, HOME_BTN_W, HOME_BTN_H, 8, THEME_BG_DARK);
  TftDisplay.drawRoundRect(HOME_BTN_X, HOME_BTN_Y, HOME_BTN_W, HOME_BTN_H, 8, THEME_WHITE);

  // رسم أيقونة منزل موحدة بالكامل باللون الأبيض
  int HomeCenterX = HOME_BTN_X + (HOME_BTN_W / 2);
  int HomeTopY = HOME_BTN_Y + 7;
  // سقف المنزل (مثلث أبيض كامل)
  TftDisplay.fillTriangle(HomeCenterX, HomeTopY, HomeCenterX - 12, HomeTopY + 11, HomeCenterX + 12, HomeTopY + 11, THEME_WHITE);
  // جسم المنزل (مستطيل أبيض كامل)
  TftDisplay.fillRect(HomeCenterX - 8, HomeTopY + 11, 17, 11, THEME_WHITE);
  // باب المنزل بلون الخلفية الداكنة ليعطي شكل الباب بوضوح
  TftDisplay.fillRect(HomeCenterX - 2, HomeTopY + 15, 5, 7, THEME_BG_DARK);

  // --- 5. أيقونة الترس في صفحات الـ Setting ---
  if (CurrentPage == PAGE_3PH_SETTING || CurrentPage == PAGE_1PH_SETTING) {
    int GearBtnX = 372;
    int GearBtnY = 6;
    int GearBtnW = 38;
    int GearBtnH = 34;
    TftDisplay.fillRoundRect(GearBtnX, GearBtnY, GearBtnW, GearBtnH, 8, THEME_BG_DARK);
    TftDisplay.drawRoundRect(GearBtnX, GearBtnY, GearBtnW, GearBtnH, 8, THEME_WHITE);

    int GearCx = GearBtnX + (GearBtnW / 2);
    int GearCy = GearBtnY + (GearBtnH / 2);
    for (int Tooth = 0; Tooth < 8; Tooth++) {
      float Ang = (Tooth * 45.0f * PI) / 180.0f;
      int Tx = GearCx + (int)(10.0f * cosf(Ang));
      int Ty = GearCy + (int)(10.0f * sinf(Ang));
      TftDisplay.fillCircle(Tx, Ty, 2, THEME_WHITE);
    }
    TftDisplay.fillCircle(GearCx, GearCy, 8, THEME_WHITE);
    TftDisplay.fillCircle(GearCx, GearCy, 4, THEME_BG_DARK);
  } else if (CurrentPage == PAGE_SURPRISE) {
    // زرار صغير في الـ NavBar لصفحة Meet the Team
    int TeamBtnX = 300;
    int TeamBtnY = 7;
    int TeamBtnW = 114;
    int TeamBtnH = 32;
    TftDisplay.fillRoundRect(TeamBtnX, TeamBtnY, TeamBtnW, TeamBtnH, 8, THEME_GOLD);
    TftDisplay.drawRoundRect(TeamBtnX, TeamBtnY, TeamBtnW, TeamBtnH, 8, THEME_WHITE);
    TftDisplay.setTextDatum(MC_DATUM);
    TftDisplay.setTextColor(THEME_BG_DARK, THEME_GOLD);
    TftDisplay.drawString("Meet the Team", TeamBtnX + (TeamBtnW / 2), TeamBtnY + (TeamBtnH / 2) + 1, 2);
  }

  // نقطة حالة اتصال الـ UART (أخضر متصل / أحمر غير متصل)
  drawUartStatusDot();
}

// =========================================================
// 11. أبعاد منطقة المحتوى والأزرار الدائرية الثلاثة
// =========================================================
#define CONTENT_X         124
#define CONTENT_Y         54
#define CONTENT_W         346
#define CONTENT_H         258

// أبعاد زرار Show Scope الأخضر أسفل كروت الـ Measure
#define SCOPE_BTN_X       CONTENT_X
#define SCOPE_BTN_Y       274
#define SCOPE_BTN_W       CONTENT_W
#define SCOPE_BTN_H       38
#define SCOPE_BTN_R       10

// أبعاد كروت القياسات الأربعة
#define MEAS_CARD_GAP     10
#define MEAS_CARD_W       ((CONTENT_W - MEAS_CARD_GAP) / 2)       // 168
#define MEAS_CARDS_AREA_H (SCOPE_BTN_Y - CONTENT_Y - 10)          // 210
#define MEAS_CARD_H       ((MEAS_CARDS_AREA_H - MEAS_CARD_GAP) / 2) // 100

void drawSingleCircleButton(int CenterX, int CenterY, int Radius, const char* Line1, const char* Line2, bool IsSelected) {
  uint16_t FillCol   = IsSelected ? THEME_SKY_BLUE : THEME_PANEL_BLUE;
  uint16_t BorderCol = IsSelected ? THEME_WHITE    : THEME_SKY_BLUE;
  uint16_t TextCol   = IsSelected ? THEME_BG_DARK  : THEME_WHITE;

  TftDisplay.fillCircle(CenterX, CenterY, Radius, FillCol);
  TftDisplay.drawCircle(CenterX, CenterY, Radius, BorderCol);
  TftDisplay.drawCircle(CenterX, CenterY, Radius - 1, BorderCol);

  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(TextCol, FillCol);

  if (IsSelected) {
    // تكبير الخط مع الدائرة النشطة ليتناسب مع قطرها
    TftDisplay.setFreeFont(&FreeSansBold9pt7b);
    if (strlen(Line2) == 0) {
      TftDisplay.drawString(Line1, CenterX, CenterY);
    } else {
      TftDisplay.drawString(Line1, CenterX, CenterY - 10);
      TftDisplay.drawString(Line2, CenterX, CenterY + 10);
    }
    TftDisplay.setFreeFont(NULL);
  } else {
    if (strlen(Line2) == 0) {
      TftDisplay.drawString(Line1, CenterX, CenterY + 1, 2);
    } else {
      TftDisplay.drawString(Line1, CenterX, CenterY - 8, 2);
      TftDisplay.drawString(Line2, CenterX, CenterY + 9, 2);
    }
  }
}

void drawModeCircles() {
  // مسح عمود الدوائر بالكامل حتى لا تبقى آثار للدائرة الكبيرة عند تصغيرها
  TftDisplay.fillRect(0, NAVBAR_H + 1, CONTENT_X, SCREEN_H - NAVBAR_H - 1, THEME_BG_DARK);

  drawSingleCircleButton(CIRCLE_X, BTN_MEAS_Y, (CurrentMode == MODE_MEASUREMENTS) ? CIRCLE_R_ACTIVE : CIRCLE_R_INACTIVE, "Measure", "",      (CurrentMode == MODE_MEASUREMENTS));
  drawSingleCircleButton(CIRCLE_X, BTN_3PH_Y,  (CurrentMode == MODE_THREE_PHASE)  ? CIRCLE_R_ACTIVE : CIRCLE_R_INACTIVE, "Three",   "Phase", (CurrentMode == MODE_THREE_PHASE));
  drawSingleCircleButton(CIRCLE_X, BTN_1PH_Y,  (CurrentMode == MODE_SINGLE_PHASE) ? CIRCLE_R_ACTIVE : CIRCLE_R_INACTIVE, "Single",  "Phase", (CurrentMode == MODE_SINGLE_PHASE));
}

// =========================================================
// 12. مربعات القياسات
// =========================================================

// رسم الرمز الرياضي (حرف كبير + Subscript صغير) مسنتراً
void drawMathSymbol(int CenterX, int CenterY, const char* MainChar, const char* SubText, uint16_t TextColor, uint16_t BgColor) {
  int MainW  = TftDisplay.textWidth(MainChar, 4);
  int SubW   = TftDisplay.textWidth(SubText, 2);
  int TotalW = MainW + SubW + 1;
  int StartX = CenterX - (TotalW / 2);

  TftDisplay.setTextColor(TextColor, BgColor);
  TftDisplay.setTextDatum(ML_DATUM);
  TftDisplay.drawString(MainChar, StartX, CenterY, 4);
  TftDisplay.drawString(SubText, StartX + MainW + 1, CenterY + 6, 2);
}

void drawMeasureCard(int CardX, int CardY, int CardW, int CardH, const char* MainChar, const char* SubText, const char* Unit, float Value) {
  // إطار وكارت القياس
  TftDisplay.fillRoundRect(CardX, CardY, CardW, CardH, 10, THEME_PANEL_BLUE);
  TftDisplay.drawRoundRect(CardX, CardY, CardW, CardH, 10, THEME_SKY_BLUE);

  int CenterX = CardX + (CardW / 2);

  // الرمز الرياضي مسنتراً في الهيدر (مثل V و an صغيرة)
  drawMathSymbol(CenterX, CardY + 17, MainChar, SubText, THEME_SKY_BLUE, THEME_PANEL_BLUE);

  // خط فاصل أنيق تحت الهيدر
  TftDisplay.drawFastHLine(CardX + 12, CardY + 34, CardW - 24, THEME_SKY_BLUE);

  // عرض القيمة مسنترة في منتصف الكارت
  char ValueBuffer[16];
  dtostrf(Value, 1, 2, ValueBuffer);

  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_WHITE, THEME_PANEL_BLUE);
  TftDisplay.drawString(ValueBuffer, CenterX, CardY + 58, 4);

  // عرض الوحدة أسفل القيمة مسنترة
  TftDisplay.setTextColor(THEME_CYAN_LIGHT, THEME_PANEL_BLUE);
  TftDisplay.drawString(Unit, CenterX, CardY + 84, 2);
}

void drawDualMeasureCard(int CardX, int CardY, int CardW, int CardH, const char* Title, const char* Label1, float Value1, const char* Label2, float Value2, const char* Unit) {
  TftDisplay.fillRoundRect(CardX, CardY, CardW, CardH, 10, THEME_PANEL_BLUE);
  TftDisplay.drawRoundRect(CardX, CardY, CardW, CardH, 10, THEME_SKY_BLUE);

  int CenterX = CardX + (CardW / 2);

  // عنوان الكارت في الهيدر (I أو P)
  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_SKY_BLUE, THEME_PANEL_BLUE);
  TftDisplay.drawString(Title, CenterX, CardY + 17, 4);

  // خط فاصل تحت الهيدر وخط خفيف بين السطرين
  TftDisplay.drawFastHLine(CardX + 12, CardY + 34, CardW - 24, THEME_SKY_BLUE);
  TftDisplay.drawFastHLine(CardX + 12, CardY + 66, CardW - 24, THEME_MUTED_BLUE);

  const char* Labels[2] = { Label1, Label2 };
  float       Vals[2]   = { Value1, Value2 };
  int         RowYs[2]  = { CardY + 50, CardY + 82 };
  char        ValBuf[16];

  for (int i = 0; i < 2; i++) {
    TftDisplay.setTextDatum(ML_DATUM);
    TftDisplay.setTextColor(THEME_CYAN_LIGHT, THEME_PANEL_BLUE);
    TftDisplay.drawString(Labels[i], CardX + 12, RowYs[i], 2);

    TftDisplay.setTextDatum(MR_DATUM);
    TftDisplay.setTextColor(THEME_CYAN_LIGHT, THEME_PANEL_BLUE);
    TftDisplay.drawString(Unit, CardX + CardW - 10, RowYs[i], 2);

    dtostrf(Vals[i], 1, 2, ValBuf);
    TftDisplay.setTextColor(THEME_WHITE, THEME_PANEL_BLUE);
    TftDisplay.drawString(ValBuf, CardX + CardW - 26, RowYs[i], 4);
  }
}

void drawGreenActionButton(const char* Label) {
  TftDisplay.fillRoundRect(SCOPE_BTN_X, SCOPE_BTN_Y, SCOPE_BTN_W, SCOPE_BTN_H, SCOPE_BTN_R, THEME_BTN_GREEN);
  TftDisplay.drawRoundRect(SCOPE_BTN_X, SCOPE_BTN_Y, SCOPE_BTN_W, SCOPE_BTN_H, SCOPE_BTN_R, THEME_BTN_BORDER);

  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_WHITE, THEME_BTN_GREEN);
  TftDisplay.drawString(Label, SCOPE_BTN_X + (SCOPE_BTN_W / 2), SCOPE_BTN_Y + (SCOPE_BTN_H / 2) + 1, 4);
}

void drawMeasureCards() {
  int Col1X = CONTENT_X;
  int Col2X = CONTENT_X + MEAS_CARD_W + MEAS_CARD_GAP;
  int Row1Y = CONTENT_Y;
  int Row2Y = CONTENT_Y + MEAS_CARD_H + MEAS_CARD_GAP;

  drawMeasureCard(Col1X, Row1Y, MEAS_CARD_W, MEAS_CARD_H, "V", "an", "Volt", VanVolt);
  drawMeasureCard(Col2X, Row1Y, MEAS_CARD_W, MEAS_CARD_H, "V", "ab", "Volt", VabVolt);
  drawDualMeasureCard(Col1X, Row2Y, MEAS_CARD_W, MEAS_CARD_H, "I", "Idc", IdcAmpere, "Iac", VacAmpere, "A");
  drawDualMeasureCard(Col2X, Row2Y, MEAS_CARD_W, MEAS_CARD_H, "P", "Pin", PinWatt,   "Pout", PoutWatt, "W");

  drawGreenActionButton("Oscilloscope");
}

void drawThreePhaseCard(int CardX, int CardY, int CardW, int CardH, const char* Title, bool IsOn) {
  TftDisplay.fillRoundRect(CardX, CardY, CardW, CardH, 10, THEME_PANEL_BLUE);
  TftDisplay.drawRoundRect(CardX, CardY, CardW, CardH, 10, IsOn ? THEME_BTN_GREEN : THEME_SKY_BLUE);

  int CenterX = CardX + (CardW / 2);

  // عنوان الكارت في الهيدر
  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_SKY_BLUE, THEME_PANEL_BLUE);
  TftDisplay.drawString(Title, CenterX, CardY + 17, 4);

  // خط فاصل أنيق تحت الهيدر
  TftDisplay.drawFastHLine(CardX + 12, CardY + 34, CardW - 24, THEME_SKY_BLUE);

  // زرار التوجل ON/OFF على اليسار
  int ToggleW = 84;
  int ToggleH = 26;
  int ToggleX = CardX + 14;
  int ToggleY = CardY + 54;
  uint16_t ToggleBg = IsOn ? THEME_BTN_GREEN : THEME_BG_DARK;
  uint16_t ToggleBorder = IsOn ? THEME_WHITE : THEME_SKY_BLUE;

  TftDisplay.fillRoundRect(ToggleX, ToggleY, ToggleW, ToggleH, 13, ToggleBg);
  TftDisplay.drawRoundRect(ToggleX, ToggleY, ToggleW, ToggleH, 13, ToggleBorder);

  // دائرة المؤشر (Knob) داخل التوجل
  int KnobX = IsOn ? (ToggleX + ToggleW - 13) : (ToggleX + 13);
  TftDisplay.fillCircle(KnobX, ToggleY + (ToggleH / 2), 9, THEME_WHITE);

  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_WHITE, ToggleBg);
  TftDisplay.drawString(IsOn ? "ON" : "OFF", IsOn ? (ToggleX + 30) : (ToggleX + ToggleW - 30), ToggleY + (ToggleH / 2) + 1, 2);

  // السهم الأبيض لفتح الصفحة على اليمين (بنفس المحاذاة الرأسية للتوجل)
  int ArrowY = ToggleY + (ToggleH / 2); // CardY + 67
  int ArrowStartX = CardX + CardW - 34; // CardX + 134
  int ArrowEndX   = CardX + CardW - 12; // CardX + 156
  TftDisplay.fillRect(ArrowStartX, ArrowY - 2, (ArrowEndX - 8) - ArrowStartX, 4, THEME_WHITE);
  TftDisplay.fillTriangle(ArrowEndX - 9, ArrowY - 7, ArrowEndX - 9, ArrowY + 7, ArrowEndX, ArrowY, THEME_WHITE);
}

void drawPhaseBottomButtons(bool IsModeRunning) {
  int Col1X = CONTENT_X;
  int Col2X = CONTENT_X + MEAS_CARD_W + MEAS_CARD_GAP;

  // زرار Open Setting الأخضر (يسار)
  TftDisplay.fillRoundRect(Col1X, SCOPE_BTN_Y, MEAS_CARD_W, SCOPE_BTN_H, SCOPE_BTN_R, THEME_BTN_GREEN);
  TftDisplay.drawRoundRect(Col1X, SCOPE_BTN_Y, MEAS_CARD_W, SCOPE_BTN_H, SCOPE_BTN_R, THEME_BTN_BORDER);
  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_WHITE, THEME_BTN_GREEN);
  TftDisplay.setFreeFont(&FreeSansBold9pt7b);
  TftDisplay.drawString("Open Setting", Col1X + (MEAS_CARD_W / 2), SCOPE_BTN_Y + (SCOPE_BTN_H / 2));

  // زرار Start / Stop System (يمين)
  uint16_t SysBg     = IsModeRunning ? THEME_BTN_RED    : THEME_BTN_GREEN;
  uint16_t SysBorder = IsModeRunning ? THEME_RED_BORDER : THEME_BTN_BORDER;
  const char* SysLabel = IsModeRunning ? "Stop System" : "Start System";

  TftDisplay.fillRoundRect(Col2X, SCOPE_BTN_Y, MEAS_CARD_W, SCOPE_BTN_H, SCOPE_BTN_R, SysBg);
  TftDisplay.drawRoundRect(Col2X, SCOPE_BTN_Y, MEAS_CARD_W, SCOPE_BTN_H, SCOPE_BTN_R, SysBorder);
  TftDisplay.setTextColor(THEME_WHITE, SysBg);
  TftDisplay.drawString(SysLabel, Col2X + (MEAS_CARD_W / 2), SCOPE_BTN_Y + (SCOPE_BTN_H / 2));
  TftDisplay.setFreeFont(NULL);
}

void drawThreePhaseBottomButtons() {
  drawPhaseBottomButtons(Running3Ph);
}

void drawSinglePhaseBottomButtons() {
  drawPhaseBottomButtons(Running1Ph);
}

void drawThreePhaseCards() {
  int Col1X = CONTENT_X;
  int Col2X = CONTENT_X + MEAS_CARD_W + MEAS_CARD_GAP;
  int Row1Y = CONTENT_Y;
  int Row2Y = CONTENT_Y + MEAS_CARD_H + MEAS_CARD_GAP;

  drawThreePhaseCard(Col1X, Row1Y, MEAS_CARD_W, MEAS_CARD_H, "SVM",        (Active3PhMode == MOD_3PH_SVM));
  drawThreePhaseCard(Col2X, Row1Y, MEAS_CARD_W, MEAS_CARD_H, "SPWM",       (Active3PhMode == MOD_3PH_SPWM));
  drawThreePhaseCard(Col1X, Row2Y, MEAS_CARD_W, MEAS_CARD_H, "Square 180", (Active3PhMode == MOD_3PH_SQ180));
  drawThreePhaseCard(Col2X, Row2Y, MEAS_CARD_W, MEAS_CARD_H, "Square 120", (Active3PhMode == MOD_3PH_SQ120));

  drawThreePhaseBottomButtons();
}

void drawSinglePhaseSelectorCard(int CardX, int CardY, int CardW, int CardH) {
  TftDisplay.fillRoundRect(CardX, CardY, CardW, CardH, 10, THEME_PANEL_BLUE);
  TftDisplay.drawRoundRect(CardX, CardY, CardW, CardH, 10, (SinglePhMask != 0) ? THEME_BTN_GREEN : THEME_SKY_BLUE);

  int CenterX = CardX + (CardW / 2);
  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_SKY_BLUE, THEME_PANEL_BLUE);
  TftDisplay.drawString("Phase", CenterX, CardY + 17, 4);
  TftDisplay.drawFastHLine(CardX + 12, CardY + 34, CardW - 24, THEME_SKY_BLUE);

  const char* PhLabels[3] = { "A", "B", "C" };
  int ColStep = CardW / 3; // ~56px
  int BoxSize = 24;
  int BoxY    = CardY + 42;

  for (int Idx = 0; Idx < 3; Idx++) {
    int Cx   = CardX + (ColStep * Idx) + (ColStep / 2);
    int BoxX = Cx - (BoxSize / 2);
    bool Checked = (SinglePhMask & (1 << Idx)) != 0;

    uint16_t BoxBg = Checked ? THEME_BTN_GREEN : THEME_BG_DARK;
    uint16_t BoxBd = Checked ? THEME_WHITE     : THEME_SKY_BLUE;
    TftDisplay.fillRoundRect(BoxX, BoxY, BoxSize, BoxSize, 5, BoxBg);
    TftDisplay.drawRoundRect(BoxX, BoxY, BoxSize, BoxSize, 5, BoxBd);

    if (Checked) {
      // رسم علامة صح بيضاء واضحة داخل المربع
      TftDisplay.drawLine(BoxX + 5, BoxY + 12, BoxX + 10, BoxY + 18, THEME_WHITE);
      TftDisplay.drawLine(BoxX + 5, BoxY + 13, BoxX + 10, BoxY + 19, THEME_WHITE);
      TftDisplay.drawLine(BoxX + 10, BoxY + 18, BoxX + 19, BoxY + 7, THEME_WHITE);
      TftDisplay.drawLine(BoxX + 10, BoxY + 19, BoxX + 19, BoxY + 8, THEME_WHITE);
    }

    TftDisplay.setTextDatum(MC_DATUM);
    TftDisplay.setTextColor(Checked ? THEME_WHITE : THEME_CYAN_LIGHT, THEME_PANEL_BLUE);
    TftDisplay.drawString(PhLabels[Idx], Cx, BoxY + BoxSize + 15, 4);
  }
}

void drawSinglePhaseCards() {
  int Col1X = CONTENT_X;
  int Col2X = CONTENT_X + MEAS_CARD_W + MEAS_CARD_GAP;
  int Row1Y = CONTENT_Y;
  int Row2Y = CONTENT_Y + MEAS_CARD_H + MEAS_CARD_GAP;

  drawThreePhaseCard(Col1X, Row1Y, MEAS_CARD_W, MEAS_CARD_H, "SPWM",     (Active1PhMode == MOD_1PH_SPWM));
  drawThreePhaseCard(Col2X, Row1Y, MEAS_CARD_W, MEAS_CARD_H, "Unipolar", (Active1PhMode == MOD_1PH_UNIPOLAR));
  drawSinglePhaseSelectorCard(Col1X, Row2Y, MEAS_CARD_W, MEAS_CARD_H);
  drawThreePhaseCard(Col2X, Row2Y, MEAS_CARD_W, MEAS_CARD_H, "Square",   (Active1PhMode == MOD_1PH_SQUARE));

  drawSinglePhaseBottomButtons();
}

// دالة لتحديث قيم القياسات فقط بدون إعادة رسم الشاشة (للاستخدام مع الـ Communication لاحقاً)
void updateMeasureValues() {
  if (CurrentPage != PAGE_MAIN || CurrentMode != MODE_MEASUREMENTS) return;

  int Col1X = CONTENT_X;
  int Col2X = CONTENT_X + MEAS_CARD_W + MEAS_CARD_GAP;
  int Row1Y = CONTENT_Y;
  int Row2Y = CONTENT_Y + MEAS_CARD_H + MEAS_CARD_GAP;

  struct MeasureSlot {
    int X;
    int Y;
    float Val;
  };

  MeasureSlot VoltSlots[2] = {
    { Col1X, Row1Y, VanVolt },
    { Col2X, Row1Y, VabVolt }
  };

  char ValueBuffer[16];
  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_WHITE, THEME_PANEL_BLUE);

  for (int Index = 0; Index < 2; Index++) {
    TftDisplay.fillRect(VoltSlots[Index].X + 10, VoltSlots[Index].Y + 42, MEAS_CARD_W - 20, 30, THEME_PANEL_BLUE);
    dtostrf(VoltSlots[Index].Val, 1, 2, ValueBuffer);
    TftDisplay.drawString(ValueBuffer, VoltSlots[Index].X + (MEAS_CARD_W / 2), VoltSlots[Index].Y + 58, 4);
  }

  struct DualSlot {
    int   CardX;
    int   ClearY;
    int   TextY;
    float Val;
  };

  DualSlot DualSlots[4] = {
    { Col1X, Row2Y + 37, Row2Y + 50, IdcAmpere },
    { Col1X, Row2Y + 69, Row2Y + 82, VacAmpere },
    { Col2X, Row2Y + 37, Row2Y + 50, PinWatt   },
    { Col2X, Row2Y + 69, Row2Y + 82, PoutWatt  }
  };

  TftDisplay.setTextDatum(MR_DATUM);
  for (int Index = 0; Index < 4; Index++) {
    TftDisplay.fillRect(DualSlots[Index].CardX + 46, DualSlots[Index].ClearY, 98, 26, THEME_PANEL_BLUE);
    dtostrf(DualSlots[Index].Val, 1, 2, ValueBuffer);
    TftDisplay.drawString(ValueBuffer, DualSlots[Index].CardX + MEAS_CARD_W - 26, DualSlots[Index].TextY, 4);
  }
}

void drawPlaceholderPanel(const char* Title) {
  TftDisplay.fillRoundRect(CONTENT_X, CONTENT_Y, CONTENT_W, CONTENT_H, 12, THEME_PANEL_BLUE);
  TftDisplay.drawRoundRect(CONTENT_X, CONTENT_Y, CONTENT_W, CONTENT_H, 12, THEME_SKY_BLUE);

  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_SKY_BLUE, THEME_PANEL_BLUE);
  TftDisplay.drawString(Title, CONTENT_X + (CONTENT_W / 2), CONTENT_Y + (CONTENT_H / 2) - 16, 4);

  TftDisplay.setTextColor(THEME_CYAN_LIGHT, THEME_PANEL_BLUE);
  TftDisplay.drawString("Ready to configure", CONTENT_X + (CONTENT_W / 2), CONTENT_Y + (CONTENT_H / 2) + 20, 2);
}

void drawActiveModeContent() {
  // مسح منطقة المحتوى اليمنى فقط لتجنب أي وميض في الـ NavBar
  TftDisplay.fillRect(CONTENT_X, NAVBAR_H + 1, SCREEN_W - CONTENT_X, SCREEN_H - NAVBAR_H - 1, THEME_BG_DARK);

  switch (CurrentMode) {
    case MODE_MEASUREMENTS:
      drawMeasureCards();
      break;
    case MODE_THREE_PHASE:
      drawThreePhaseCards();
      break;
    case MODE_SINGLE_PHASE:
      drawSinglePhaseCards();
      break;
    case MODE_NONE:
    default:
      break;
  }
}

// =========================================================
// 13. شاشة البداية (صورة شمال + جملة عربي يمين + زرار Join)
// =========================================================
void showWelcomeScreen() {
  TftDisplay.fillScreen(THEME_BG_DARK);
  TftDisplay.setSwapBytes(true); // مطلوب لعرض الصور المحولة بصيغة RGB565

  int ImgX = 10;
  int ImgY = 10;
  int FrameW = 310;
  int FrameH = 300;

  TftDisplay.drawRoundRect(ImgX - 2, ImgY - 2, FrameW + 4, FrameH + 4, 8, THEME_SKY_BLUE);
  pushCompressedImage(ImgX, ImgY, Ga3fr_width, Ga3fr_height, Ga3fr_z, Ga3fr_z_len);

  TftDisplay.drawFastVLine(326, 15, 290, THEME_PANEL_BLUE);

  pushCompressedImage(TITLE_IMG_X, TITLE_IMG_Y, arabic_title_width, arabic_title_height, arabic_title_z, arabic_title_z_len);

  TftDisplay.setSwapBytes(false); // إعادة الوضع الطبيعي للرسم والنصوص

  // زرار Surprise الذهبي فوق JOIN
  TftDisplay.fillRoundRect(SURPRISE_BTN_X, SURPRISE_BTN_Y, SURPRISE_BTN_W, SURPRISE_BTN_H, SURPRISE_BTN_R, THEME_GOLD);
  TftDisplay.drawRoundRect(SURPRISE_BTN_X, SURPRISE_BTN_Y, SURPRISE_BTN_W, SURPRISE_BTN_H, SURPRISE_BTN_R, THEME_GOLD_BD);
  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_BG_DARK, THEME_GOLD);
  TftDisplay.setFreeFont(&FreeSansBold9pt7b);
  TftDisplay.drawString("Surprise", SURPRISE_BTN_X + (SURPRISE_BTN_W / 2), SURPRISE_BTN_Y + (SURPRISE_BTN_H / 2));
  TftDisplay.setFreeFont(NULL);

  TftDisplay.fillRoundRect(JOIN_BTN_X, JOIN_BTN_Y, JOIN_BTN_W, JOIN_BTN_H, JOIN_BTN_R, THEME_BTN_GREEN);
  TftDisplay.drawRoundRect(JOIN_BTN_X, JOIN_BTN_Y, JOIN_BTN_W, JOIN_BTN_H, JOIN_BTN_R, THEME_BTN_BORDER);

  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_WHITE, THEME_BTN_GREEN);
  TftDisplay.drawString("JOIN", JOIN_BTN_X + (JOIN_BTN_W / 2), JOIN_BTN_Y + (JOIN_BTN_H / 2) + 2, 4);
}

// =========================================================
// 14. الصفحة الرئيسية (Nav Bar + 3 أزرار دائرية يسار + محتوى المود يمين)
// =========================================================
void drawMainUI() {
  TftDisplay.fillScreen(THEME_BG_DARK);

  // 1. رسم الـ Nav Bar العلوي
  drawNavBar("Ga3fr El3omda");

  // 2. رسم الأزرار الدائرية الثلاثة على أقصى اليسار
  drawModeCircles();

  // 3. رسم السهم ومحتوى المود المختار (إن وجد)
  drawActiveModeContent();
}

// =========================================================
// 15. الصفحات الفرعية المؤقتة وموجه رسم الصفحات
// =========================================================
void drawScopePage() {
  TftDisplay.fillScreen(THEME_BG_DARK);
  drawNavBar("Oscilloscope");

  bool IsAnyRunning = (Running3Ph || Running1Ph);
  bool Is1Ph        = Running1Ph;

  // --- 1. صندوق رسم الموجة المتوقعة (يسار) ---
  const int PlotX = 10;
  const int PlotY = 54;
  const int PlotW = 314;
  const int PlotH = 256;

  TftDisplay.fillRoundRect(PlotX, PlotY, PlotW, PlotH, 10, THEME_PANEL_BLUE);
  TftDisplay.drawRoundRect(PlotX, PlotY, PlotW, PlotH, 10, THEME_SKY_BLUE);

  TftDisplay.setTextDatum(TL_DATUM);
  TftDisplay.setTextColor(THEME_CYAN_LIGHT, THEME_PANEL_BLUE);
  TftDisplay.drawString(IsAnyRunning ? (Is1Ph ? "Expected 1-Ph Output" : "Expected 3-Ph Output") : "Oscilloscope Output",
                        PlotX + 10, PlotY + 6, 2);

  // حالة التشغيل RUN / STOP أعلى يمين الرسم
  uint16_t RunBg = IsAnyRunning ? THEME_BTN_GREEN : THEME_BTN_RED;
  TftDisplay.fillRoundRect(PlotX + PlotW - 58, PlotY + 5, 50, 18, 5, RunBg);
  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_WHITE, RunBg);
  TftDisplay.drawString(IsAnyRunning ? "RUN" : "STOP", PlotX + PlotW - 33, PlotY + 14, 2);

  int InnerX = PlotX + 10;
  int InnerW = PlotW - 20;
  int MidY   = PlotY + (PlotH / 2) + 8;
  int AmpMax = (PlotH / 2) - 28;

  TftDisplay.drawFastHLine(InnerX, MidY, InnerW, THEME_MUTED_BLUE);
  TftDisplay.drawFastHLine(InnerX, MidY - AmpMax, InnerW, THEME_BG_DARK);
  TftDisplay.drawFastHLine(InnerX, MidY + AmpMax, InnerW, THEME_BG_DARK);
  for (int Step = 1; Step < 6; Step++) {
    int Gx = InnerX + (InnerW * Step) / 6;
    TftDisplay.drawFastVLine(Gx, PlotY + 26, PlotH - 34, THEME_BG_DARK);
  }

  int ActiveCfgIdx = Is1Ph ? ((Active1PhMode >= 1 && Active1PhMode <= 3) ? (Active1PhMode + 3) : 4)
                           : ((Active3PhMode >= 1 && Active3PhMode <= 4) ? (Active3PhMode - 1) : 1);
  ThreePhaseConfig& Cfg = getModConfig(ActiveCfgIdx);

  if (!IsAnyRunning) {
    TftDisplay.setTextDatum(MC_DATUM);
    TftDisplay.setTextColor(THEME_CYAN_LIGHT, THEME_PANEL_BLUE);
    TftDisplay.drawString("Start System to display", PlotX + (PlotW / 2), MidY - 14, 4);
  } else {
    float ModRatio = Cfg.ModIndex / 100.0f;
    int CarrierCycles = map(Cfg.SwitchFreqHz, 100, 60000, 8, 36);
    CarrierCycles = constrain(CarrierCycles, 8, 36);

    if (Is1Ph) {
      int PrevY = MidY;
      for (int Px = 0; Px < InnerW; Px++) {
        float PhaseRad = (2.0f * PI * Px) / (float)InnerW;
        float NormOut  = 0.0f;
        float RefWave  = ModRatio * sinf(PhaseRad);

        if (Active1PhMode == MOD_1PH_UNIPOLAR) {
          float TriPos = fmodf((CarrierCycles * Px) / (float)InnerW, 1.0f);
          float Tri    = (TriPos < 0.5f) ? (TriPos * 2.0f) : ((1.0f - TriPos) * 2.0f);
          if (ModRatio >= 0.02f) {
            NormOut = (RefWave >= 0.0f) ? ((RefWave >= Tri) ? 0.90f : 0.0f) : ((-RefWave >= Tri) ? -0.90f : 0.0f);
          }
        } else if (Active1PhMode == MOD_1PH_SQUARE) {
          float Env = (sinf(PhaseRad) >= 0.0f) ? 0.85f : -0.85f;
          if (SquareChopEnabled) {
            float CarrierPhase = fmodf((CarrierCycles * Px) / (float)InnerW, 1.0f);
            NormOut = (ModRatio < 0.02f) ? 0.0f : ((CarrierPhase < ModRatio) ? Env : 0.0f);
          } else {
            NormOut = Env;
          }
        } else {
          float Tri = 2.0f * fabsf(2.0f * fmodf((CarrierCycles * Px) / (float)InnerW, 1.0f) - 1.0f) - 1.0f;
          NormOut = (ModRatio < 0.02f) ? 0.0f : ((RefWave >= Tri) ? 0.90f : -0.90f);
        }

        int CurX = InnerX + Px;
        int CurY = MidY - (int)(NormOut * AmpMax);
        if (Px > 0) {
          if (CurY != PrevY) TftDisplay.drawFastVLine(CurX, min(PrevY, CurY), abs(CurY - PrevY) + 1, THEME_SKY_BLUE);
          else               TftDisplay.drawPixel(CurX, CurY, THEME_SKY_BLUE);
          if (Active1PhMode != MOD_1PH_SQUARE) {
            TftDisplay.drawPixel(CurX, MidY - (int)(RefWave * AmpMax * 0.85f), THEME_BTN_GREEN);
          }
        }
        PrevY = CurY;
      }
    } else {
      // 3-Phase: رسم PWM للفازة A + موجات المرجع للـ 3 فازات حسب الاتجاه
      float ShiftB = (PhaseDirection == 1) ? (-2.0f * PI / 3.0f) : (2.0f * PI / 3.0f);
      float ShiftC = -ShiftB;
      int PrevY = MidY;
      int PrevYa = MidY, PrevYb = MidY, PrevYc = MidY;

      for (int Px = 0; Px < InnerW; Px++) {
        float PhaseRad = (2.0f * PI * Px) / (float)InnerW;
        float NormOut  = 0.0f;

        if (Active3PhMode == MOD_3PH_SVM) {
          float Ref = constrain(ModRatio * (sinf(PhaseRad) + (1.0f / 6.0f) * sinf(3.0f * PhaseRad)) * 1.15f, -1.0f, 1.0f);
          float Tri = 2.0f * fabsf(2.0f * fmodf((CarrierCycles * Px) / (float)InnerW, 1.0f) - 1.0f) - 1.0f;
          float Step = (fabsf(Ref) > fabsf(Tri)) ? ((Ref >= 0) ? 0.85f : -0.85f) : ((Ref >= 0) ? 0.35f : -0.35f);
          NormOut = (ModRatio < 0.02f) ? 0.0f : Step;
        } else if (Active3PhMode == MOD_3PH_SQ180) {
          float Deg = (360.0f * Px) / (float)InnerW;
          float Env = (Deg < 60.0f) ? 0.45f : ((Deg < 120.0f) ? 0.90f : ((Deg < 180.0f) ? 0.45f : ((Deg < 240.0f) ? -0.45f : ((Deg < 300.0f) ? -0.90f : -0.45f))));
          if (SquareChopEnabled) {
            float CarrierPhase = fmodf((CarrierCycles * Px) / (float)InnerW, 1.0f);
            NormOut = (ModRatio < 0.02f) ? 0.0f : ((CarrierPhase < ModRatio) ? Env : 0.0f);
          } else {
            NormOut = Env;
          }
        } else if (Active3PhMode == MOD_3PH_SQ120) {
          float Deg = (360.0f * Px) / (float)InnerW;
          float Env = (Deg < 120.0f) ? 0.85f : ((Deg < 180.0f) ? 0.0f : ((Deg < 300.0f) ? -0.85f : 0.0f));
          if (SquareChopEnabled) {
            float CarrierPhase = fmodf((CarrierCycles * Px) / (float)InnerW, 1.0f);
            NormOut = (ModRatio < 0.02f || Env == 0.0f) ? 0.0f : ((CarrierPhase < ModRatio) ? Env : 0.0f);
          } else {
            NormOut = Env;
          }
        } else {
          float Ref = ModRatio * sinf(PhaseRad);
          float Tri = 2.0f * fabsf(2.0f * fmodf((CarrierCycles * Px) / (float)InnerW, 1.0f) - 1.0f) - 1.0f;
          NormOut = (ModRatio < 0.02f) ? 0.0f : ((Ref >= Tri) ? 0.90f : -0.90f);
        }

        int CurX  = InnerX + Px;
        int CurY  = MidY - (int)(NormOut * AmpMax);
        int CurYa = MidY - (int)(ModRatio * sinf(PhaseRad) * AmpMax * 0.85f);
        int CurYb = MidY - (int)(ModRatio * sinf(PhaseRad + ShiftB) * AmpMax * 0.85f);
        int CurYc = MidY - (int)(ModRatio * sinf(PhaseRad + ShiftC) * AmpMax * 0.85f);

        if (Px > 0) {
          if (CurY != PrevY) TftDisplay.drawFastVLine(CurX, min(PrevY, CurY), abs(CurY - PrevY) + 1, THEME_MUTED_BLUE);
          else               TftDisplay.drawPixel(CurX, CurY, THEME_MUTED_BLUE);
          TftDisplay.drawLine(CurX - 1, PrevYa, CurX, CurYa, THEME_SKY_BLUE);
          TftDisplay.drawLine(CurX - 1, PrevYb, CurX, CurYb, THEME_BTN_GREEN);
          TftDisplay.drawLine(CurX - 1, PrevYc, CurX, CurYc, THEME_CYAN_LIGHT);
        }
        PrevY = CurY; PrevYa = CurYa; PrevYb = CurYb; PrevYc = CurYc;
      }
    }
  }

  // --- 2. لوحة البيانات على اليمين ---
  const int InfoX = 332;
  const int InfoW = 138;
  const int InfoY = 54;
  const int InfoH = 166;

  TftDisplay.fillRoundRect(InfoX, InfoY, InfoW, InfoH, 10, THEME_PANEL_BLUE);
  TftDisplay.drawRoundRect(InfoX, InfoY, InfoW, InfoH, 10, THEME_SKY_BLUE);

  const char* TypeStr = "---";
  const char* ModeStr = "---";
  const char* SeqStr  = "---";
  char FswStr[16]  = "0 Hz";
  char MaStr[12]   = "0%";
  char FoutStr[12] = "0 Hz";

  if (IsAnyRunning) {
    TypeStr = Is1Ph ? "1-Ph" : "3-Ph";
    if (Is1Ph) {
      const char* M1[4] = { "None", "SPWM", "Unipol", "Square" };
      ModeStr = M1[constrain((int)Active1PhMode, 0, 3)];
      SeqStr  = ((((SinglePhMask & 1)?1:0)+((SinglePhMask & 2)?1:0)+((SinglePhMask & 4)?1:0)) >= 2) ? "H-Brdg" : "Half";
    } else {
      const char* M3[5] = { "None", "SVM", "SPWM", "SQ180", "SQ120" };
      ModeStr = M3[constrain((int)Active3PhMode, 0, 4)];
      SeqStr  = (PhaseDirection == 1) ? "A-B-C" : "A-C-B";
    }
    bool IsPureSqNow = (!SquareChopEnabled) &&
                       ((Is1Ph && Active1PhMode == MOD_1PH_SQUARE) ||
                        (!Is1Ph && (Active3PhMode == MOD_3PH_SQ180 || Active3PhMode == MOD_3PH_SQ120)));
    if (IsPureSqNow) {
      snprintf(FswStr, sizeof(FswStr), "PURE");
      snprintf(MaStr, sizeof(MaStr), "100%%");
    } else {
      if (Cfg.SwitchFreqHz >= 1000) snprintf(FswStr, sizeof(FswStr), "%.1fkHz", Cfg.SwitchFreqHz / 1000.0f);
      else                          snprintf(FswStr, sizeof(FswStr), "%ldHz", Cfg.SwitchFreqHz);
      snprintf(MaStr, sizeof(MaStr), "%d%%", Cfg.ModIndex);
    }
    snprintf(FoutStr, sizeof(FoutStr), "%dHz", OutputFreqHz);
  }

  struct RowItem { const char* K; const char* V; };
  RowItem Rows[6] = {
    { "Type", TypeStr },
    { "Mode", ModeStr },
    { "ma",   MaStr },
    { "Fsw",  FswStr },
    { "Fout", FoutStr },
    { (IsAnyRunning && Is1Ph) ? "Topo" : "Seq", SeqStr }
  };

  for (int i = 0; i < 6; i++) {
    int Ry = InfoY + 10 + (i * 25);
    TftDisplay.setTextDatum(TL_DATUM);
    TftDisplay.setTextColor(THEME_CYAN_LIGHT, THEME_PANEL_BLUE);
    TftDisplay.drawString(Rows[i].K, InfoX + 8, Ry, 2);
    TftDisplay.setTextDatum(TR_DATUM);
    TftDisplay.setTextColor(THEME_WHITE, THEME_PANEL_BLUE);
    TftDisplay.drawString(Rows[i].V, InfoX + InfoW - 8, Ry, 2);
  }

  // --- 3. كارت حالة الفازات (A B C) مع دائرة خضراء/حمراء فوق كل فازة ---
  const int PhBoxY = 228;
  const int PhBoxH = 82;
  TftDisplay.fillRoundRect(InfoX, PhBoxY, InfoW, PhBoxH, 10, THEME_PANEL_BLUE);
  TftDisplay.drawRoundRect(InfoX, PhBoxY, InfoW, PhBoxH, 10, THEME_SKY_BLUE);

  TftDisplay.setTextDatum(TC_DATUM);
  TftDisplay.setTextColor(THEME_CYAN_LIGHT, THEME_PANEL_BLUE);
  TftDisplay.drawString("Phases", InfoX + (InfoW / 2), PhBoxY + 6, 2);

  const char* PhNames[3] = { "A", "B", "C" };
  int ColStep = InfoW / 3;
  for (int i = 0; i < 3; i++) {
    int Cx = InfoX + (ColStep * i) + (ColStep / 2);
    bool PhActive = IsAnyRunning && (Is1Ph ? ((SinglePhMask & (1 << i)) != 0) : true);
    uint16_t DotCol = PhActive ? THEME_BTN_GREEN : THEME_BTN_RED;
    TftDisplay.fillCircle(Cx, PhBoxY + 38, 10, DotCol);
    TftDisplay.drawCircle(Cx, PhBoxY + 38, 10, THEME_WHITE);

    TftDisplay.setTextDatum(MC_DATUM);
    TftDisplay.setTextColor(PhActive ? THEME_WHITE : THEME_CYAN_LIGHT, THEME_PANEL_BLUE);
    TftDisplay.drawString(PhNames[i], Cx, PhBoxY + 64, 4);
  }
}

void drawSurprisePage() {
  TftDisplay.fillScreen(THEME_BG_DARK);
  drawNavBar("Surprise");

  // نص Mohanad The King بالذهبي فوق الصورة
  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_GOLD, THEME_BG_DARK);
  TftDisplay.setFreeFont(&FreeSansBold12pt7b);
  TftDisplay.drawString("Mohanad The King", SCREEN_W / 2, 68);
  TftDisplay.setFreeFont(NULL);

  // إطار وصورة Mohanad The King (300 x 216)
  int ImgX = 90;
  int ImgY = 92;
  int ImgW = mohanad_width;
  int ImgH = mohanad_height;
  TftDisplay.drawRoundRect(ImgX - 2, ImgY - 2, ImgW + 4, ImgH + 4, 8, THEME_GOLD);
  TftDisplay.setSwapBytes(true);
  pushCompressedImage(ImgX, ImgY, mohanad_width, mohanad_height, mohanad_img_z, mohanad_img_z_len);
  TftDisplay.setSwapBytes(false);
}

void drawTeamNamesStrip() {
  const char* TeamPairs[4] = {
    "Yahia Hagag  -  Yousif Ahmed",
    "Norhan Hazem  -  Nada Elhenawy",
    "Yousif Waly  -  Yousif Elshyal",
    "Yasser Elbahrawy  -  Shrief Elkholy"
  };

  const int StripX = 16;
  const int StripY = 262;
  const int StripW = 448;
  const int StripH = 48;

  TftDisplay.fillRoundRect(StripX, StripY, StripW, StripH, 12, THEME_PANEL_BLUE);
  TftDisplay.drawRoundRect(StripX, StripY, StripW, StripH, 12, THEME_GOLD);
  TftDisplay.drawRoundRect(StripX + 1, StripY + 1, StripW - 2, StripH - 2, 11, THEME_SKY_BLUE);

  // نقاط صغيرة للمؤشر على الجانبين
  TftDisplay.fillCircle(StripX + 18, StripY + (StripH / 2), 4, THEME_GOLD);
  TftDisplay.fillCircle(StripX + StripW - 18, StripY + (StripH / 2), 4, THEME_GOLD);

  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_WHITE, THEME_PANEL_BLUE);
  TftDisplay.setFreeFont(&FreeSansBold9pt7b);
  TftDisplay.drawString(TeamPairs[TeamPairIdx % 4], SCREEN_W / 2, StripY + (StripH / 2));
  TftDisplay.setFreeFont(NULL);
}

void drawMeetTeamPage() {
  TftDisplay.fillScreen(THEME_BG_DARK);
  drawNavBar("Meet the Team");

  // إطار وصورة التيم (350 x 196)
  int ImgX = 65;
  int ImgY = 56;
  int ImgW = team_width;
  int ImgH = team_height;
  TftDisplay.drawRoundRect(ImgX - 2, ImgY - 2, ImgW + 4, ImgH + 4, 8, THEME_GOLD);
  TftDisplay.setSwapBytes(true);
  pushCompressedImage(ImgX, ImgY, team_width, team_height, team_img_z, team_img_z_len);
  TftDisplay.setSwapBytes(false);

  TeamPairIdx      = 0;
  LastTeamRotateMs = millis();
  drawTeamNamesStrip();
}

void drawPlaceholderPage(const char* NavTitle, const char* PanelTitle, const char* SubTitle) {
  TftDisplay.fillScreen(THEME_BG_DARK);
  drawNavBar(NavTitle);

  int PanelX = 20;
  int PanelY = NAVBAR_H + 16;
  int PanelW = SCREEN_W - 40;
  int PanelH = SCREEN_H - PanelY - 16;

  TftDisplay.fillRoundRect(PanelX, PanelY, PanelW, PanelH, 12, THEME_PANEL_BLUE);
  TftDisplay.drawRoundRect(PanelX, PanelY, PanelW, PanelH, 12, THEME_SKY_BLUE);

  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_SKY_BLUE, THEME_PANEL_BLUE);
  TftDisplay.drawString(PanelTitle, SCREEN_W / 2, PanelY + (PanelH / 2) - 16, 4);

  TftDisplay.setTextColor(THEME_CYAN_LIGHT, THEME_PANEL_BLUE);
  TftDisplay.drawString(SubTitle, SCREEN_W / 2, PanelY + (PanelH / 2) + 20, 2);
}

// =========================================================
// 15B. صفحات المودات الأربعة (رسم الموجة + السلايدرز)
// =========================================================
#define MOD_PLOT_X       14
#define MOD_PLOT_Y       54
#define MOD_PLOT_W       452
#define MOD_PLOT_H       184

#define MOD_SLIDER_Y     246
#define MOD_SLIDER_H     68
#define MOD_SLIDER_W     220
#define MOD_SLIDER1_X    14
#define MOD_SLIDER2_X    246
#define MOD_TRACK_PAD    14
#define MOD_TRACK_Y      (MOD_SLIDER_Y + 44)
#define MOD_TRACK_W      (MOD_SLIDER_W - (MOD_TRACK_PAD * 2)) // 192

int getModPageIndex(PageID Page) {
  switch (Page) {
    case PAGE_3PH_SVM:      return 0;
    case PAGE_3PH_SPWM:     return 1;
    case PAGE_3PH_SQ180:    return 2;
    case PAGE_3PH_SQ120:    return 3;
    case PAGE_1PH_SPWM:     return 4;
    case PAGE_1PH_UNIPOLAR: return 5;
    case PAGE_1PH_SQUARE:   return 6;
    default:                return -1;
  }
}

ThreePhaseConfig& getModConfig(int ModeIdx) {
  if (ModeIdx >= 4 && ModeIdx <= 6) {
    return SinglePhConfigs[ModeIdx - 4];
  }
  return ThreePhConfigs[constrain(ModeIdx, 0, 3)];
}

void drawModWaveform(int ModeIdx) {
  TftDisplay.fillRoundRect(MOD_PLOT_X, MOD_PLOT_Y, MOD_PLOT_W, MOD_PLOT_H, 10, THEME_PANEL_BLUE);
  TftDisplay.drawRoundRect(MOD_PLOT_X, MOD_PLOT_Y, MOD_PLOT_W, MOD_PLOT_H, 10, THEME_SKY_BLUE);

  int InnerX = MOD_PLOT_X + 12;
  int InnerW = MOD_PLOT_W - 24;
  int MidY   = MOD_PLOT_Y + (MOD_PLOT_H / 2) + 6;
  int AmpMax = (MOD_PLOT_H / 2) - 24; // ~68px

  // شبكة مرجعية خفيفة
  TftDisplay.drawFastHLine(InnerX, MidY, InnerW, THEME_MUTED_BLUE);
  TftDisplay.drawFastHLine(InnerX, MidY - AmpMax, InnerW, THEME_BG_DARK);
  TftDisplay.drawFastHLine(InnerX, MidY + AmpMax, InnerW, THEME_BG_DARK);
  for (int DegStep = 1; DegStep < 6; DegStep++) {
    int GridX = InnerX + (InnerW * DegStep) / 6;
    TftDisplay.drawFastVLine(GridX, MOD_PLOT_Y + 24, MOD_PLOT_H - 34, THEME_BG_DARK);
  }

  TftDisplay.setTextDatum(TL_DATUM);
  TftDisplay.setTextColor(THEME_CYAN_LIGHT, THEME_PANEL_BLUE);
  TftDisplay.drawString("Expected Phase Output (Van)", MOD_PLOT_X + 12, MOD_PLOT_Y + 6, 2);

  // زرار تفعيل/إلغاء تأثير Mod و Fsw في صفحات الـ Square فقط
  if (ModeIdx == 2 || ModeIdx == 3 || ModeIdx == 6) {
    uint16_t BtnBg = SquareChopEnabled ? THEME_BTN_GREEN : THEME_MUTED_BLUE;
    uint16_t BtnBd = SquareChopEnabled ? THEME_BTN_BORDER : THEME_SKY_BLUE;
    const char* BtnTxt = SquareChopEnabled ? "PWM: ON" : "PWM: OFF";
    TftDisplay.fillRoundRect(350, 58, 108, 22, 8, BtnBg);
    TftDisplay.drawRoundRect(350, 58, 108, 22, 8, BtnBd);
    TftDisplay.setTextDatum(MC_DATUM);
    TftDisplay.setTextColor(THEME_WHITE, BtnBg);
    TftDisplay.drawString(BtnTxt, 350 + 54, 58 + 11, 2);
  }

  ThreePhaseConfig& Cfg = getModConfig(ModeIdx);
  float ModRatio = Cfg.ModIndex / 100.0f;
  // كثافة النبضات المرسومة تتغير بصرياً مع تردد التبديل (100Hz .. 60kHz)
  int CarrierCycles = map(Cfg.SwitchFreqHz, 100, 60000, 8, 42);
  CarrierCycles = constrain(CarrierCycles, 8, 42);

  int PrevX = InnerX;
  int PrevY = MidY;

  for (int Px = 0; Px < InnerW; Px++) {
    float PhaseRad = (2.0f * PI * Px) / (float)InnerW;
    float NormOut  = 0.0f;
    float RefWave  = 0.0f;

    if (ModeIdx == 0) {
      // SVM: حقن التوافقية الثالثة + موجة PWM ثلاثية المستويات للـ Phase (±1/3, ±2/3)
      float Ref = ModRatio * (sinf(PhaseRad) + (1.0f / 6.0f) * sinf(3.0f * PhaseRad)) * 1.15f;
      Ref = constrain(Ref, -1.0f, 1.0f);
      RefWave = Ref;
      float Tri = 2.0f * fabsf(2.0f * fmodf((CarrierCycles * Px) / (float)InnerW, 1.0f) - 1.0f) - 1.0f;
      float Step = (fabsf(Ref) > fabsf(Tri)) ? ((Ref >= 0) ? 0.85f : -0.85f) : ((Ref >= 0) ? 0.35f : -0.35f);
      NormOut = (ModRatio < 0.02f) ? 0.0f : Step;
    } else if (ModeIdx == 1 || ModeIdx == 4) {
      // SPWM: مقارنة الجيب مع المثلث
      float Ref = ModRatio * sinf(PhaseRad);
      RefWave = Ref;
      float Tri = 2.0f * fabsf(2.0f * fmodf((CarrierCycles * Px) / (float)InnerW, 1.0f) - 1.0f) - 1.0f;
      NormOut = (ModRatio < 0.02f) ? 0.0f : ((Ref >= Tri) ? 0.90f : -0.90f);
    } else if (ModeIdx == 5) {
      // 1Ph Unipolar SPWM: موجة ثلاثية المستويات (+Vdc, 0, -Vdc)
      float Ref = ModRatio * sinf(PhaseRad);
      RefWave = Ref;
      float TriPos = fmodf((CarrierCycles * Px) / (float)InnerW, 1.0f);
      float Tri    = (TriPos < 0.5f) ? (TriPos * 2.0f) : ((1.0f - TriPos) * 2.0f);
      if (ModRatio < 0.02f) {
        NormOut = 0.0f;
      } else if (Ref >= 0.0f) {
        NormOut = (Ref >= Tri) ? 0.90f : 0.0f;
      } else {
        NormOut = (-Ref >= Tri) ? -0.90f : 0.0f;
      }
    } else if (ModeIdx == 6) {
      // 1Ph Square: Pure أو مقطعة بالـ PWM حسب SquareChopEnabled
      float Env = (sinf(PhaseRad) >= 0.0f) ? 0.85f : -0.85f;
      if (SquareChopEnabled) {
        float CarrierPhase = fmodf((CarrierCycles * Px) / (float)InnerW, 1.0f);
        NormOut = (ModRatio < 0.02f) ? 0.0f : ((CarrierPhase < ModRatio) ? Env : 0.0f);
      } else {
        NormOut = Env;
      }
    } else if (ModeIdx == 2) {
      // Square 180: Pure أو مقطعة بالـ PWM حسب SquareChopEnabled
      float Deg = (360.0f * Px) / (float)InnerW;
      float Env = 0.0f;
      if      (Deg < 60.0f)  Env =  0.45f;
      else if (Deg < 120.0f) Env =  0.90f;
      else if (Deg < 180.0f) Env =  0.45f;
      else if (Deg < 240.0f) Env = -0.45f;
      else if (Deg < 300.0f) Env = -0.90f;
      else                   Env = -0.45f;
      if (SquareChopEnabled) {
        float CarrierPhase = fmodf((CarrierCycles * Px) / (float)InnerW, 1.0f);
        NormOut = (ModRatio < 0.02f) ? 0.0f : ((CarrierPhase < ModRatio) ? Env : 0.0f);
      } else {
        NormOut = Env;
      }
    } else {
      // Square 120: توصيل 120 درجة مع فترة صفرية 60 درجة (Pure أو مقطعة بالـ PWM)
      float Deg = (360.0f * Px) / (float)InnerW;
      float Env = 0.0f;
      if      (Deg < 120.0f) Env =  0.85f;
      else if (Deg < 180.0f) Env =  0.0f;
      else if (Deg < 300.0f) Env = -0.85f;
      else                   Env =  0.0f;
      if (SquareChopEnabled) {
        float CarrierPhase = fmodf((CarrierCycles * Px) / (float)InnerW, 1.0f);
        NormOut = (ModRatio < 0.02f || Env == 0.0f) ? 0.0f : ((CarrierPhase < ModRatio) ? Env : 0.0f);
      } else {
        NormOut = Env;
      }
    }

    int CurX = InnerX + Px;
    int CurY = MidY - (int)(NormOut * AmpMax);

    if (Px > 0) {
      if (CurY != PrevY) {
        TftDisplay.drawFastVLine(CurX, min(PrevY, CurY), abs(CurY - PrevY) + 1, THEME_SKY_BLUE);
      } else {
        TftDisplay.drawPixel(CurX, CurY, THEME_SKY_BLUE);
      }
      if (ModeIdx == 0 || ModeIdx == 1 || ModeIdx == 4 || ModeIdx == 5) {
        int RefY = MidY - (int)(RefWave * AmpMax * 0.85f);
        TftDisplay.drawPixel(CurX, RefY, THEME_BTN_GREEN);
      }
    }
    PrevX = CurX;
    PrevY = CurY;
  }
}

void drawSingleSliderBox(int BoxX, const char* Title, const char* ValueText, float Ratio, bool Enabled = true) {
  uint16_t BorderCol = Enabled ? THEME_SKY_BLUE : THEME_MUTED_BLUE;
  uint16_t TitleCol  = Enabled ? THEME_CYAN_LIGHT : THEME_MUTED_BLUE;
  uint16_t ValCol    = Enabled ? THEME_WHITE : THEME_MUTED_BLUE;
  uint16_t FillCol   = Enabled ? THEME_BTN_GREEN : THEME_MUTED_BLUE;
  uint16_t ThumbCol  = Enabled ? THEME_WHITE : THEME_GRAY_BG;

  TftDisplay.fillRoundRect(BoxX, MOD_SLIDER_Y, MOD_SLIDER_W, MOD_SLIDER_H, 10, THEME_PANEL_BLUE);
  TftDisplay.drawRoundRect(BoxX, MOD_SLIDER_Y, MOD_SLIDER_W, MOD_SLIDER_H, 10, BorderCol);

  TftDisplay.setTextDatum(TL_DATUM);
  TftDisplay.setTextColor(TitleCol, THEME_PANEL_BLUE);
  TftDisplay.drawString(Title, BoxX + 12, MOD_SLIDER_Y + 8, 2);

  TftDisplay.setTextDatum(TR_DATUM);
  TftDisplay.setTextColor(ValCol, THEME_PANEL_BLUE);
  TftDisplay.drawString(ValueText, BoxX + MOD_SLIDER_W - 12, MOD_SLIDER_Y + 8, 2);

  int TrackX = BoxX + MOD_TRACK_PAD;
  int FillW  = (int)(Ratio * MOD_TRACK_W);
  FillW = constrain(FillW, 0, MOD_TRACK_W);

  // خلفية التراك
  TftDisplay.fillRoundRect(TrackX, MOD_TRACK_Y - 4, MOD_TRACK_W, 8, 4, THEME_BG_DARK);
  // الجزء المملوء
  if (FillW > 4) {
    TftDisplay.fillRoundRect(TrackX, MOD_TRACK_Y - 4, FillW, 8, 4, FillCol);
  }
  // مؤشر السلايدر (Thumb)
  int ThumbX = TrackX + FillW;
  TftDisplay.fillCircle(ThumbX, MOD_TRACK_Y, 9, ThumbCol);
  TftDisplay.drawCircle(ThumbX, MOD_TRACK_Y, 9, BorderCol);
}

void drawModSliders(int ModeIdx) {
  bool IsSquarePage  = (ModeIdx == 2 || ModeIdx == 3 || ModeIdx == 6);
  bool SlidersActive = (!IsSquarePage) || SquareChopEnabled;

  ThreePhaseConfig& Cfg = getModConfig(ModeIdx);
  char ModBuf[16];
  if (SlidersActive) snprintf(ModBuf, sizeof(ModBuf), "%d%%", Cfg.ModIndex);
  else               snprintf(ModBuf, sizeof(ModBuf), "PURE");
  float ModRatio = Cfg.ModIndex / 100.0f;
  drawSingleSliderBox(MOD_SLIDER1_X, "Mod Index", ModBuf, ModRatio, SlidersActive);

  char FreqBuf[16];
  long Freq = Cfg.SwitchFreqHz;
  if (!SlidersActive) {
    snprintf(FreqBuf, sizeof(FreqBuf), "OFF");
  } else if (Freq >= 1000) {
    snprintf(FreqBuf, sizeof(FreqBuf), "%.1f kHz", Freq / 1000.0f);
  } else {
    snprintf(FreqBuf, sizeof(FreqBuf), "%ld Hz", Freq);
  }
  float FreqRatio = (float)(Freq - 100) / (float)(60000 - 100);
  drawSingleSliderBox(MOD_SLIDER2_X, "Sw. Freq", FreqBuf, FreqRatio, SlidersActive);
}

void drawModDetailPage(PageID Page) {
  const char* Titles[7] = { "SVM", "SPWM", "Square 180", "Square 120", "1Ph SPWM", "1Ph Unipolar", "1Ph Square" };
  int ModeIdx = getModPageIndex(Page);
  if (ModeIdx < 0) return;

  TftDisplay.fillScreen(THEME_BG_DARK);
  drawNavBar(Titles[ModeIdx]);
  drawModWaveform(ModeIdx);
  drawModSliders(ModeIdx);
}

// =========================================================
// 15C. صفحة إعدادات الـ 3-Phase (Output Freq + Phase Sequence)
//      تتحكم في تردد الخرج (1..200Hz) وعكس تتابع الفازات (A-B-C / A-C-B)
// =========================================================
#define SET_WAVE_X       12
#define SET_WAVE_Y       54
#define SET_WAVE_W       234
#define SET_WAVE_H       184

#define SET_SEQ_X        256
#define SET_SEQ_Y        54
#define SET_SEQ_W        212
#define SET_SEQ_H        184

#define SET_SLIDER_X     12
#define SET_SLIDER_Y     246
#define SET_SLIDER_W     234
#define SET_SLIDER_H     68
#define SET_TRACK_PAD    14
#define SET_TRACK_Y      (SET_SLIDER_Y + 44)
#define SET_TRACK_W      (SET_SLIDER_W - (SET_TRACK_PAD * 2))

#define SET_REV_X        256
#define SET_REV_Y        246
#define SET_REV_W        212
#define SET_REV_H        68

void updateSettingRampStatus() {
  if (CurrentPage != PAGE_3PH_SETTING && CurrentPage != PAGE_1PH_SETTING) return;

  int BarX = SET_WAVE_X + 8;
  int BarY = SET_WAVE_Y + SET_WAVE_H - 24;
  int BarW = SET_WAVE_W - 16;
  int BarH = 18;

  TftDisplay.fillRoundRect(BarX, BarY, BarW, BarH, 4, THEME_BG_DARK);

  uint16_t StateColor = THEME_SKY_BLUE;
  if (strcmp(RampStateText, "RUNNING") == 0)   StateColor = THEME_BTN_GREEN;
  else if (strcmp(RampStateText, "BRAKING") == 0 || strcmp(RampStateText, "REVERSING") == 0) StateColor = THEME_BTN_RED;
  else if (strcmp(RampStateText, "IDLE") == 0) StateColor = THEME_CYAN_LIGHT;

  char StatusBuf[32];
  snprintf(StatusBuf, sizeof(StatusBuf), "%s  %d%%", RampStateText, RampPercent);
  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(StateColor, THEME_BG_DARK);
  TftDisplay.drawString(StatusBuf, BarX + (BarW / 2), BarY + (BarH / 2) + 1, 2);
}

void drawSettingWaveform() {
  TftDisplay.fillRoundRect(SET_WAVE_X, SET_WAVE_Y, SET_WAVE_W, SET_WAVE_H, 10, THEME_PANEL_BLUE);
  TftDisplay.drawRoundRect(SET_WAVE_X, SET_WAVE_Y, SET_WAVE_W, SET_WAVE_H, 10, THEME_SKY_BLUE);

  TftDisplay.setTextDatum(TL_DATUM);
  TftDisplay.setTextColor(THEME_CYAN_LIGHT, THEME_PANEL_BLUE);
  TftDisplay.drawString("Output Wave", SET_WAVE_X + 10, SET_WAVE_Y + 8, 2);

  char FreqLabel[16];
  snprintf(FreqLabel, sizeof(FreqLabel), "%d Hz", OutputFreqHz);
  TftDisplay.setTextDatum(TR_DATUM);
  TftDisplay.setTextColor(THEME_WHITE, THEME_PANEL_BLUE);
  TftDisplay.drawString(FreqLabel, SET_WAVE_X + SET_WAVE_W - 10, SET_WAVE_Y + 8, 2);

  int InnerX = SET_WAVE_X + 10;
  int InnerW = SET_WAVE_W - 20;
  int MidY   = SET_WAVE_Y + (SET_WAVE_H / 2) - 2;
  int AmpMax = (SET_WAVE_H / 2) - 38;

  TftDisplay.drawFastHLine(InnerX, MidY, InnerW, THEME_MUTED_BLUE);

  float Cycles = 1.0f + ((float)(OutputFreqHz - 1) / 199.0f) * 6.0f;
  float ShiftB = (PhaseDirection == 1) ? (-2.0f * PI / 3.0f) : (2.0f * PI / 3.0f);
  float ShiftC = -ShiftB;

  uint16_t Colors[3] = { THEME_SKY_BLUE, THEME_BTN_GREEN, THEME_CYAN_LIGHT };
  float    Shifts[3] = { 0.0f, ShiftB, ShiftC };

  for (int Phase = 0; Phase < 3; Phase++) {
    int PrevY = MidY;
    for (int Px = 0; Px < InnerW; Px++) {
      float Angle = (2.0f * PI * Cycles * Px) / (float)InnerW + Shifts[Phase];
      int CurY = MidY - (int)(sinf(Angle) * AmpMax);
      int CurX = InnerX + Px;
      if (Px > 0) {
        TftDisplay.drawLine(CurX - 1, PrevY, CurX, CurY, Colors[Phase]);
      }
      PrevY = CurY;
    }
  }

  updateSettingRampStatus();
}

void drawSettingSlider() {
  TftDisplay.fillRoundRect(SET_SLIDER_X, SET_SLIDER_Y, SET_SLIDER_W, SET_SLIDER_H, 10, THEME_PANEL_BLUE);
  TftDisplay.drawRoundRect(SET_SLIDER_X, SET_SLIDER_Y, SET_SLIDER_W, SET_SLIDER_H, 10, THEME_SKY_BLUE);

  TftDisplay.setTextDatum(TL_DATUM);
  TftDisplay.setTextColor(THEME_CYAN_LIGHT, THEME_PANEL_BLUE);
  TftDisplay.drawString("Output Freq", SET_SLIDER_X + 12, SET_SLIDER_Y + 8, 2);

  char FreqBuf[16];
  snprintf(FreqBuf, sizeof(FreqBuf), "%d Hz", OutputFreqHz);
  TftDisplay.setTextDatum(TR_DATUM);
  TftDisplay.setTextColor(THEME_WHITE, THEME_PANEL_BLUE);
  TftDisplay.drawString(FreqBuf, SET_SLIDER_X + SET_SLIDER_W - 12, SET_SLIDER_Y + 8, 2);

  float Ratio  = (float)(OutputFreqHz - 1) / 199.0f;
  int   TrackX = SET_SLIDER_X + SET_TRACK_PAD;
  int   FillW  = constrain((int)(Ratio * SET_TRACK_W), 0, SET_TRACK_W);

  TftDisplay.fillRoundRect(TrackX, SET_TRACK_Y - 4, SET_TRACK_W, 8, 4, THEME_BG_DARK);
  if (FillW > 4) {
    TftDisplay.fillRoundRect(TrackX, SET_TRACK_Y - 4, FillW, 8, 4, THEME_BTN_GREEN);
  }
  TftDisplay.fillCircle(TrackX + FillW, SET_TRACK_Y, 9, THEME_WHITE);
  TftDisplay.drawCircle(TrackX + FillW, SET_TRACK_Y, 9, THEME_SKY_BLUE);
}

void drawPhaseSequenceCard() {
  TftDisplay.fillRoundRect(SET_SEQ_X, SET_SEQ_Y, SET_SEQ_W, SET_SEQ_H, 10, THEME_PANEL_BLUE);
  TftDisplay.drawRoundRect(SET_SEQ_X, SET_SEQ_Y, SET_SEQ_W, SET_SEQ_H, 10, THEME_SKY_BLUE);

  TftDisplay.setTextDatum(TC_DATUM);
  TftDisplay.setTextColor(THEME_CYAN_LIGHT, THEME_PANEL_BLUE);
  TftDisplay.drawString((PhaseDirection == 1) ? "Seq: A -> B -> C" : "Seq: A -> C -> B",
                        SET_SEQ_X + (SET_SEQ_W / 2), SET_SEQ_Y + 8, 2);

  int TriCx = SET_SEQ_X + (SET_SEQ_W / 2);
  int TriCy = SET_SEQ_Y + 108;
  int ArcR  = 54;
  uint16_t ArcColor = (PhaseDirection == 1) ? THEME_SKY_BLUE : THEME_BTN_GREEN;

  // رسم 3 أقواس منحنية مع أسهم تدور حسب الاتجاه (مع عقارب الساعة A-B-C أو عكسها A-C-B)
  float ArcStarts[3] = { -62.0f, 58.0f, 178.0f };
  float ArcEnds[3]   = {   2.0f, 122.0f, 242.0f };

  for (int Seg = 0; Seg < 3; Seg++) {
    int PrevX = 0, PrevY = 0;
    for (int Deg = (int)ArcStarts[Seg]; Deg <= (int)ArcEnds[Seg]; Deg += 4) {
      float Rad = (Deg * PI) / 180.0f;
      int CurX = TriCx + (int)(ArcR * cosf(Rad));
      int CurY = TriCy + (int)(ArcR * sinf(Rad));
      if (Deg > (int)ArcStarts[Seg]) {
        TftDisplay.drawLine(PrevX, PrevY, CurX, CurY, ArcColor);
        TftDisplay.drawLine(PrevX, PrevY + 1, CurX, CurY + 1, ArcColor);
      }
      PrevX = CurX;
      PrevY = CurY;
    }

    // رأس السهم عند نهاية القوس حسب اتجاه الدوران
    float HeadDeg = (PhaseDirection == 1) ? ArcEnds[Seg] : ArcStarts[Seg];
    float HeadRad = (HeadDeg * PI) / 180.0f;
    float Px = TriCx + ArcR * cosf(HeadRad);
    float Py = TriCy + ArcR * sinf(HeadRad);
    float Tx = -sinf(HeadRad) * (float)PhaseDirection;
    float Ty =  cosf(HeadRad) * (float)PhaseDirection;
    float Rx =  cosf(HeadRad);
    float Ry =  sinf(HeadRad);

    TftDisplay.fillTriangle(
      (int)(Px + 6.0f * Tx),               (int)(Py + 6.0f * Ty),
      (int)(Px - 4.0f * Tx + 5.0f * Rx),   (int)(Py - 4.0f * Ty + 5.0f * Ry),
      (int)(Px - 4.0f * Tx - 5.0f * Rx),   (int)(Py - 4.0f * Ty - 5.0f * Ry),
      ArcColor
    );
  }

  // رسم الدوائر الثلاثة A و B و C كرؤوس المثلث
  float NodeDegs[3]   = { -90.0f, 30.0f, 150.0f };
  const char* Labels[3] = { "A", "B", "C" };
  int NodeR = 18;

  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_WHITE, THEME_BG_DARK);
  for (int Node = 0; Node < 3; Node++) {
    float Rad = (NodeDegs[Node] * PI) / 180.0f;
    int Nx = TriCx + (int)(ArcR * cosf(Rad));
    int Ny = TriCy + (int)(ArcR * sinf(Rad));
    TftDisplay.fillCircle(Nx, Ny, NodeR, THEME_BG_DARK);
    TftDisplay.drawCircle(Nx, Ny, NodeR, THEME_WHITE);
    TftDisplay.drawCircle(Nx, Ny, NodeR - 1, ArcColor);
    TftDisplay.drawString(Labels[Node], Nx, Ny + 1, 4);
  }
}

void drawReverseButton() {
  uint16_t BtnBg = (PhaseDirection == 1) ? THEME_BTN_GREEN : THEME_BTN_RED;
  uint16_t BtnBd = (PhaseDirection == 1) ? THEME_BTN_BORDER : THEME_RED_BORDER;

  TftDisplay.fillRoundRect(SET_REV_X, SET_REV_Y, SET_REV_W, SET_REV_H, 10, BtnBg);
  TftDisplay.drawRoundRect(SET_REV_X, SET_REV_Y, SET_REV_W, SET_REV_H, 10, BtnBd);

  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_WHITE, BtnBg);
  TftDisplay.setFreeFont(&FreeSansBold9pt7b);
  TftDisplay.drawString("Reverse Sequence", SET_REV_X + (SET_REV_W / 2), SET_REV_Y + 24);
  TftDisplay.setFreeFont(NULL);
  TftDisplay.drawString((PhaseDirection == 1) ? "Current: A - B - C" : "Current: A - C - B",
                        SET_REV_X + (SET_REV_W / 2), SET_REV_Y + 50, 2);
}

void draw3PhSettingPage() {
  TftDisplay.fillScreen(THEME_BG_DARK);
  drawNavBar("3-Phase Setting");
  drawSettingWaveform();
  drawSettingSlider();
  drawPhaseSequenceCard();
  drawReverseButton();
}

void draw1PhSettingWaveform() {
  TftDisplay.fillRoundRect(SET_WAVE_X, SET_WAVE_Y, SET_WAVE_W, SET_WAVE_H, 10, THEME_PANEL_BLUE);
  TftDisplay.drawRoundRect(SET_WAVE_X, SET_WAVE_Y, SET_WAVE_W, SET_WAVE_H, 10, THEME_SKY_BLUE);

  TftDisplay.setTextDatum(TL_DATUM);
  TftDisplay.setTextColor(THEME_CYAN_LIGHT, THEME_PANEL_BLUE);
  TftDisplay.drawString("1-Ph Output", SET_WAVE_X + 10, SET_WAVE_Y + 8, 2);

  char FreqLabel[16];
  snprintf(FreqLabel, sizeof(FreqLabel), "%d Hz", OutputFreqHz);
  TftDisplay.setTextDatum(TR_DATUM);
  TftDisplay.setTextColor(THEME_WHITE, THEME_PANEL_BLUE);
  TftDisplay.drawString(FreqLabel, SET_WAVE_X + SET_WAVE_W - 10, SET_WAVE_Y + 8, 2);

  int InnerX = SET_WAVE_X + 10;
  int InnerW = SET_WAVE_W - 20;
  int MidY   = SET_WAVE_Y + (SET_WAVE_H / 2) - 2;
  int AmpMax = (SET_WAVE_H / 2) - 38;

  TftDisplay.drawFastHLine(InnerX, MidY, InnerW, THEME_MUTED_BLUE);

  float Cycles = 1.0f + ((float)(OutputFreqHz - 1) / 199.0f) * 6.0f;
  int PhCount = ((SinglePhMask & 1) ? 1 : 0) + ((SinglePhMask & 2) ? 1 : 0) + ((SinglePhMask & 4) ? 1 : 0);

  if (PhCount >= 1) {
    int PrevY1 = MidY;
    int PrevY2 = MidY;
    for (int Px = 0; Px < InnerW; Px++) {
      float Angle = (2.0f * PI * Cycles * Px) / (float)InnerW;
      int CurX  = InnerX + Px;
      int CurY1 = MidY - (int)(sinf(Angle) * AmpMax);
      int CurY2 = MidY - (int)(sinf(Angle + PI) * AmpMax);
      if (Px > 0) {
        TftDisplay.drawLine(CurX - 1, PrevY1, CurX, CurY1, THEME_SKY_BLUE);
        if (PhCount >= 2) {
          TftDisplay.drawLine(CurX - 1, PrevY2, CurX, CurY2, THEME_BTN_GREEN);
        }
      }
      PrevY1 = CurY1;
      PrevY2 = CurY2;
    }
  }

  updateSettingRampStatus();
}

void draw1PhConfigInfoCard() {
  TftDisplay.fillRoundRect(SET_SEQ_X, SET_SEQ_Y, SET_SEQ_W, SET_SEQ_H, 10, THEME_PANEL_BLUE);
  TftDisplay.drawRoundRect(SET_SEQ_X, SET_SEQ_Y, SET_SEQ_W, SET_SEQ_H, 10, THEME_SKY_BLUE);

  int Cx = SET_SEQ_X + (SET_SEQ_W / 2);
  TftDisplay.setTextDatum(TC_DATUM);
  TftDisplay.setTextColor(THEME_SKY_BLUE, THEME_PANEL_BLUE);
  TftDisplay.drawString("1-Phase Info", Cx, SET_SEQ_Y + 10, 4);
  TftDisplay.drawFastHLine(SET_SEQ_X + 12, SET_SEQ_Y + 40, SET_SEQ_W - 24, THEME_SKY_BLUE);

  int PhCount = ((SinglePhMask & 1) ? 1 : 0) + ((SinglePhMask & 2) ? 1 : 0) + ((SinglePhMask & 4) ? 1 : 0);
  const char* TopoText = (PhCount >= 2) ? "2-Leg H-Bridge" : ((PhCount == 1) ? "1-Leg Half-Bridge" : "No Phase");

  char PhBuf[24] = "Phases: ";
  bool First = true;
  const char* Names[3] = { "A", "B", "C" };
  for (int i = 0; i < 3; i++) {
    if (SinglePhMask & (1 << i)) {
      if (!First) strcat(PhBuf, " & ");
      strcat(PhBuf, Names[i]);
      First = false;
    }
  }
  if (First) strcat(PhBuf, "None");

  const char* ModeNames[4] = { "None", "SPWM", "Unipolar", "Square" };

  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_WHITE, THEME_PANEL_BLUE);
  TftDisplay.drawString(TopoText, Cx, SET_SEQ_Y + 68, 2);

  TftDisplay.setTextColor(THEME_BTN_GREEN, THEME_PANEL_BLUE);
  TftDisplay.drawString(PhBuf, Cx, SET_SEQ_Y + 106, 4);

  TftDisplay.setTextColor(THEME_CYAN_LIGHT, THEME_PANEL_BLUE);
  char ModeBuf[24];
  snprintf(ModeBuf, sizeof(ModeBuf), "Mode: %s", ModeNames[constrain((int)Active1PhMode, 0, 3)]);
  TftDisplay.drawString(ModeBuf, Cx, SET_SEQ_Y + 148, 2);
}

void draw1PhSettingSlider() {
  int FullW = SCREEN_W - 24;
  TftDisplay.fillRoundRect(SET_SLIDER_X, SET_SLIDER_Y, FullW, SET_SLIDER_H, 10, THEME_PANEL_BLUE);
  TftDisplay.drawRoundRect(SET_SLIDER_X, SET_SLIDER_Y, FullW, SET_SLIDER_H, 10, THEME_SKY_BLUE);

  TftDisplay.setTextDatum(TL_DATUM);
  TftDisplay.setTextColor(THEME_CYAN_LIGHT, THEME_PANEL_BLUE);
  TftDisplay.drawString("Output Freq", SET_SLIDER_X + 12, SET_SLIDER_Y + 8, 2);

  char FreqBuf[16];
  snprintf(FreqBuf, sizeof(FreqBuf), "%d Hz", OutputFreqHz);
  TftDisplay.setTextDatum(TR_DATUM);
  TftDisplay.setTextColor(THEME_WHITE, THEME_PANEL_BLUE);
  TftDisplay.drawString(FreqBuf, SET_SLIDER_X + FullW - 12, SET_SLIDER_Y + 8, 2);

  float Ratio  = (float)(OutputFreqHz - 1) / 199.0f;
  int   TrackX = SET_SLIDER_X + SET_TRACK_PAD;
  int   TrackW = FullW - (SET_TRACK_PAD * 2);
  int   FillW  = constrain((int)(Ratio * TrackW), 0, TrackW);

  TftDisplay.fillRoundRect(TrackX, SET_TRACK_Y - 4, TrackW, 8, 4, THEME_BG_DARK);
  if (FillW > 4) {
    TftDisplay.fillRoundRect(TrackX, SET_TRACK_Y - 4, FillW, 8, 4, THEME_BTN_GREEN);
  }
  TftDisplay.fillCircle(TrackX + FillW, SET_TRACK_Y, 9, THEME_WHITE);
  TftDisplay.drawCircle(TrackX + FillW, SET_TRACK_Y, 9, THEME_SKY_BLUE);
}

void draw1PhSettingPage() {
  TftDisplay.fillScreen(THEME_BG_DARK);
  drawNavBar("1-Phase Setting");
  draw1PhSettingWaveform();
  draw1PhConfigInfoCard();
  draw1PhSettingSlider();
}

// =========================================================
// 15D. صفحة الإعدادات المتقدمة (أيقونة الترس)
//      تتحكم في زمن Starting و Braking بسهمين، ووضع V/f، وزرار Default
// =========================================================
#define ADV_COL1_X       12
#define ADV_COL2_X       246
#define ADV_ROW1_Y       54
#define ADV_ROW2_Y       182
#define ADV_CARD_W       222
#define ADV_CARD1_H      116
#define ADV_CARD2_H      122

void drawStepCard(int CardX, int CardY, int CardW, int CardH, const char* Title, int ValueSec) {
  TftDisplay.fillRoundRect(CardX, CardY, CardW, CardH, 10, THEME_PANEL_BLUE);
  TftDisplay.drawRoundRect(CardX, CardY, CardW, CardH, 10, THEME_SKY_BLUE);

  TftDisplay.setTextDatum(TC_DATUM);
  TftDisplay.setTextColor(THEME_SKY_BLUE, THEME_PANEL_BLUE);
  TftDisplay.drawString(Title, CardX + (CardW / 2), CardY + 8, 4);

  TftDisplay.drawFastHLine(CardX + 14, CardY + 38, CardW - 28, THEME_SKY_BLUE);

  // سهم نقصان (<) يسار
  int BtnW = 46, BtnH = 44, BtnY = CardY + 54;
  int LeftX = CardX + 14;
  int RightX = CardX + CardW - 14 - BtnW;

  TftDisplay.fillRoundRect(LeftX, BtnY, BtnW, BtnH, 8, THEME_BG_DARK);
  TftDisplay.drawRoundRect(LeftX, BtnY, BtnW, BtnH, 8, THEME_SKY_BLUE);
  TftDisplay.fillTriangle(LeftX + 14, BtnY + 22, LeftX + 30, BtnY + 11, LeftX + 30, BtnY + 33, THEME_WHITE);

  // سهم زيادة (>) يمين
  TftDisplay.fillRoundRect(RightX, BtnY, BtnW, BtnH, 8, THEME_BG_DARK);
  TftDisplay.drawRoundRect(RightX, BtnY, BtnW, BtnH, 8, THEME_SKY_BLUE);
  TftDisplay.fillTriangle(RightX + 32, BtnY + 22, RightX + 16, BtnY + 11, RightX + 16, BtnY + 33, THEME_WHITE);

  // القيمة بالثواني في المنتصف
  char ValBuf[12];
  snprintf(ValBuf, sizeof(ValBuf), "%d s", ValueSec);
  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_WHITE, THEME_PANEL_BLUE);
  TftDisplay.drawString(ValBuf, CardX + (CardW / 2), BtnY + (BtnH / 2), 4);
}

void drawVfControlCard() {
  TftDisplay.fillRoundRect(ADV_COL1_X, ADV_ROW2_Y, ADV_CARD_W, ADV_CARD2_H, 10, THEME_PANEL_BLUE);
  TftDisplay.drawRoundRect(ADV_COL1_X, ADV_ROW2_Y, ADV_CARD_W, ADV_CARD2_H, 10, VfModeEnabled ? THEME_BTN_GREEN : THEME_SKY_BLUE);

  int Cx = ADV_COL1_X + (ADV_CARD_W / 2);
  TftDisplay.setTextDatum(TC_DATUM);
  TftDisplay.setTextColor(THEME_SKY_BLUE, THEME_PANEL_BLUE);
  TftDisplay.drawString("V/f Control", Cx, ADV_ROW2_Y + 10, 4);

  TftDisplay.setTextColor(THEME_CYAN_LIGHT, THEME_PANEL_BLUE);
  TftDisplay.drawString("Auto V/f Ratio (50Hz)", Cx, ADV_ROW2_Y + 42, 2);

  uint16_t PillBg = VfModeEnabled ? THEME_BTN_GREEN : THEME_BG_DARK;
  TftDisplay.fillRoundRect(ADV_COL1_X + 46, ADV_ROW2_Y + 70, 130, 36, 18, PillBg);
  TftDisplay.drawRoundRect(ADV_COL1_X + 46, ADV_ROW2_Y + 70, 130, 36, 18, THEME_WHITE);
  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_WHITE, PillBg);
  TftDisplay.drawString(VfModeEnabled ? "ON" : "OFF", Cx, ADV_ROW2_Y + 88, 4);
}

void drawDefaultSettingsCard() {
  TftDisplay.fillRoundRect(ADV_COL2_X, ADV_ROW2_Y, ADV_CARD_W, ADV_CARD2_H, 10, THEME_PANEL_BLUE);
  TftDisplay.drawRoundRect(ADV_COL2_X, ADV_ROW2_Y, ADV_CARD_W, ADV_CARD2_H, 10, THEME_SKY_BLUE);

  int Cx = ADV_COL2_X + (ADV_CARD_W / 2);
  TftDisplay.setTextDatum(TC_DATUM);
  TftDisplay.setTextColor(THEME_SKY_BLUE, THEME_PANEL_BLUE);
  TftDisplay.drawString("Reset Config", Cx, ADV_ROW2_Y + 10, 4);

  TftDisplay.setTextColor(THEME_CYAN_LIGHT, THEME_PANEL_BLUE);
  TftDisplay.drawString("50Hz | 2s | A-B-C", Cx, ADV_ROW2_Y + 42, 2);

  TftDisplay.fillRoundRect(ADV_COL2_X + 26, ADV_ROW2_Y + 70, 170, 36, 10, THEME_BTN_RED);
  TftDisplay.drawRoundRect(ADV_COL2_X + 26, ADV_ROW2_Y + 70, 170, 36, 10, THEME_RED_BORDER);
  TftDisplay.setTextDatum(MC_DATUM);
  TftDisplay.setTextColor(THEME_WHITE, THEME_BTN_RED);
  TftDisplay.drawString("Default", Cx, ADV_ROW2_Y + 88, 4);
}

void draw3PhAdvSettingPage() {
  TftDisplay.fillScreen(THEME_BG_DARK);
  drawNavBar("Adv. Settings");
  drawStepCard(ADV_COL1_X, ADV_ROW1_Y, ADV_CARD_W, ADV_CARD1_H, "Starting", SoftStartSec);
  drawStepCard(ADV_COL2_X, ADV_ROW1_Y, ADV_CARD_W, ADV_CARD1_H, "Braking",  BrakingSec);
  drawVfControlCard();
  drawDefaultSettingsCard();
}

void renderCurrentPage() {
  ToastActive = false;
  switch (CurrentPage) {
    case PAGE_WELCOME:
      showWelcomeScreen();
      break;
    case PAGE_MAIN:
      drawMainUI();
      break;
    case PAGE_SCOPE:
      drawScopePage();
      break;
    case PAGE_3PH_SVM:
    case PAGE_3PH_SPWM:
    case PAGE_3PH_SQ180:
    case PAGE_3PH_SQ120:
    case PAGE_1PH_SPWM:
    case PAGE_1PH_UNIPOLAR:
    case PAGE_1PH_SQUARE:
      drawModDetailPage(CurrentPage);
      break;
    case PAGE_3PH_SETTING:
      draw3PhSettingPage();
      break;
    case PAGE_1PH_SETTING:
      draw1PhSettingPage();
      break;
    case PAGE_3PH_ADV_SET:
      draw3PhAdvSettingPage();
      break;
    case PAGE_SURPRISE:
      drawSurprisePage();
      break;
    case PAGE_TEAM:
      drawMeetTeamPage();
      break;
  }
}

// =========================================================
// 16. دالة فحص الضغط داخل دائرة (مع سماحية +4 بكسل لراحة اللمس)
// =========================================================
bool isTouchInCircle(uint16_t TouchX, uint16_t TouchY, int CenterX, int CenterY, int Radius) {
  long DeltaX = (long)TouchX - (long)CenterX;
  long DeltaY = (long)TouchY - (long)CenterY;
  long HitRadius = (long)(Radius + 4);
  return (DeltaX * DeltaX + DeltaY * DeltaY) <= (HitRadius * HitRadius);
}

// =========================================================
// 16B. خادم الويب والـ WebSocket لمزامنة الشاشة عبر Wi-Fi AP
// =========================================================
char LastHttpErr[64] = "";

void sendWebErr(uint8_t ClientNum, const char* Msg) {
  if (ClientNum == 255) {
    strncpy(LastHttpErr, Msg, sizeof(LastHttpErr) - 1);
    LastHttpErr[sizeof(LastHttpErr) - 1] = '\0';
  } else {
    char Buf[80];
    snprintf(Buf, sizeof(Buf), "ERR:%s", Msg);
    webSocket.sendTXT(ClientNum, Buf);
  }
}

void buildStateJson(char* Buf, size_t BufLen) {
  snprintf(Buf, BufLen,
    "{\"run3\":%s,\"run1\":%s,\"m3\":%d,\"m1\":%d,\"mask1\":%d,"
    "\"cfg3\":[[%d,%ld],[%d,%ld],[%d,%ld],[%d,%ld]],"
    "\"cfg1\":[[%d,%ld],[%d,%ld],[%d,%ld]],"
    "\"fout\":%d,\"dir\":%d,\"sstart\":%d,\"brake\":%d,\"vf\":%s,\"chop\":%s,"
    "\"van\":%.2f,\"vab\":%.2f,\"idc\":%.2f,\"vac\":%.2f,\"pin\":%.2f,\"pout\":%.2f,"
    "\"uart\":%s,\"usb\":%s,\"err\":%s,\"ramp\":\"%s\",\"pct\":%d,\"rev\":%s,\"force\":%d}",
    Running3Ph ? "true" : "false",
    Running1Ph ? "true" : "false",
    (int)Active3PhMode,
    (int)Active1PhMode,
    (int)SinglePhMask,
    ThreePhConfigs[0].ModIndex, ThreePhConfigs[0].SwitchFreqHz,
    ThreePhConfigs[1].ModIndex, ThreePhConfigs[1].SwitchFreqHz,
    ThreePhConfigs[2].ModIndex, ThreePhConfigs[2].SwitchFreqHz,
    ThreePhConfigs[3].ModIndex, ThreePhConfigs[3].SwitchFreqHz,
    SinglePhConfigs[0].ModIndex, SinglePhConfigs[0].SwitchFreqHz,
    SinglePhConfigs[1].ModIndex, SinglePhConfigs[1].SwitchFreqHz,
    SinglePhConfigs[2].ModIndex, SinglePhConfigs[2].SwitchFreqHz,
    OutputFreqHz, PhaseDirection, SoftStartSec, BrakingSec,
    VfModeEnabled ? "true" : "false",
    SquareChopEnabled ? "true" : "false",
    VanVolt, VabVolt, IdcAmpere, VacAmpere, PinWatt, PoutWatt,
    UartConnected ? "true" : "false",
    RemoteUsbMode ? "true" : "false",
    RemoteSysError ? "true" : "false",
    RampStateText, RampPercent,
    ReversingActive ? "true" : "false",
    ForceStart
  );
}

void broadcastWebState() {
  if (webSocket.connectedClients() == 0) return;
  char JsonBuf[512];
  buildStateJson(JsonBuf, sizeof(JsonBuf));
  webSocket.broadcastTXT(JsonBuf);
}

static void bmpRowCallback(int RowY, const uint16_t* Row, int Width, void* Ctx) {
  (void)RowY;
  WiFiClient* Client = (WiFiClient*)Ctx;
  Client->write((const uint8_t*)Row, (size_t)Width * 2);
}

void sendBmpImage(const uint8_t* ZData, size_t ZLen, int W, int H) {
  uint32_t RowBytes = (uint32_t)W * 2;
  uint32_t ImgSize  = RowBytes * (uint32_t)H;
  uint32_t FileSize = 66 + ImgSize;
  int32_t  NegH     = -H; // Top-down BMP

  uint8_t Hdr[66] = {0};
  Hdr[0] = 'B'; Hdr[1] = 'M';
  memcpy(Hdr + 2, &FileSize, 4);
  uint32_t Off = 66;
  memcpy(Hdr + 10, &Off, 4);
  uint32_t DibSize = 40;
  memcpy(Hdr + 14, &DibSize, 4);
  memcpy(Hdr + 18, &W, 4);
  memcpy(Hdr + 22, &NegH, 4);
  uint16_t Planes = 1, Bpp = 16;
  memcpy(Hdr + 26, &Planes, 2);
  memcpy(Hdr + 28, &Bpp, 2);
  uint32_t Comp = 3; // BI_BITFIELDS
  memcpy(Hdr + 30, &Comp, 4);
  memcpy(Hdr + 34, &ImgSize, 4);
  uint32_t MaskR = 0xF800, MaskG = 0x07E0, MaskB = 0x001F;
  memcpy(Hdr + 54, &MaskR, 4);
  memcpy(Hdr + 58, &MaskG, 4);
  memcpy(Hdr + 62, &MaskB, 4);

  webServer.setContentLength(FileSize);
  webServer.send(200, "image/bmp", "");
  WiFiClient Client = webServer.client();
  Client.write(Hdr, 66);

  streamZlibRgb565(ZData, ZLen, W, H, bmpRowCallback, &Client);
}

void handleWebCommand(uint8_t ClientNum, const char* Cmd) {
  if (strcmp(Cmd, "CMD:START3") == 0) {
    if (Running1Ph) {
      sendWebErr(ClientNum, "Stop 1-Phase First");
    } else if (Active3PhMode == MOD_3PH_NONE) {
      sendWebErr(ClientNum, "Select a Mode");
    } else if (ForceStart != 1 && !UartConnected) {
      sendWebErr(ClientNum, "UART Disconnected");
    } else if (ForceStart != 1 && RemoteUsbMode) {
      sendWebErr(ClientNum, "In USB Mode");
    } else if (ForceStart != 1 && RemoteSysError) {
      sendWebErr(ClientNum, "System Fault");
    } else {
      Running3Ph = true;
      sendControlPacket((Active3PhMode >= 1 && Active3PhMode <= 4) ? (Active3PhMode - 1) : -1);
      if (CurrentPage == PAGE_MAIN && CurrentMode == MODE_THREE_PHASE) drawThreePhaseBottomButtons();
    }
    return;
  }

  if (strcmp(Cmd, "CMD:STOP3") == 0) {
    Running3Ph = false;
    sendControlPacket((Active3PhMode >= 1 && Active3PhMode <= 4) ? (Active3PhMode - 1) : -1);
    if (CurrentPage == PAGE_MAIN && CurrentMode == MODE_THREE_PHASE) drawThreePhaseBottomButtons();
    return;
  }

  if (strcmp(Cmd, "CMD:START1") == 0) {
    if (Running3Ph) {
      sendWebErr(ClientNum, "Stop 3-Phase First");
    } else if (Active1PhMode == MOD_1PH_NONE) {
      sendWebErr(ClientNum, "Select 1Ph Mode");
    } else if (SinglePhMask == 0) {
      sendWebErr(ClientNum, "Select 1 or 2 Ph");
    } else if (ForceStart != 1 && !UartConnected) {
      sendWebErr(ClientNum, "UART Disconnected");
    } else if (ForceStart != 1 && RemoteUsbMode) {
      sendWebErr(ClientNum, "In USB Mode");
    } else if (ForceStart != 1 && RemoteSysError) {
      sendWebErr(ClientNum, "System Fault");
    } else {
      Running1Ph = true;
      send1PhControlPacket((Active1PhMode >= 1 && Active1PhMode <= 3) ? (Active1PhMode - 1) : -1);
      if (CurrentPage == PAGE_MAIN && CurrentMode == MODE_SINGLE_PHASE) drawSinglePhaseBottomButtons();
    }
    return;
  }

  if (strcmp(Cmd, "CMD:STOP1") == 0) {
    Running1Ph = false;
    send1PhControlPacket((Active1PhMode >= 1 && Active1PhMode <= 3) ? (Active1PhMode - 1) : -1);
    if (CurrentPage == PAGE_MAIN && CurrentMode == MODE_SINGLE_PHASE) drawSinglePhaseBottomButtons();
    return;
  }

  int Val1 = 0, Val2 = 0;
  long ValL = 0;

  if (sscanf(Cmd, "CMD:MODE3:%d", &Val1) == 1) {
    Active3PhMode = (ThreePhaseSubMode)constrain(Val1, 0, 4);
    if (Active3PhMode == MOD_3PH_NONE) Running3Ph = false;
    markSettingsDirty();
    if (!Running1Ph) {
      sendControlPacket((Active3PhMode >= 1 && Active3PhMode <= 4) ? (Active3PhMode - 1) : -1);
    } else {
      broadcastWebState();
    }
    if (CurrentPage == PAGE_MAIN && CurrentMode == MODE_THREE_PHASE) drawThreePhaseCards();
    return;
  }

  if (sscanf(Cmd, "CMD:MODE1:%d", &Val1) == 1) {
    Active1PhMode = (SinglePhaseSubMode)constrain(Val1, 0, 3);
    if (Active1PhMode == MOD_1PH_NONE) Running1Ph = false;
    markSettingsDirty();
    if (!Running3Ph) {
      send1PhControlPacket((Active1PhMode >= 1 && Active1PhMode <= 3) ? (Active1PhMode - 1) : -1);
    } else {
      broadcastWebState();
    }
    if (CurrentPage == PAGE_MAIN && CurrentMode == MODE_SINGLE_PHASE) drawSinglePhaseCards();
    return;
  }

  if (sscanf(Cmd, "CMD:PH1:%d", &Val1) == 1) {
    if (Running1Ph) {
      sendWebErr(ClientNum, "Stop System First");
      return;
    }
    int PhIdx = constrain(Val1, 0, 2);
    bool IsSelected = (SinglePhMask & (1 << PhIdx)) != 0;
    if (IsSelected) {
      SinglePhMask &= ~(1 << PhIdx);
    } else {
      int Count = ((SinglePhMask & 1) ? 1 : 0) + ((SinglePhMask & 2) ? 1 : 0) + ((SinglePhMask & 4) ? 1 : 0);
      if (Count >= 2) {
        sendWebErr(ClientNum, "Max 2 Phases");
        return;
      }
      SinglePhMask |= (1 << PhIdx);
    }
    markSettingsDirty();
    if (CurrentPage == PAGE_MAIN && CurrentMode == MODE_SINGLE_PHASE) {
      drawSinglePhaseSelectorCard(CONTENT_X, CONTENT_Y + MEAS_CARD_H + MEAS_CARD_GAP, MEAS_CARD_W, MEAS_CARD_H);
    }
    broadcastWebState();
    return;
  }

  if (sscanf(Cmd, "CMD:CFG:%d:%d:%ld", &Val1, &Val2, &ValL) == 3) {
    int Idx = constrain(Val1, 0, 6);
    ThreePhaseConfig& Cfg = getModConfig(Idx);
    Cfg.ModIndex     = constrain(Val2, 0, 100);
    Cfg.SwitchFreqHz = constrain(((ValL + 50L) / 100L) * 100L, 100L, 60000L);
    markSettingsDirty();
    if (Idx <= 3) {
      if (Active3PhMode == (ThreePhaseSubMode)(Idx + 1) && !Running1Ph) sendControlPacket(Idx);
      else broadcastWebState();
    } else {
      if (Active1PhMode == (SinglePhaseSubMode)(Idx - 3) && !Running3Ph) send1PhControlPacket(Idx - 4);
      else broadcastWebState();
    }
    if (getModPageIndex(CurrentPage) == Idx) {
      drawModSliders(Idx);
      drawModWaveform(Idx);
    }
    return;
  }

  if (sscanf(Cmd, "CMD:OUT:%d:%d", &Val1, &Val2) == 2) {
    OutputFreqHz   = constrain(Val1, 1, 200);
    PhaseDirection = (Val2 >= 0) ? 1 : -1;
    markSettingsDirty();
    sendSettingPacket();
    if (CurrentPage == PAGE_3PH_SETTING) {
      drawSettingSlider();
      drawPhaseSequenceCard();
      drawReverseButton();
      drawSettingWaveform();
    } else if (CurrentPage == PAGE_1PH_SETTING) {
      draw1PhSettingSlider();
      draw1PhSettingWaveform();
    }
    return;
  }

  int Val3 = 0;
  if (sscanf(Cmd, "CMD:ADV:%d:%d:%d", &Val1, &Val2, &Val3) == 3) {
    SoftStartSec  = constrain(Val1, 0, 10);
    BrakingSec    = constrain(Val2, 0, 10);
    VfModeEnabled = (Val3 != 0);
    markSettingsDirty();
    sendAdvSettingPacket();
    if (CurrentPage == PAGE_3PH_ADV_SET) {
      drawStepCard(ADV_COL1_X, ADV_ROW1_Y, ADV_CARD_W, ADV_CARD1_H, "Starting", SoftStartSec);
      drawStepCard(ADV_COL2_X, ADV_ROW1_Y, ADV_CARD_W, ADV_CARD1_H, "Braking", BrakingSec);
      drawVfControlCard();
    }
    return;
  }

  if (sscanf(Cmd, "CMD:CHOP:%d", &Val1) == 1) {
    SquareChopEnabled = (Val1 != 0);
    markSettingsDirty();
    if (Running1Ph) {
      send1PhControlPacket((Active1PhMode >= 1 && Active1PhMode <= 3) ? (Active1PhMode - 1) : -1);
    } else if (Running3Ph || Active3PhMode != MOD_3PH_NONE) {
      sendControlPacket((Active3PhMode >= 1 && Active3PhMode <= 4) ? (Active3PhMode - 1) : -1);
    } else if (Active1PhMode != MOD_1PH_NONE) {
      send1PhControlPacket((Active1PhMode >= 1 && Active1PhMode <= 3) ? (Active1PhMode - 1) : -1);
    } else {
      broadcastWebState();
    }
    int CurModIdx = getModPageIndex(CurrentPage);
    if (CurModIdx == 2 || CurModIdx == 3 || CurModIdx == 6) {
      drawModWaveform(CurModIdx);
      drawModSliders(CurModIdx);
    } else if (CurrentPage == PAGE_SCOPE) {
      drawScopePage();
    }
    return;
  }

  if (strcmp(Cmd, "CMD:RESET") == 0) {
    resetSettingsToDefault();
    renderCurrentPage();
    broadcastWebState();
  }
}

void onWebSocketEvent(uint8_t Num, WStype_t Type, uint8_t* Payload, size_t Length) {
  if (Type == WStype_CONNECTED) {
    char JsonBuf[512];
    buildStateJson(JsonBuf, sizeof(JsonBuf));
    webSocket.sendTXT(Num, JsonBuf);
  } else if (Type == WStype_TEXT && Length > 0 && Length < 96) {
    char CmdBuf[96];
    memcpy(CmdBuf, Payload, Length);
    CmdBuf[Length] = '\0';
    handleWebCommand(Num, CmdBuf);
  }
}

void setupWebServer() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP("Ga3fr_El3omda", "Ga3frEl3omda");
  delay(100);
  dnsServer.setErrorReplyCode(DNSReplyCode::NoError);
  dnsServer.start(53, "*", WiFi.softAPIP());
  MDNS.begin("ga3fr");
  Serial.print("AP IP: ");
  Serial.println(WiFi.softAPIP());

  auto servePortal = []() {
    webServer.send_P(200, "text/html", WEB_UI_HTML);
  };

  webServer.on("/", HTTP_GET, servePortal);
  webServer.on("/state", HTTP_GET, []() {
    char JsonBuf[512];
    buildStateJson(JsonBuf, sizeof(JsonBuf));
    webServer.send(200, "application/json", JsonBuf);
  });
  webServer.on("/cmd", HTTP_GET, []() {
    LastHttpErr[0] = '\0';
    if (webServer.hasArg("c")) {
      String C = webServer.arg("c");
      handleWebCommand(255, C.c_str());
    }
    if (LastHttpErr[0] != '\0') {
      char ErrBuf[96];
      snprintf(ErrBuf, sizeof(ErrBuf), "{\"errMsg\":\"%s\"}", LastHttpErr);
      webServer.send(200, "application/json", ErrBuf);
    } else {
      char JsonBuf[512];
      buildStateJson(JsonBuf, sizeof(JsonBuf));
      webServer.send(200, "application/json", JsonBuf);
    }
  });
  webServer.on("/generate_204", HTTP_GET, servePortal);
  webServer.on("/gen_204", HTTP_GET, servePortal);
  webServer.on("/canonical.html", HTTP_GET, servePortal);
  webServer.on("/success.txt", HTTP_GET, servePortal);
  webServer.on("/hotspot-detect.html", HTTP_GET, servePortal);
  webServer.on("/library/test/success.html", HTTP_GET, servePortal);
  webServer.on("/connecttest.txt", HTTP_GET, servePortal);
  webServer.on("/ncsi.txt", HTTP_GET, servePortal);
  webServer.on("/redirect", HTTP_GET, servePortal);
  webServer.on("/fwlink", HTTP_GET, servePortal);
  webServer.onNotFound(servePortal);
  webServer.on("/img/ga3fr.bmp", HTTP_GET, []() {
    sendBmpImage(Ga3fr_z, Ga3fr_z_len, Ga3fr_width, Ga3fr_height);
  });
  webServer.on("/img/title.bmp", HTTP_GET, []() {
    sendBmpImage(arabic_title_z, arabic_title_z_len, arabic_title_width, arabic_title_height);
  });
  webServer.on("/img/mohanad.bmp", HTTP_GET, []() {
    sendBmpImage(mohanad_img_z, mohanad_img_z_len, mohanad_width, mohanad_height);
  });
  webServer.on("/img/team.bmp", HTTP_GET, []() {
    sendBmpImage(team_img_z, team_img_z_len, team_width, team_height);
  });

  webServer.begin();
  webSocket.begin();
  webSocket.onEvent(onWebSocketEvent);
}

// =========================================================
// 17. التهيئة (Setup)
// =========================================================
void setup() {
  Serial.begin(115200);
  Serial2.begin(UART2_BAUD, SERIAL_8N1, UART2_RX_PIN, UART2_TX_PIN);
  LastUartPingTime = millis();
  loadSettingsFromEeprom();

  pinMode(T_CS_PIN, OUTPUT);
  digitalWrite(T_CS_PIN, HIGH);

  TftDisplay.init();
  TftDisplay.setRotation(1); // 480x320

  TouchSpi.begin(T_CLK_PIN, T_DO_PIN, T_DIN_PIN, T_CS_PIN);
  TouchScreen.begin(TouchSpi);
  TouchScreen.setRotation(1);

  // تسجيل شاشة الترحيب كأول صفحة في السجل وعرضها
  navigateTo(PAGE_WELCOME);
  setupWebServer();
}

// =========================================================
// 18. الحلقة الرئيسية (Loop)
// =========================================================
void updateSimulatedRamp() {
  if (ForceStart != 1 || UartConnected) return;

  static unsigned long LastSimMs    = 0;
  static float         SimGain      = 0.0f;
  static bool          PrevRunning  = false;
  static int           PrevDir      = 1;
  unsigned long        Now          = millis();

  bool AnyRunning = (Running3Ph || Running1Ph);
  bool StateChanged = (AnyRunning != PrevRunning) || (AnyRunning && PhaseDirection != PrevDir);
  if (AnyRunning && !PrevRunning) {
    LastSimMs       = Now;
    ReversingActive = false;
    if (SoftStartSec <= 0) {
      SimGain = 1.0f;
      RampPercent = 100;
      strcpy(RampStateText, "RUNNING");
    } else {
      strcpy(RampStateText, "STARTING");
    }
  } else if (!AnyRunning && PrevRunning) {
    LastSimMs       = Now;
    ReversingActive = false;
    if (BrakingSec <= 0 || SimGain <= 0.0f) {
      SimGain = 0.0f;
      RampPercent = 0;
      strcpy(RampStateText, "IDLE");
    } else {
      strcpy(RampStateText, "BRAKING");
    }
  } else if (AnyRunning && PhaseDirection != PrevDir) {
    LastSimMs = Now;
    if (BrakingSec > 0 || SoftStartSec > 0) {
      ReversingActive = true;
      strcpy(RampStateText, "REVERSING");
    }
  }
  PrevRunning = AnyRunning;
  PrevDir     = PhaseDirection;
  if (StateChanged) {
    updateNavBarStatusBanner();
    broadcastWebState();
  }

  if (Now - LastSimMs < 100UL) return;
  float Dt = (Now - LastSimMs) / 1000.0f;
  LastSimMs = Now;

  if (strcmp(RampStateText, "REVERSING") == 0) {
    SimGain = (BrakingSec <= 0) ? 0.0f : (SimGain - Dt / (float)BrakingSec);
    if (SimGain <= 0.0f) {
      SimGain = 0.0f;
      if (SoftStartSec > 0) {
        strcpy(RampStateText, "STARTING");
      } else {
        SimGain         = 1.0f;
        ReversingActive = false;
        strcpy(RampStateText, "RUNNING");
      }
    }
  } else if (strcmp(RampStateText, "STARTING") == 0) {
    SimGain = (SoftStartSec <= 0) ? 1.0f : (SimGain + Dt / (float)SoftStartSec);
    if (SimGain >= 1.0f) {
      SimGain         = 1.0f;
      ReversingActive = false;
      strcpy(RampStateText, "RUNNING");
    }
  } else if (strcmp(RampStateText, "BRAKING") == 0) {
    SimGain = (BrakingSec <= 0) ? 0.0f : (SimGain - Dt / (float)BrakingSec);
    if (SimGain <= 0.0f) {
      SimGain = 0.0f;
      strcpy(RampStateText, "IDLE");
    }
  } else {
    return;
  }

  RampPercent = constrain((int)roundf(SimGain * 100.0f), 0, 100);
  updateNavBarStatusBanner();
  if (CurrentPage == PAGE_3PH_SETTING || CurrentPage == PAGE_1PH_SETTING) {
    updateSettingRampStatus();
  }
  broadcastWebState();
}

void loop() {
  dnsServer.processNextRequest();
  webServer.handleClient();
  webSocket.loop();
  processUartRx();
  updateUartLinkStatus();
  processPendingEepromSave();
  updateSimulatedRamp();

  if (NavNoticeExpireMs > 0 && millis() >= NavNoticeExpireMs) {
    NavNoticeExpireMs = 0;
    updateNavBarStatusBanner();
  }

  if (ToastActive && millis() >= ToastExpireMs) {
    ToastActive = false;
    if (CurrentPage == PAGE_MAIN) {
      drawActiveModeContent();
    } else {
      renderCurrentPage();
    }
  }

  if (CurrentPage == PAGE_TEAM && (millis() - LastTeamRotateMs >= 3000UL)) {
    LastTeamRotateMs = millis();
    TeamPairIdx = (TeamPairIdx + 1) % 4;
    drawTeamNamesStrip();
  }

  uint16_t TouchX = 0, TouchY = 0;

  if (getTouchPoint(&TouchX, &TouchY)) {
    int ActiveModIdx = getModPageIndex(CurrentPage);
    bool IsSettingSlider = (TouchY >= SET_SLIDER_Y) &&
                           ((CurrentPage == PAGE_3PH_SETTING && TouchX <= (SET_SLIDER_X + SET_SLIDER_W)) ||
                            (CurrentPage == PAGE_1PH_SETTING && TouchX <= (SCREEN_W - 12)));
    unsigned long TouchCooldown = ((ActiveModIdx >= 0 && TouchY >= MOD_SLIDER_Y) || IsSettingSlider) ? 45 : 250;

    if (millis() - LastTouchTime > TouchCooldown) {
      LastTouchTime = millis();

      // ---------------------------------------------------
      // أ. التعامل مع التاتش في شاشة الترحيب (Ga3fr Home)
      // ---------------------------------------------------
      if (CurrentPage == PAGE_WELCOME) {
        if (TouchX >= SURPRISE_BTN_X && TouchX <= (SURPRISE_BTN_X + SURPRISE_BTN_W) &&
            TouchY >= SURPRISE_BTN_Y && TouchY <= (SURPRISE_BTN_Y + SURPRISE_BTN_H)) {
          TftDisplay.fillRoundRect(SURPRISE_BTN_X, SURPRISE_BTN_Y, SURPRISE_BTN_W, SURPRISE_BTN_H, SURPRISE_BTN_R, THEME_WHITE);
          delay(120);
          navigateTo(PAGE_SURPRISE);
        } else if (TouchX >= JOIN_BTN_X && TouchX <= (JOIN_BTN_X + JOIN_BTN_W) &&
                   TouchY >= JOIN_BTN_Y && TouchY <= (JOIN_BTN_Y + JOIN_BTN_H)) {

          TftDisplay.fillRoundRect(JOIN_BTN_X, JOIN_BTN_Y, JOIN_BTN_W, JOIN_BTN_H, JOIN_BTN_R, THEME_SKY_BLUE);
          delay(120);

          navigateTo(PAGE_MAIN);
        }
      }
      // ---------------------------------------------------
      // ب. التعامل مع التاتش في الصفحة الرئيسية (وما يليها)
      // ---------------------------------------------------
      else {
        // 1. فحص الضغط على أيقونة Home (بمنطقة لمس موسعة ومريحة)
        if (TouchX >= HOME_HIT_X1 && TouchX <= HOME_HIT_X2 &&
            TouchY >= HOME_HIT_Y1 && TouchY <= HOME_HIT_Y2) {
          // تأثير بصري سريع عند اللمس
          TftDisplay.fillRoundRect(HOME_BTN_X, HOME_BTN_Y, HOME_BTN_W, HOME_BTN_H, 8, THEME_WHITE);
          delay(90);
          navigateTo(PAGE_WELCOME);
          return;
        }

        // 2. فحص الضغط على أزرار Back و Forward في شريط التنقل
        if (TouchY <= (NAVBAR_H + 6)) {
          // زرار Back (<)
          if (TouchX >= (BACK_BTN_X - 4) && TouchX <= (BACK_BTN_X + NAV_BTN_W + 2) &&
              TouchY >= 0 && TouchY <= (NAVBAR_H + 6)) {
            goBack();
            return;
          }
          // زرار Forward (>)
          if (TouchX >= (FWD_BTN_X - 2) && TouchX <= (FWD_BTN_X + NAV_BTN_W + 4) &&
              TouchY >= 0 && TouchY <= (NAVBAR_H + 6)) {
            goForward();
            return;
          }
          // زرار الترس في صفحات الـ Setting
          if ((CurrentPage == PAGE_3PH_SETTING || CurrentPage == PAGE_1PH_SETTING) &&
              TouchX >= 368 && TouchX <= 414 &&
              TouchY >= 0 && TouchY <= (NAVBAR_H + 6)) {
            navigateTo(PAGE_3PH_ADV_SET);
            return;
          }
          // زرار Meet the Team في صفحة Surprise
          if (CurrentPage == PAGE_SURPRISE &&
              TouchX >= 296 && TouchX <= 415 &&
              TouchY >= 0 && TouchY <= (NAVBAR_H + 6)) {
            navigateTo(PAGE_TEAM);
            return;
          }
        }

        // 3B. زرار تفعيل/إلغاء تأثير Mod و Fsw في صفحات الـ Square
        if ((ActiveModIdx == 2 || ActiveModIdx == 3 || ActiveModIdx == 6) &&
            TouchX >= 336 && TouchX <= 466 && TouchY >= 50 && TouchY <= 86) {
          SquareChopEnabled = !SquareChopEnabled;
          markSettingsDirty();
          bool SentPkt = false;
          if (ActiveModIdx <= 3) {
            if (Active3PhMode == (ThreePhaseSubMode)(ActiveModIdx + 1) && !Running1Ph) {
              sendControlPacket(ActiveModIdx);
              SentPkt = true;
            }
          } else {
            if (Active1PhMode == (SinglePhaseSubMode)(ActiveModIdx - 3) && !Running3Ph) {
              send1PhControlPacket(ActiveModIdx - 4);
              SentPkt = true;
            }
          }
          if (!SentPkt) broadcastWebState();
          drawModWaveform(ActiveModIdx);
          drawModSliders(ActiveModIdx);
          return;
        }

        // 4. فحص السلايدرز داخل صفحات المودات (3Ph و 1Ph)
        if (ActiveModIdx >= 0 && TouchY >= (MOD_SLIDER_Y - 6) && TouchY <= (MOD_SLIDER_Y + MOD_SLIDER_H)) {
          if ((ActiveModIdx == 2 || ActiveModIdx == 3 || ActiveModIdx == 6) && !SquareChopEnabled) {
            return; // السلايدرز مقفولة في وضع Pure Square (PWM: OFF)
          }
          ThreePhaseConfig& Cfg = getModConfig(ActiveModIdx);
          bool Changed = false;

          if (TouchX <= (MOD_SLIDER1_X + MOD_SLIDER_W + 6)) {
            int TrackX = MOD_SLIDER1_X + MOD_TRACK_PAD;
            int NewMod = map(constrain((int)TouchX, TrackX, TrackX + MOD_TRACK_W), TrackX, TrackX + MOD_TRACK_W, 0, 100);
            if (NewMod != Cfg.ModIndex) {
              Cfg.ModIndex = NewMod;
              Changed = true;
            }
          } else if (TouchX >= MOD_SLIDER2_X && TouchX <= (MOD_SLIDER2_X + MOD_SLIDER_W)) {
            int TrackX = MOD_SLIDER2_X + MOD_TRACK_PAD;
            long RawFreq = map(constrain((int)TouchX, TrackX, TrackX + MOD_TRACK_W), TrackX, TrackX + MOD_TRACK_W, 100, 60000);
            long NewFreq = ((RawFreq + 50) / 100) * 100;
            NewFreq = constrain(NewFreq, 100L, 60000L);
            if (NewFreq != Cfg.SwitchFreqHz) {
              Cfg.SwitchFreqHz = NewFreq;
              Changed = true;
            }
          }

          if (Changed) {
            markSettingsDirty();
            if (ActiveModIdx <= 3) {
              if (Active3PhMode == (ThreePhaseSubMode)(ActiveModIdx + 1) && !Running1Ph) {
                sendControlPacket(ActiveModIdx);
              }
            } else {
              if (Active1PhMode == (SinglePhaseSubMode)(ActiveModIdx - 3) && !Running3Ph) {
                send1PhControlPacket(ActiveModIdx - 4);
              }
            }
            drawModSliders(ActiveModIdx);
            drawModWaveform(ActiveModIdx);
          }
          return;
        }

        // 4B. فحص التاتش في صفحة إعدادات الـ 3-Phase
        if (CurrentPage == PAGE_3PH_SETTING) {
          if (TouchX <= (SET_SLIDER_X + SET_SLIDER_W + 6) &&
              TouchY >= (SET_SLIDER_Y - 6) && TouchY <= (SET_SLIDER_Y + SET_SLIDER_H)) {
            int TrackX = SET_SLIDER_X + SET_TRACK_PAD;
            int NewOutFreq = map(constrain((int)TouchX, TrackX, TrackX + SET_TRACK_W), TrackX, TrackX + SET_TRACK_W, 1, 200);
            if (NewOutFreq != OutputFreqHz) {
              OutputFreqHz = NewOutFreq;
              markSettingsDirty();
              sendSettingPacket();
              drawSettingSlider();
              drawSettingWaveform();
            }
            return;
          }

          if (TouchX >= SET_REV_X && TouchX <= (SET_REV_X + SET_REV_W) &&
              TouchY >= SET_REV_Y && TouchY <= (SET_REV_Y + SET_REV_H)) {
            PhaseDirection = (PhaseDirection == 1) ? -1 : 1;
            markSettingsDirty();
            sendSettingPacket();
            drawPhaseSequenceCard();
            drawReverseButton();
            drawSettingWaveform();
            return;
          }
        }

        // 4B2. فحص التاتش في صفحة إعدادات الـ 1-Phase
        if (CurrentPage == PAGE_1PH_SETTING) {
          int FullW = SCREEN_W - 24;
          if (TouchX >= SET_SLIDER_X && TouchX <= (SET_SLIDER_X + FullW) &&
              TouchY >= (SET_SLIDER_Y - 6) && TouchY <= (SET_SLIDER_Y + SET_SLIDER_H)) {
            int TrackX = SET_SLIDER_X + SET_TRACK_PAD;
            int TrackW = FullW - (SET_TRACK_PAD * 2);
            int NewOutFreq = map(constrain((int)TouchX, TrackX, TrackX + TrackW), TrackX, TrackX + TrackW, 1, 200);
            if (NewOutFreq != OutputFreqHz) {
              OutputFreqHz = NewOutFreq;
              markSettingsDirty();
              sendSettingPacket();
              draw1PhSettingSlider();
              draw1PhSettingWaveform();
            }
            return;
          }
        }

        // 4C. فحص التاتش في صفحة الإعدادات المتقدمة (أيقونة الترس)
        if (CurrentPage == PAGE_3PH_ADV_SET) {
          if (TouchY >= (ADV_ROW1_Y + 46) && TouchY <= (ADV_ROW1_Y + ADV_CARD1_H)) {
            if (TouchX >= ADV_COL1_X && TouchX <= (ADV_COL1_X + 80)) {
              if (SoftStartSec > 0) {
                SoftStartSec--;
                markSettingsDirty();
                sendAdvSettingPacket();
                drawStepCard(ADV_COL1_X, ADV_ROW1_Y, ADV_CARD_W, ADV_CARD1_H, "Starting", SoftStartSec);
              }
              return;
            }
            if (TouchX >= (ADV_COL1_X + ADV_CARD_W - 80) && TouchX <= (ADV_COL1_X + ADV_CARD_W)) {
              if (SoftStartSec < 10) {
                SoftStartSec++;
                markSettingsDirty();
                sendAdvSettingPacket();
                drawStepCard(ADV_COL1_X, ADV_ROW1_Y, ADV_CARD_W, ADV_CARD1_H, "Starting", SoftStartSec);
              }
              return;
            }
            if (TouchX >= ADV_COL2_X && TouchX <= (ADV_COL2_X + 80)) {
              if (BrakingSec > 0) {
                BrakingSec--;
                markSettingsDirty();
                sendAdvSettingPacket();
                drawStepCard(ADV_COL2_X, ADV_ROW1_Y, ADV_CARD_W, ADV_CARD1_H, "Braking", BrakingSec);
              }
              return;
            }
            if (TouchX >= (ADV_COL2_X + ADV_CARD_W - 80) && TouchX <= (ADV_COL2_X + ADV_CARD_W)) {
              if (BrakingSec < 10) {
                BrakingSec++;
                markSettingsDirty();
                sendAdvSettingPacket();
                drawStepCard(ADV_COL2_X, ADV_ROW1_Y, ADV_CARD_W, ADV_CARD1_H, "Braking", BrakingSec);
              }
              return;
            }
          }

          if (TouchY >= ADV_ROW2_Y && TouchY <= (ADV_ROW2_Y + ADV_CARD2_H)) {
            if (TouchX >= ADV_COL1_X && TouchX <= (ADV_COL1_X + ADV_CARD_W)) {
              VfModeEnabled = !VfModeEnabled;
              markSettingsDirty();
              sendAdvSettingPacket();
              drawVfControlCard();
              return;
            }
            if (TouchX >= ADV_COL2_X && TouchX <= (ADV_COL2_X + ADV_CARD_W)) {
              resetSettingsToDefault();
              draw3PhAdvSettingPage();
              return;
            }
          }
        }

        // 3. فحص الضغط داخل الصفحة الرئيسية
        if (CurrentPage == PAGE_MAIN) {
          int MeasRadius = (CurrentMode == MODE_MEASUREMENTS) ? CIRCLE_R_ACTIVE : CIRCLE_R_INACTIVE;
          int ThreePhRadius = (CurrentMode == MODE_THREE_PHASE) ? CIRCLE_R_ACTIVE : CIRCLE_R_INACTIVE;
          int SinglePhRadius = (CurrentMode == MODE_SINGLE_PHASE) ? CIRCLE_R_ACTIVE : CIRCLE_R_INACTIVE;

          if (isTouchInCircle(TouchX, TouchY, CIRCLE_X, BTN_MEAS_Y, MeasRadius)) {
            CurrentMode = MODE_MEASUREMENTS;
            drawModeCircles();
            drawActiveModeContent();
          }
          else if (isTouchInCircle(TouchX, TouchY, CIRCLE_X, BTN_3PH_Y, ThreePhRadius)) {
            CurrentMode = MODE_THREE_PHASE;
            drawModeCircles();
            drawActiveModeContent();
          }
          else if (isTouchInCircle(TouchX, TouchY, CIRCLE_X, BTN_1PH_Y, SinglePhRadius)) {
            CurrentMode = MODE_SINGLE_PHASE;
            drawModeCircles();
            drawActiveModeContent();
          }
          else if (CurrentMode == MODE_MEASUREMENTS &&
                   TouchX >= SCOPE_BTN_X && TouchX <= (SCOPE_BTN_X + SCOPE_BTN_W) &&
                   TouchY >= SCOPE_BTN_Y && TouchY <= (SCOPE_BTN_Y + SCOPE_BTN_H)) {
            TftDisplay.fillRoundRect(SCOPE_BTN_X, SCOPE_BTN_Y, SCOPE_BTN_W, SCOPE_BTN_H, SCOPE_BTN_R, THEME_SKY_BLUE);
            delay(100);
            navigateTo(PAGE_SCOPE);
          }
          else if (CurrentMode == MODE_THREE_PHASE) {
            int Col1X = CONTENT_X;
            int Col2X = CONTENT_X + MEAS_CARD_W + MEAS_CARD_GAP;

            if (TouchX >= Col1X && TouchX <= (Col1X + MEAS_CARD_W) &&
                TouchY >= SCOPE_BTN_Y && TouchY <= (SCOPE_BTN_Y + SCOPE_BTN_H)) {
              TftDisplay.fillRoundRect(Col1X, SCOPE_BTN_Y, MEAS_CARD_W, SCOPE_BTN_H, SCOPE_BTN_R, THEME_SKY_BLUE);
              delay(100);
              navigateTo(PAGE_3PH_SETTING);
            } else if (TouchX >= Col2X && TouchX <= (Col2X + MEAS_CARD_W) &&
                       TouchY >= SCOPE_BTN_Y && TouchY <= (SCOPE_BTN_H + SCOPE_BTN_Y)) {
              if (!Running3Ph) {
                if (Running1Ph) {
                  showErrorToast("Stop 1-Phase First");
                } else if (Active3PhMode == MOD_3PH_NONE) {
                  showErrorToast("Select a Mode");
                } else if (ForceStart != 1 && !UartConnected) {
                  showErrorToast("UART Disconnected");
                } else if (ForceStart != 1 && RemoteUsbMode) {
                  showErrorToast("In USB Mode");
                } else if (ForceStart != 1 && RemoteSysError) {
                  showErrorToast("System Fault");
                } else {
                  Running3Ph = true;
                  sendControlPacket((Active3PhMode >= 1 && Active3PhMode <= 4) ? (Active3PhMode - 1) : -1);
                  drawThreePhaseBottomButtons();
                }
              } else {
                Running3Ph = false;
                sendControlPacket((Active3PhMode >= 1 && Active3PhMode <= 4) ? (Active3PhMode - 1) : -1);
                drawThreePhaseBottomButtons();
              }
            } else {
              int Row1Y = CONTENT_Y;
              int Row2Y = CONTENT_Y + MEAS_CARD_H + MEAS_CARD_GAP;

              struct ThreePhCardHit {
                int X;
                int Y;
                ThreePhaseSubMode Mode;
                PageID TargetPage;
              };

              ThreePhCardHit Cards[4] = {
                { Col1X, Row1Y, MOD_3PH_SVM,   PAGE_3PH_SVM   },
                { Col2X, Row1Y, MOD_3PH_SPWM,  PAGE_3PH_SPWM  },
                { Col1X, Row2Y, MOD_3PH_SQ180, PAGE_3PH_SQ180 },
                { Col2X, Row2Y, MOD_3PH_SQ120, PAGE_3PH_SQ120 }
              };

              for (int Index = 0; Index < 4; Index++) {
                if (TouchX >= Cards[Index].X && TouchX <= (Cards[Index].X + MEAS_CARD_W) &&
                    TouchY >= Cards[Index].Y && TouchY <= (Cards[Index].Y + MEAS_CARD_H)) {
                  // تغيير المود عند الضغط على مساحة التوجل سويتش نفسها فقط
                  if (TouchX >= (Cards[Index].X + 14) && TouchX <= (Cards[Index].X + 98) &&
                      TouchY >= (Cards[Index].Y + 54) && TouchY <= (Cards[Index].Y + 80)) {
                    Active3PhMode = (Active3PhMode == Cards[Index].Mode) ? MOD_3PH_NONE : Cards[Index].Mode;
                    if (Active3PhMode == MOD_3PH_NONE) {
                      Running3Ph = false;
                    }
                    markSettingsDirty();
                    if (!Running1Ph) {
                      sendControlPacket((Active3PhMode >= 1 && Active3PhMode <= 4) ? (Active3PhMode - 1) : -1);
                    }
                    drawThreePhaseCards();
                  } else if (TouchX >= (Cards[Index].X + MEAS_CARD_W - 38) && TouchX <= (Cards[Index].X + MEAS_CARD_W - 8) &&
                             TouchY >= (Cards[Index].Y + 54) && TouchY <= (Cards[Index].Y + 80)) {
                    // فتح صفحة المود عند الضغط على مساحة السهم الأبيض على اليمين فقط
                    navigateTo(Cards[Index].TargetPage);
                  }
                  break;
                }
              }
            }
          }
          else if (CurrentMode == MODE_SINGLE_PHASE) {
            int Col1X = CONTENT_X;
            int Col2X = CONTENT_X + MEAS_CARD_W + MEAS_CARD_GAP;
            int Row1Y = CONTENT_Y;
            int Row2Y = CONTENT_Y + MEAS_CARD_H + MEAS_CARD_GAP;

            if (TouchX >= Col1X && TouchX <= (Col1X + MEAS_CARD_W) &&
                TouchY >= SCOPE_BTN_Y && TouchY <= (SCOPE_BTN_Y + SCOPE_BTN_H)) {
              TftDisplay.fillRoundRect(Col1X, SCOPE_BTN_Y, MEAS_CARD_W, SCOPE_BTN_H, SCOPE_BTN_R, THEME_SKY_BLUE);
              delay(100);
              navigateTo(PAGE_1PH_SETTING);
            } else if (TouchX >= Col2X && TouchX <= (Col2X + MEAS_CARD_W) &&
                       TouchY >= SCOPE_BTN_Y && TouchY <= (SCOPE_BTN_H + SCOPE_BTN_Y)) {
              if (!Running1Ph) {
                if (Running3Ph) {
                  showErrorToast("Stop 3-Phase First");
                } else if (Active1PhMode == MOD_1PH_NONE) {
                  showErrorToast("Select 1Ph Mode");
                } else if (SinglePhMask == 0) {
                  showErrorToast("Select 1 or 2 Ph");
                } else if (ForceStart != 1 && !UartConnected) {
                  showErrorToast("UART Disconnected");
                } else if (ForceStart != 1 && RemoteUsbMode) {
                  showErrorToast("In USB Mode");
                } else if (ForceStart != 1 && RemoteSysError) {
                  showErrorToast("System Fault");
                } else {
                  Running1Ph = true;
                  send1PhControlPacket((Active1PhMode >= 1 && Active1PhMode <= 3) ? (Active1PhMode - 1) : -1);
                  drawSinglePhaseBottomButtons();
                }
              } else {
                Running1Ph = false;
                send1PhControlPacket((Active1PhMode >= 1 && Active1PhMode <= 3) ? (Active1PhMode - 1) : -1);
                drawSinglePhaseBottomButtons();
              }
            } else if (TouchX >= Col1X && TouchX <= (Col1X + MEAS_CARD_W) &&
                       TouchY >= Row2Y && TouchY <= (Row2Y + MEAS_CARD_H)) {
              // كارد Phase (اختيار A / B / C بحد أقصى فازتين، ومقفل أثناء التشغيل)
              if (Running1Ph) {
                showErrorToast("Stop System First");
              } else if (TouchY >= (Row2Y + 36)) {
                int ColStep = MEAS_CARD_W / 3;
                int PhIdx = constrain((int)(TouchX - Col1X) / ColStep, 0, 2);
                bool IsSelected = (SinglePhMask & (1 << PhIdx)) != 0;
                if (IsSelected) {
                  SinglePhMask &= ~(1 << PhIdx);
                  markSettingsDirty();
                  drawSinglePhaseSelectorCard(Col1X, Row2Y, MEAS_CARD_W, MEAS_CARD_H);
                  broadcastWebState();
                } else {
                  int Count = ((SinglePhMask & 1) ? 1 : 0) + ((SinglePhMask & 2) ? 1 : 0) + ((SinglePhMask & 4) ? 1 : 0);
                  if (Count >= 2) {
                    showErrorToast("Max 2 Phases");
                  } else {
                    SinglePhMask |= (1 << PhIdx);
                    markSettingsDirty();
                    drawSinglePhaseSelectorCard(Col1X, Row2Y, MEAS_CARD_W, MEAS_CARD_H);
                    broadcastWebState();
                  }
                }
              }
            } else {
              struct SinglePhCardHit {
                int X;
                int Y;
                SinglePhaseSubMode Mode;
                PageID TargetPage;
              };

              SinglePhCardHit Cards1Ph[3] = {
                { Col1X, Row1Y, MOD_1PH_SPWM,     PAGE_1PH_SPWM     },
                { Col2X, Row1Y, MOD_1PH_UNIPOLAR, PAGE_1PH_UNIPOLAR },
                { Col2X, Row2Y, MOD_1PH_SQUARE,   PAGE_1PH_SQUARE   }
              };

              for (int Index = 0; Index < 3; Index++) {
                if (TouchX >= Cards1Ph[Index].X && TouchX <= (Cards1Ph[Index].X + MEAS_CARD_W) &&
                    TouchY >= Cards1Ph[Index].Y && TouchY <= (Cards1Ph[Index].Y + MEAS_CARD_H)) {
                  if (TouchX >= (Cards1Ph[Index].X + 14) && TouchX <= (Cards1Ph[Index].X + 98) &&
                      TouchY >= (Cards1Ph[Index].Y + 54) && TouchY <= (Cards1Ph[Index].Y + 80)) {
                    Active1PhMode = (Active1PhMode == Cards1Ph[Index].Mode) ? MOD_1PH_NONE : Cards1Ph[Index].Mode;
                    if (Active1PhMode == MOD_1PH_NONE) {
                      Running1Ph = false;
                    }
                    markSettingsDirty();
                    if (!Running3Ph) {
                      send1PhControlPacket((Active1PhMode >= 1 && Active1PhMode <= 3) ? (Active1PhMode - 1) : -1);
                    }
                    drawSinglePhaseCards();
                  } else if (TouchX >= (Cards1Ph[Index].X + MEAS_CARD_W - 38) && TouchX <= (Cards1Ph[Index].X + MEAS_CARD_W - 8) &&
                             TouchY >= (Cards1Ph[Index].Y + 54) && TouchY <= (Cards1Ph[Index].Y + 80)) {
                    navigateTo(Cards1Ph[Index].TargetPage);
                  }
                  break;
                }
              }
            }
          }
        }
      }
    }
  }
}