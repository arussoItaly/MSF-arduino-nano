#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <TimeLib.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

unsigned long timeAcquisizione = 0;
bool ricevitoreAttivo = false;
unsigned long startMSF = 0;

const byte PULSE_ACTIVE_STATE = HIGH;

volatile unsigned long isrPulseStart = 0;
volatile unsigned long isrPulseDur = 0;
volatile unsigned long isrLastEdge = 0;
volatile bool isrInPulse = false;
volatile bool isrNewPulse = false;

byte bitA[60];
byte bitB[60];

int secondCount = 0;
bool frameSynced = false;

unsigned long lastSecondStartMs = 0;
unsigned long lastPulseEndMs = 0;
unsigned long lastMeasuredDuration = 0;
unsigned long lastDeltaMs = 0;

tmElements_t lastSyncDateTime;

uint8_t ora;
uint8_t minuto;
uint8_t giorno;
uint8_t mese;
unsigned int anno;
uint8_t giornoSettimana;

bool oraSolare = false;

uint8_t n = 0;

// =====================================================================
// CONFIGURAZIONI
// =====================================================================
const byte MSF_PIN = 2;
const byte PON = 8;

const byte LED_MSF = 3;
const byte PIN_BOTTONE = 9;

#define RTC_ON 0

const int8_t SHIFT_GMT = 1;

bool blinkLedSyncMSF = true;

bool gestioneStandByRicevitore = false;

const uint8_t numeroMinutiRefreshMSF = 60;

bool mostraFlagOraSolare = true;
bool mostraGiornoMeseAnnoSyncMSF = false;
bool mostraNomeMeseCorrente = true;

uint8_t luminositaDisplay = 1;

// Configurazione resistenza di carico per power bank
#define PIN_RESISTENZA 7

const unsigned long ON_TIME = 400;
const unsigned long OFF_TIME = 600;

unsigned long lastToggle = 0;
bool loadState = false;
bool usaResistenza = false;

bool centraOra = true;
bool centraData = true;
bool centraGiornoSettimana = true;

bool bottone_StatoeStabile = HIGH;
bool bottone_ultimaLettura = HIGH;

unsigned long bottone_tempoCambio = 0;
const unsigned long bottone_debounce = 30;

static uint8_t ultimoSecondoMostrato = 255;

const int RTC_DAT = 5;
const int RTC_CLK = 4;
const int RTC_RST = 6;

// =====================================================================

const char m0[] PROGMEM = "Gennaio";
const char m1[] PROGMEM = "Febbraio";
const char m2[] PROGMEM = "Marzo";
const char m3[] PROGMEM = "Aprile";
const char m4[] PROGMEM = "Maggio";
const char m5[] PROGMEM = "Giugno";
const char m6[] PROGMEM = "Luglio";
const char m7[] PROGMEM = "Agosto";
const char m8[] PROGMEM = "Settembre";
const char m9[] PROGMEM = "Ottobre";
const char m10[] PROGMEM = "Novembre";
const char m11[] PROGMEM = "Dicembre";

const char *const mesiPROGMEM[] PROGMEM = {
  m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11
};

const char g0[] PROGMEM = "Domenica";
const char g1[] PROGMEM = "Luned\x8D";
const char g2[] PROGMEM = "Marted\x8D";
const char g3[] PROGMEM = "Mercoled\x8D";
const char g4[] PROGMEM = "Gioved\x8D";
const char g5[] PROGMEM = "Venerd\x8D";
const char g6[] PROGMEM = "Sabato";

const char *const giorniPROGMEM[] PROGMEM = {
  g0, g1, g2, g3, g4, g5, g6
};

#if RTC_ON

#include <ThreeWire.h>
#include <RtcDS1302.h>

ThreeWire myWire(RTC_DAT, RTC_CLK, RTC_RST);
RtcDS1302<ThreeWire> Rtc(myWire);

#endif

void onMsfChange() {

  unsigned long now = millis();

  bool active = (digitalRead(MSF_PIN) == PULSE_ACTIVE_STATE);

  if (active) {

    if (!isrInPulse && (now - isrLastEdge > 25)) {

      isrInPulse = true;
      isrPulseStart = now;

      if (blinkLedSyncMSF && LED_MSF > 0)
        digitalWrite(LED_MSF, HIGH);
    }

  }
  else {

    if (isrInPulse) {

      unsigned long dur = now - isrPulseStart;

      if (dur >= 45) {

        isrInPulse = false;
        isrLastEdge = now;
        isrPulseDur = dur;
        isrNewPulse = true;

        if (blinkLedSyncMSF && LED_MSF > 0)
          digitalWrite(LED_MSF, LOW);

      }
      else {

        isrInPulse = false;

        if (blinkLedSyncMSF && LED_MSF > 0)
          digitalWrite(LED_MSF, LOW);
      }
    }
  }
}

void resetSync() {

  frameSynced = false;
  secondCount = 0;

  memset(bitA, 0, sizeof(bitA));
  memset(bitB, 0, sizeof(bitB));
}

byte bcdToDec(byte bcd) {

  return ((bcd / 16) * 10) +
         (bcd % 16);
}

bool checkOddParity(
  int startIdx,
  int endIdx,
  byte parityBit
) {

  byte ones = parityBit & 0x01;

  for (int i = startIdx; i <= endIdx; i++)
    ones += (bitA[i] & 0x01);

  return (ones % 2) == 1;
}

void decodeMSF() {

  bool yearOk = checkOddParity(17, 24, bitB[54]);

  bool dateOk = checkOddParity(25, 35, bitB[55]);

  bool dowOk = checkOddParity(36, 38, bitB[56]);

  bool timeOk = checkOddParity(39, 51, bitB[57]);

  if (!yearOk ||
      !dateOk ||
      !dowOk ||
      !timeOk) {

    return;
  }

  byte rawYear = 0;
  byte rawMonth = 0;
  byte rawDay = 0;
  byte rawHour = 0;
  byte rawMin = 0;
  byte rawWeekDay = 0;

  for (int i = 17; i <= 24; i++)
    rawYear = (rawYear << 1) | (bitA[i] & 0x01);

  for (int i = 25; i <= 29; i++)
    rawMonth = (rawMonth << 1) | (bitA[i] & 0x01);

  for (int i = 30; i <= 35; i++)
    rawDay = (rawDay << 1) | (bitA[i] & 0x01);

  for (int i = 36; i <= 38; i++)
    rawWeekDay = (rawWeekDay << 1) | (bitA[i] & 0x01);

  for (int i = 39; i <= 44; i++)
    rawHour = (rawHour << 1) | (bitA[i] & 0x01);

  for (int i = 45; i <= 51; i++)
    rawMin = (rawMin << 1) | (bitA[i] & 0x01);

  byte y = bcdToDec(rawYear);

  byte m = bcdToDec(rawMonth);

  byte d = bcdToDec(rawDay);

  byte h = bcdToDec(rawHour);

  byte mn = bcdToDec(rawMin);

  byte wd = bcdToDec(rawWeekDay);

  if (m >= 1 &&
      m <= 12 &&
      d >= 1 &&
      d <= 31 &&
      h < 24 &&
      mn < 60 &&
      wd <= 6) {

    setTime(
      h,
      mn,
      0,
      d,
      m,
      2000 + y
    );

    time_t localTime = now() + ((long)SHIFT_GMT * 3600L);

    setTime(localTime);

    ora = hour(localTime);
    minuto = minute(localTime);

    giorno = day(localTime);
    mese = month(localTime);
    anno = year(localTime);

    giornoSettimana = (weekday(localTime) + 6) % 7;

    oraSolare = (bitB[58] & 0x01) != 0;

    breakTime(localTime, lastSyncDateTime);

#if RTC_ON
    aggiornaRTC(giorno, mese, anno, ora, minuto, 0);
#endif

    timeAcquisizione = millis();

    if (gestioneStandByRicevitore)
      spegniRicevitore();
  }
}

void processPulse(
  unsigned long startTime,
  unsigned long dur
) {

  if (dur >= 400 &&
      dur <= 600) {

    if (frameSynced &&
        (secondCount == 59 ||
         secondCount == 60)) {

      decodeMSF();
    }

    lastDeltaMs = startTime - lastSecondStartMs;

    secondCount = 0;

    frameSynced = true;

    lastSecondStartMs = startTime;

    return;
  }

  if (frameSynced) {

    unsigned long sinceLastSec = startTime - lastSecondStartMs;

    lastDeltaMs = sinceLastSec;

    if (sinceLastSec >= 150 &&
        sinceLastSec <= 400) {

      if (secondCount < 60 &&
          dur >= 50 &&
          dur <= 180) {

        bitB[secondCount] = 1;
      }

      return;
    }

    if (sinceLastSec >= 750 &&
        sinceLastSec <= 1350) {

      secondCount++;

      lastSecondStartMs = startTime;

      if (secondCount > 60) {

        resetSync();

        return;
      }

      if (secondCount < 60) {

        if (dur >= 50 &&
            dur <= 170) {

          bitA[secondCount] = 0;
          bitB[secondCount] = 0;

        }
        else if (dur > 170 &&
                 dur <= 380) {

          bitA[secondCount] = 1;

          bitB[secondCount] =
            (dur >= 260) ? 1 : 0;

        }
        else {

          resetSync();
        }
      }

    }

    else if (sinceLastSec > 1350) {

      resetSync();
    }
  }
}

void setup() {

  pinMode(MSF_PIN, INPUT);

  if (blinkLedSyncMSF && LED_MSF > 0)
    pinMode(LED_MSF, OUTPUT);

  Wire.begin();
  Wire.setClock(400000);

  if (!display.begin(
        SSD1306_SWITCHCAPVCC,
        0x3C)) {

    while (1);
  }

  display.ssd1306_command(
    SSD1306_SETCONTRAST
  );

  display.ssd1306_command(
    luminositaDisplay
  );

  display.clearDisplay();

  display.setCursor(0, 0);

  display.setTextColor(
    SSD1306_WHITE
  );

  display.setTextSize(1);

  display.println(
    "Sincronizzazione"
  );

  display.println();

  display.println("MSF");

  display.display();

  lastSyncDateTime = {0};

#if RTC_ON

  Rtc.Begin();

  RtcDateTime compiled =
    RtcDateTime(
      __DATE__,
      __TIME__
    );

  if (!Rtc.IsDateTimeValid())
    Rtc.SetDateTime(compiled);

  if (Rtc.GetIsWriteProtected())
    Rtc.SetIsWriteProtected(false);

  if (!Rtc.GetIsRunning())
    Rtc.SetIsRunning(true);

#endif

  accendiRicevitore();

  if (usaResistenza) {

    pinMode(
      PIN_RESISTENZA,
      OUTPUT
    );

    digitalWrite(
      PIN_RESISTENZA,
      LOW
    );
  }

  if (PIN_BOTTONE > 0)
    pinMode(
      PIN_BOTTONE,
      INPUT_PULLUP
    );

  attachInterrupt(
    digitalPinToInterrupt(MSF_PIN),
    onMsfChange,
    CHANGE
  );

  resetSync();
}

void loop() {

  unsigned long adesso = millis();

  if (usaResistenza) {

    if (loadState &&
        (adesso - lastToggle > ON_TIME)) {

      digitalWrite(
        PIN_RESISTENZA,
        LOW
      );

      loadState = false;

      lastToggle = adesso;

    }

    else if (!loadState &&
             (adesso - lastToggle >=
              OFF_TIME)) {

      digitalWrite(
        PIN_RESISTENZA,
        HIGH
      );

      loadState = true;

      lastToggle = adesso;
    }
  }

  if (gestioneStandByRicevitore &&
      !ricevitoreAttivo &&
      adesso - timeAcquisizione >=
      (unsigned long)
      numeroMinutiRefreshMSF *
      60UL *
      1000UL) {

    accendiRicevitore();
  }

  if (isrNewPulse) {

    noInterrupts();

    unsigned long startTime = isrPulseStart;

    unsigned long dur = isrPulseDur;

    isrNewPulse = false;

    interrupts();

    lastMeasuredDuration = dur;

    lastPulseEndMs = adesso;

    processPulse(
      startTime,
      dur
    );
  }

  if (frameSynced &&
      (adesso - lastPulseEndMs >
       2500)) {

    resetSync();
  }

#if RTC_ON
  time_t tCorrente = getRTCTime();
#else
  time_t tCorrente = now();
#endif

  uint8_t secondoCorrente = second(tCorrente);

  if (secondoCorrente !=
      ultimoSecondoMostrato) {

    ultimoSecondoMostrato =
      secondoCorrente;

    visualizzaDati(tCorrente);
  }

  if (PIN_BOTTONE > 0) {

    bool lettura = digitalRead(PIN_BOTTONE);

    if (lettura !=
        bottone_ultimaLettura) {

      bottone_tempoCambio = adesso;

      bottone_ultimaLettura = lettura;
    }

    if (adesso -
        bottone_tempoCambio >=
        bottone_debounce) {

      if (lettura !=
          bottone_StatoeStabile) {

        bottone_StatoeStabile =
          lettura;

        if (bottone_StatoeStabile ==
            LOW) {

          blinkLedSyncMSF =
            !blinkLedSyncMSF;

          if (!blinkLedSyncMSF && LED_MSF > 0)
            digitalWrite(
              LED_MSF,
              LOW
            );
        }
      }
    }
  }
}

void visualizzaDati(time_t t)
{
  uint8_t textSize = 1;

  if (year(t) == 1970)
    return;

  display.clearDisplay();

  display.setCursor(0, 0);

  display.print(F("MSF "));

  displayZero(lastSyncDateTime.Hour);

  display.print(F(":"));

  displayZero(lastSyncDateTime.Minute);

  if (mostraGiornoMeseAnnoSyncMSF) {

    display.print(F(" "));

    displayZero(lastSyncDateTime.Day);

    display.print(F("/"));

    displayZero(lastSyncDateTime.Month);

    display.print(F("/"));

    display.print(tmYearToCalendar(lastSyncDateTime.Year));
  }
  
  if (mostraFlagOraSolare && oraSolare) {
    display.print(F(" BST"));
  }
  
  display.println();
  display.println();

  display.setTextSize(2);

  textSize = 2;

  if (centraOra) {

    int16_t y = display.getCursorY();

    display.setCursor(
      sizeLen(8, textSize),
      y
    );
  }

  displayZero(hour(t));

  display.print(F(":"));

  displayZero(minute(t));

  display.print(F(":"));

  displayZero(second(t));

  display.println();

  display.setTextSize(1);

  textSize = 1;

  display.println();

  const char *nomeMesePtr = (const char *)pgm_read_ptr(&mesiPROGMEM[month(t) - 1]);

  uint8_t numeroCaratteri = 2;

  if (mostraNomeMeseCorrente) 
  {
    numeroCaratteri += 1;

    if (day(t) >= 10)
      numeroCaratteri += 1;

    numeroCaratteri += strlen_P(nomeMesePtr); //mese
  }
  else
  {
    numeroCaratteri += 4;
  }

  numeroCaratteri += 4;

  if (centraData) {

    int16_t y =
      display.getCursorY();

    display.setCursor(
      sizeLen(
        numeroCaratteri,
        textSize
      ),
      y
    );
  }

  if (mostraNomeMeseCorrente) {

    display.print(day(t));

    display.print(F(" "));

    display.print((const __FlashStringHelper *)nomeMesePtr);

    display.print(F(" "));

  }

  else {

    displayZero(day(t));

    display.print(F("/"));

    displayZero(month(t));

    display.print(F("/"));
  }

  display.print(year(t));

  if (mostraNomeMeseCorrente) {
    display.println();
    display.println();
  }

  else {

    display.print(F(" "));
  }

  displayGiornoSettimana(t);

  display.display();
}

void displayGiornoSettimana(time_t t)
{
  uint8_t idx = (weekday(t) + 6) % 7;

  if (idx > 6) idx = 0;

  const char *nomeGiornoPtr = (const char *)pgm_read_ptr(&giorniPROGMEM[idx]);

  if (centraGiornoSettimana) {
    int16_t y =
      display.getCursorY();

    display.setCursor(sizeLen(strlen_P(nomeGiornoPtr), 1), y);
  }

  display.println((const __FlashStringHelper *)nomeGiornoPtr);
}

void displayZero(uint8_t v)
{
  if (v < 10) display.print(F("0"));

  display.print(v);
}

void accendiRicevitore()
{
  resetSync();

  if (PON > 0) {

    pinMode(
      PON,
      OUTPUT
    );

    digitalWrite(
      PON,
      LOW
    );
  }

  startMSF = millis();

  ricevitoreAttivo = true;
}

void spegniRicevitore()
{
  if (PON > 0)
    pinMode(
      PON,
      INPUT
    );

  ricevitoreAttivo = false;

  startMSF = 0;

  if (blinkLedSyncMSF && LED_MSF > 0)
    digitalWrite(
      LED_MSF,
      LOW
    );
}

int16_t sizeLen(
  uint8_t chars,
  uint8_t textSize
)
{
  int16_t width = (int16_t)chars * 6 * (int16_t)textSize;
  int16_t x = ((int16_t)SCREEN_WIDTH - width) / 2;

  return (x > 0) ? x : 0;
}

#if RTC_ON

void aggiornaRTC(
  uint8_t giorno,
  uint8_t mese,
  unsigned int anno,
  uint8_t ora,
  uint8_t minuto,
  uint8_t secondo
)
{
  RtcDateTime adesso =
    RtcDateTime(
      anno,
      mese,
      giorno,
      ora,
      minuto,
      secondo
    );

  Rtc.SetIsWriteProtected(false);

  Rtc.SetDateTime(adesso);

  Rtc.SetIsWriteProtected(true);
}

time_t getRTCTime()
{
  RtcDateTime dt = Rtc.GetDateTime();

  tmElements_t tm;

  tm.Year = CalendarYrToTm(dt.Year());
  tm.Month = dt.Month();
  tm.Day = dt.Day();
  tm.Hour = dt.Hour();
  tm.Minute = dt.Minute();
  tm.Second = dt.Second();

  return makeTime(tm);
}

#endif
