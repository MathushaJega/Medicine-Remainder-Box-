#include <Wire.h>
#include <RTClib.h>
#include <LiquidCrystal.h>

// ----------------- LCD Pins (ESP32) -----------------
const int rs = 23, en = 19, d4 = 18, d5 = 5, d6 = 4, d7 = 2;
LiquidCrystal lcd(rs, en, d4, d5, d6, d7);

// ----------------- RTC -----------------
RTC_DS3231 rtc;

// ----------------- MCP23017 -----------------
#define MCP1_ADDR 0x20
#define MCP2_ADDR 0x21

uint8_t mcp1_portA = 0xFF; // Init all HIGH = LEDs off
uint8_t mcp1_portB = 0xFF;
uint8_t mcp2_portA = 0xFF;
uint8_t mcp2_portB = 0xFF;

// ----------------- Reminder Times -----------------
struct AlarmSlot {
  int hour;
  int minute;
};

AlarmSlot slots[3] = {
  {8, 0},
  {18, 05},
  {23, 10}
};

const unsigned long alarmDuration = 5UL * 60UL * 1000UL;
unsigned long alarmStartMillis = 0;
bool alarmActive = false;
int activeLedIndex = -1;

// ----------------- Reed Switch & Buzzer -----------------
#define REED_PIN 27      // Reed switch connected to GPIO27
#define BUZZER_PIN 26    // Buzzer connected to GPIO26

// ----------------- MCP23017 I2C Functions -----------------
void mcpInit(uint8_t addr) {
  Wire.beginTransmission(addr);
  Wire.write(0x00);  // IODIRA
  Wire.write(0x00);  // All pins output
  Wire.endTransmission();

  Wire.beginTransmission(addr);
  Wire.write(0x01);  // IODIRB
  Wire.write(0x00);  // All pins output
  Wire.endTransmission();

  // Set all outputs HIGH to turn off LEDs initially
  Wire.beginTransmission(addr);
  Wire.write(0x12); // GPIOA
  Wire.write(0xFF);
  Wire.endTransmission();

  Wire.beginTransmission(addr);
  Wire.write(0x13); // GPIOB
  Wire.write(0xFF);
  Wire.endTransmission();
}

void writeMcpA(uint8_t addr, uint8_t value) {
  Wire.beginTransmission(addr);
  Wire.write(0x12); // GPIOA
  Wire.write(value);
  Wire.endTransmission();
}

void writeMcpB(uint8_t addr, uint8_t value) {
  Wire.beginTransmission(addr);
  Wire.write(0x13); // GPIOB
  Wire.write(value);
  Wire.endTransmission();
}

// ----------------- LED Control -----------------
void setLed(int ledIndex, bool state) {
  uint8_t bitMask;
  switch (ledIndex) {
    case 0: bitMask = 1 << 7; if(state) mcp1_portB &= ~bitMask; else mcp1_portB |= bitMask; break;
    case 1: bitMask = 1 << 6; if(state) mcp1_portB &= ~bitMask; else mcp1_portB |= bitMask; break;
    case 2: bitMask = 1 << 5; if(state) mcp1_portB &= ~bitMask; else mcp1_portB |= bitMask; break;
    case 3: bitMask = 1 << 4; if(state) mcp1_portB &= ~bitMask; else mcp1_portB |= bitMask; break;
    case 4: bitMask = 1 << 3; if(state) mcp1_portB &= ~bitMask; else mcp1_portB |= bitMask; break;
    case 5: bitMask = 1 << 2; if(state) mcp1_portB &= ~bitMask; else mcp1_portB |= bitMask; break;
    case 6: bitMask = 1 << 1; if(state) mcp1_portB &= ~bitMask; else mcp1_portB |= bitMask; break;
    case 7: bitMask = 1 << 0; if(state) mcp1_portB &= ~bitMask; else mcp1_portB |= bitMask; break;

    case 8: bitMask = 1 << 7; if(state) mcp1_portA &= ~bitMask; else mcp1_portA |= bitMask; break;
    case 9: bitMask = 1 << 6; if(state) mcp1_portA &= ~bitMask; else mcp1_portA |= bitMask; break;
    case 10: bitMask = 1 << 5; if(state) mcp1_portA &= ~bitMask; else mcp1_portA |= bitMask; break;
    case 11: bitMask = 1 << 4; if(state) mcp1_portA &= ~bitMask; else mcp1_portA |= bitMask; break;
    case 12: bitMask = 1 << 3; if(state) mcp1_portA &= ~bitMask; else mcp1_portA |= bitMask; break;
    case 13: bitMask = 1 << 2; if(state) mcp1_portA &= ~bitMask; else mcp1_portA |= bitMask; break;
    case 14: bitMask = 1 << 1; if(state) mcp1_portA &= ~bitMask; else mcp1_portA |= bitMask; break;
    case 15: bitMask = 1 << 0; if(state) mcp1_portA &= ~bitMask; else mcp1_portA |= bitMask; break;

    case 16: bitMask = 1 << 0; if(state) mcp2_portA &= ~bitMask; else mcp2_portA |= bitMask; break;
    case 17: bitMask = 1 << 1; if(state) mcp2_portA &= ~bitMask; else mcp2_portA |= bitMask; break;
    case 18: bitMask = 1 << 2; if(state) mcp2_portA &= ~bitMask; else mcp2_portA |= bitMask; break;
    case 19: bitMask = 1 << 3; if(state) mcp2_portA &= ~bitMask; else mcp2_portA |= bitMask; break;
    case 20: bitMask = 1 << 4; if(state) mcp2_portA &= ~bitMask; else mcp2_portA |= bitMask; break;
  }

  writeMcpB(MCP1_ADDR, mcp1_portB);
  writeMcpA(MCP1_ADDR, mcp1_portA);
  writeMcpB(MCP2_ADDR, mcp2_portB);
  writeMcpA(MCP2_ADDR, mcp2_portA);
}

// ----------------- Slot-to-LED Mapping -----------------
int slotLedMap[7][3] = {
  {0, 19, 4},
  {1, 20, 6},
  {2, 18, 7},
  {3, 17, 8},
  {4, 16, 9},
  {5, 15, 10},
  {6, 14, 11}
};

// ----------------- Setup -----------------
void setup() {
  Wire.begin(); // SDA=21, SCL=22 by default on ESP32
  Serial.begin(115200);

  lcd.begin(16, 2);
  lcd.setCursor(0,0); lcd.print("Medicine Reminder");
  lcd.setCursor(0,1); lcd.print("Initializing...");

  if (!rtc.begin()) {
    lcd.clear();
    lcd.print("RTC not found!");
    while (1);
  }

  if (rtc.lostPower()) {
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  }

  mcpInit(MCP1_ADDR);
  mcpInit(MCP2_ADDR);

  for (int i = 0; i < 21; i++) setLed(i, false);

  pinMode(REED_PIN, INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  delay(2000);
  lcd.clear();
}

// ----------------- Loop -----------------
void loop() {
  DateTime now = rtc.now();

  lcd.setCursor(0,0);
  lcd.print("Time:");
  printTwoDigits(now.hour());
  lcd.print(":");
  printTwoDigits(now.minute());
  lcd.print(":");
  printTwoDigits(now.second());

  lcd.setCursor(0,1);
  lcd.print(dayOfWeek(now.dayOfTheWeek()));
  lcd.print(" ");
  lcd.print(now.day());
  lcd.print("/");
  lcd.print(now.month());
  lcd.print("/");
  lcd.print(now.year());
  

  if (!alarmActive) {
    int ledIndex = checkSlot(now);
    if (ledIndex >= 0) {
      alarmActive = true;
      activeLedIndex = ledIndex;
      alarmStartMillis = millis();
    }
  }

  if (alarmActive) {
    unsigned long elapsed = millis() - alarmStartMillis;
    bool reedState = digitalRead(REED_PIN); // LOW = magnet near, HIGH = magnet away

    if (elapsed <= alarmDuration) {
      bool blinkState = ((elapsed / 500) % 2 == 0);
      setLed(activeLedIndex, blinkState);

      // ------------------- REVERSED BUZZER LOGIC -------------------

      if (reedState == HIGH) { // Magnet near
        digitalWrite(BUZZER_PIN, LOW); // Buzzer off
        lcd.setCursor(0,0);
        lcd.print("OPEN     ");
      } else { // Magnet away
        digitalWrite(BUZZER_PIN, HIGH);  // Buzzer on
        lcd.setCursor(0,0);
        lcd.print("CLOSED    ");
      }
      // -------------------------------------------------------------

    } else {
      setLed(activeLedIndex, false);
      digitalWrite(BUZZER_PIN, LOW);
      alarmActive = false;
      activeLedIndex = -1;
      lcd.clear();
      lcd.setCursor(0, 0); lcd.print("Reminder Done!");
      delay(1000);
      lcd.clear();
    }
  }

  delay(200);
}

// ----------------- Helpers -----------------
void printTwoDigits(int num) {
  if (num < 10) lcd.print("0");
  lcd.print(num);
}

const char* dayOfWeek(uint8_t dow) {
  static const char* names[] = {"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
  return names[dow];
}

int checkSlot(DateTime now) {
  uint8_t dow = now.dayOfTheWeek(); // Sun=0 ... Sat=6
  int dayIndex = (dow == 0)? 6 : (dow - 1);

  for (int i = 0; i < 3; i++) {
    if (now.hour() == slots[i].hour && now.minute() == slots[i].minute && now.second() == 0) {
      return slotLedMap[dayIndex][i];
    }
  }
  return -1;
}
