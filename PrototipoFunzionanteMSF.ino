#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET    -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

const byte MSF_PIN = 2;             // Ingresso dati dal modulo RCC02 (INT0)
const byte PIN_LED = 3;             // LED di stato su pin D3
const byte PIN_PON = 8;             // Controllo accensione modulo (PON) su pin D8

uint8_t luminositaDisplay = 1;  //Default 127 MAX 255

const byte PULSE_ACTIVE_STATE = HIGH;

// Variabili condivise con ISR
volatile unsigned long isrPulseStart = 0;
volatile unsigned long isrPulseDur = 0;
volatile unsigned long isrLastEdge = 0;
volatile bool isrInPulse = false;
volatile bool isrNewPulse = false;

// Buffer e stato decodifica
byte bitA[60];
byte bitB[60];
int secondCount = 0;
bool frameSynced = false;
unsigned long lastSecondStartMs = 0;
unsigned long lastPulseEndMs = 0;
unsigned long lastMeasuredDuration = 0;
unsigned long lastDeltaMs = 0;
bool oledNeedsUpdate = true;

struct TimeData {
  byte year;
  byte month;
  byte day;
  byte hour;
  byte minute;
  byte weekDay;
  bool valid;
} currentTime = {0, 0, 0, 0, 0, 0, false};

// ISR con filtro anti-glitch: l'OLED I2C non puÃ² piÃ¹ far perdere fronti
void onMsfChange() {
  unsigned long now = millis();
  bool active = (digitalRead(MSF_PIN) == PULSE_ACTIVE_STATE);

  if (active) {
    // Ignora rimbalzi ravvicinati (< 25 ms dalla fine dell'impulso precedente)
    if (!isrInPulse && (now - isrLastEdge > 25)) {
      isrInPulse = true;
      isrPulseStart = now;
      if(PIN_LED > 0) digitalWrite(PIN_LED, HIGH);
    }
  } else {
    if (isrInPulse) {
      unsigned long dur = now - isrPulseStart;
      // Ignora micro-impulsi di rumore (< 45 ms)
      if (dur >= 45) {
        isrInPulse = false;
        isrLastEdge = now;
        isrPulseDur = dur;
        isrNewPulse = true;
        if(PIN_LED > 0) digitalWrite(PIN_LED, LOW);
      } else {
        // Era solo un glitch breve: annulla
        isrInPulse = false;
        if(PIN_LED > 0) digitalWrite(PIN_LED, LOW);
      }
    }
  }
}

void resetSync() {
  frameSynced = false;
  secondCount = 0;
  memset(bitA, 0, sizeof(bitA));
  memset(bitB, 0, sizeof(bitB));
  oledNeedsUpdate = true;
}

byte bcdToDec(byte bcd) {
  return ((bcd / 16) * 10) + (bcd % 16);
}

bool checkOddParity(int startIdx, int endIdx, byte parityBit) {
  byte ones = parityBit & 0x01;
  for (int i = startIdx; i <= endIdx; i++) {
    ones += (bitA[i] & 0x01);
  }
  return (ones % 2) == 1;
}

void decodeMSF() {
  bool yearOk = checkOddParity(17, 24, bitB[54]);
  bool dateOk = checkOddParity(25, 35, bitB[55]);
  bool dowOk  = checkOddParity(36, 38, bitB[56]);
  bool timeOk = checkOddParity(39, 51, bitB[57]);

  if (!yearOk || !dateOk || !dowOk || !timeOk) {
    return;
  }

  byte rawYear = 0, rawMonth = 0, rawDay = 0, rawHour = 0, rawMin = 0, rawWeekDay = 0;

  for (int i = 17; i <= 24; i++) rawYear    = (rawYear << 1)    | bitA[i];
  for (int i = 25; i <= 29; i++) rawMonth   = (rawMonth << 1)   | bitA[i];
  for (int i = 30; i <= 35; i++) rawDay     = (rawDay << 1)     | bitA[i];
  for (int i = 36; i <= 38; i++) rawWeekDay = (rawWeekDay << 1) | bitA[i];
  for (int i = 39; i <= 44; i++) rawHour    = (rawHour << 1)    | bitA[i];
  for (int i = 45; i <= 51; i++) rawMin     = (rawMin << 1)     | bitA[i];

  byte y  = bcdToDec(rawYear);
  byte m  = bcdToDec(rawMonth);
  byte d  = bcdToDec(rawDay);
  byte h  = bcdToDec(rawHour);
  byte mn = bcdToDec(rawMin);
  byte wd = bcdToDec(rawWeekDay);

  if (m >= 1 && m <= 12 && d >= 1 && d <= 31 && h < 24 && mn < 60 && wd >=0 && wd <= 6) {
    currentTime.year   = y;
    currentTime.month  = m;
    currentTime.day    = d;
    currentTime.hour   = h;
    currentTime.minute = mn;
    currentTime.weekDay = wd;
    currentTime.valid  = true;
  }
}

void updateOLED() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  // Riga 1: Durata impulso (P) e distanza dal secondo precedente (dt)
  display.setTextSize(1);
  display.setCursor(0, 0);
  //display.print("P:");
  //display.print(lastMeasuredDuration);
  //display.print("ms dt:");
  //display.println(lastDeltaMs);

  // Riga 2: Stato sincronizzazione
  display.print("Sec: ");
  if (secondCount < 10) display.print('0');
  display.print(secondCount);
  display.println(frameSynced ? " [SYNC]" : " [SEARCH]");
  display.println();
  
  //Per centrare l'ora
  uint8_t y = display.getCursorY();
  display.setCursor(sizeLen(5, 2), y);

  // Riga 3: Orario
  display.setTextSize(2);
  if (currentTime.valid) {
    if (currentTime.hour < 10) display.print('0');
    display.print(currentTime.hour);
    display.print(':');
    if (currentTime.minute < 10) display.print('0');
    display.println(currentTime.minute);
  } else {
    display.println("--:--");
  }
  
  // Riga 4: Data
  display.setTextSize(1);
  display.println();

  if (currentTime.valid) {

    //Per centrare l'ora
    uint8_t y = display.getCursorY();
    display.setCursor(sizeLen(10, 1), y);
   
    if (currentTime.day < 10) display.print('0');
    display.print(currentTime.day);
    display.print('/');
    if (currentTime.month < 10) display.print('0');
    display.print(currentTime.month);
    display.print("/20");
    if (currentTime.year < 10) display.print('0');
    display.print(currentTime.year);

const __FlashStringHelper *giorni[] = {
  F("Domenica"),
  F("Luned\x8D"),
  F("Marted\x8D"),
  F("Mercoled\x8D"),
  F("Gioved\x8D"),
  F("Venerd\x8D"),
  F("Sabato")
};

    display.println();
    display.println();
    
    //Per centrare il giorno della settimana
    y = display.getCursorY();
    display.setCursor(sizeLen(strlen_P((const char *)giorni[currentTime.weekDay]) , 1), y);

    display.print(giorni[currentTime.weekDay]);

  } else {
    display.print("In attesa dati...");
  }

  display.display();
}

uint8_t sizeLen(uint8_t chars, uint8_t textSize)
{
  return (SCREEN_WIDTH - (chars * 6 * textSize)) / 2; 
}

void setup() {
  if(PIN_LED > 0) pinMode(PIN_LED, OUTPUT);
  if(PIN_LED > 0) digitalWrite(PIN_LED, LOW);

  pinMode(MSF_PIN, INPUT);
  moduloOn();

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    for (;;);
  }
  Wire.setClock(400000); // I2C Fast Mode (400 kHz) per velocizzare l'OLED

  attachInterrupt(digitalPinToInterrupt(MSF_PIN), onMsfChange, CHANGE);

  resetSync();
  
  display.ssd1306_command(SSD1306_SETCONTRAST);
  display.ssd1306_command(luminositaDisplay);
  
  updateOLED();
}

void loop() {
  unsigned long now = millis();

  if (isrNewPulse) {
    noInterrupts();
    unsigned long startTime = isrPulseStart;
    unsigned long dur = isrPulseDur;
    isrNewPulse = false;
    interrupts();

    lastMeasuredDuration = dur;
    lastPulseEndMs = now;
    processPulse(startTime, dur);
    oledNeedsUpdate = true;
  }

  // Timeout: se non arrivano impulsi validi per piÃ¹ di 2.5 secondi, resetta
  if (frameSynced && (now - lastPulseEndMs > 2500)) {
    resetSync();
  }

  if (oledNeedsUpdate) {
    oledNeedsUpdate = false;
    updateOLED();
  }
}

void processPulse(unsigned long startTime, unsigned long dur) {
  // 1. Marker di inizio minuto (~500 ms: tolleranza ampia 400..600 ms)
  if (dur >= 400 && dur <= 600) {
    if (frameSynced && (secondCount == 59 || secondCount == 60)) {
      decodeMSF();
    }
    lastDeltaMs = startTime - lastSecondStartMs;
    secondCount = 0;
    frameSynced = true;
    lastSecondStartMs = startTime;
    return;
  }

  // 2. Elaborazione secondi 1..59
  if (frameSynced) {
    unsigned long sinceLastSec = startTime - lastSecondStartMs;
    lastDeltaMs = sinceLastSec;

    // Bit B separato (arriva ~200 ms dopo l'inizio del secondo)
    if (sinceLastSec >= 150 && sinceLastSec <= 400) {
      if (secondCount < 60 && dur >= 50 && dur <= 180) {
        bitB[secondCount] = 1;
      }
      return;
    }

    // Nuovo secondo (attorno a 1000 ms dal precedente, tolleranza 750..1350 ms)
    if (sinceLastSec >= 750 && sinceLastSec <= 1350) {
      secondCount++;
      lastSecondStartMs = startTime;

      if (secondCount > 60) {
        resetSync();
        return;
      }

      if (secondCount < 60) {
        if (dur >= 50 && dur <= 170) {
          bitA[secondCount] = 0;
          bitB[secondCount] = 0;
        } else if (dur > 170 && dur <= 380) {
          bitA[secondCount] = 1;
          bitB[secondCount] = (dur >= 260) ? 1 : 0;
        } else {
          resetSync();
        }
      }
    } else if (sinceLastSec > 1350) {
      resetSync();
    }
  }
}

void moduloOn()  { pinMode(PIN_PON, OUTPUT); digitalWrite(PIN_PON, LOW); }  // acceso
void moduloOff() { pinMode(PIN_PON, INPUT); }                                // spento (alta impedenza)
