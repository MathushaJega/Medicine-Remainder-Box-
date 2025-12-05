#include <Wire.h>
#include <RTClib.h>
#include <LiquidCrystal.h>
#include <EEPROM.h>

// ---------------- LCD Connections (ESP32) ----------------
const int rs = 23, en = 19, d4 = 18, d5 = 5, d6 = 4, d7 = 2;
LiquidCrystal lcd(rs, en, d4, d5, d6, d7);

// ---------------- RTC ----------------
RTC_DS3231 rtc;

// ---------------- Buttons (ESP32 GPIOs) ----------------
#define setButton 32
#define incButton 33
#define nextButton 25

// ---------------- Reed & Buzzer ----------------
#define REED_PIN 27
#define BUZZER_PIN 26

// ---------------- MCP23017 ----------------
#define MCP1_ADDR 0x20
#define MCP2_ADDR 0x21

uint8_t mcp1_portA = 0xFF;
uint8_t mcp1_portB = 0xFF;
uint8_t mcp2_portA = 0xFF;
uint8_t mcp2_portB = 0xFF;

// ---------------- Reminder Slots ----------------
int reminderHours[3];
int reminderMinutes[3];
const unsigned long alarmDuration = 1UL * 60UL * 1000UL;
unsigned long alarmStartMillis = 0;
bool alarmActive = false;
int activeLedIndex = -1;

// ---------------- Slot-to-LED Mapping ----------------
int slotLedMap[7][3] = {
  {0, 19, 4},
  {1, 20, 6},
  {2, 18, 7},
  {3, 17, 8},
  {4, 16, 9},
  {5, 15, 10},
  {6, 14, 11}
};

// ----------------- Helper Functions -----------------
void printTwoDigits(int num) { if(num<10) lcd.print("0"); lcd.print(num); }

void saveRemindersToEEPROM() {
  for (int i = 0; i < 3; i++) {
    EEPROM.write(i*2, reminderHours[i]);
    EEPROM.write(i*2+1, reminderMinutes[i]);
  }
  EEPROM.commit();
}

void loadRemindersFromEEPROM() {
  for (int i = 0; i < 3; i++) {
    reminderHours[i] = EEPROM.read(i*2);
    reminderMinutes[i] = EEPROM.read(i*2+1);
  }
}

void printRemindersSerial() {
  Serial.println("Stored Reminder Times:");
  for (int i = 0; i < 3; i++) {
    Serial.print("Reminder "); Serial.print(i+1); Serial.print(": ");
    if(reminderHours[i]<10) Serial.print("0");
    Serial.print(reminderHours[i]); Serial.print(":");
    if(reminderMinutes[i]<10) Serial.print("0");
    Serial.println(reminderMinutes[i]);
  }
}

// ----------------- MCP23017 LED Functions -----------------
void mcpInit(uint8_t addr) {
  Wire.beginTransmission(addr);
  Wire.write(0x00); Wire.write(0x00); Wire.endTransmission();
  Wire.beginTransmission(addr);
  Wire.write(0x01); Wire.write(0x00); Wire.endTransmission();
  Wire.beginTransmission(addr); Wire.write(0x12); Wire.write(0xFF); Wire.endTransmission();
  Wire.beginTransmission(addr); Wire.write(0x13); Wire.write(0xFF); Wire.endTransmission();
}

void writeMcpA(uint8_t addr, uint8_t value) { Wire.beginTransmission(addr); Wire.write(0x12); Wire.write(value); Wire.endTransmission(); }
void writeMcpB(uint8_t addr, uint8_t value) { Wire.beginTransmission(addr); Wire.write(0x13); Wire.write(value); Wire.endTransmission(); }

void setLed(int ledIndex, bool state) {
  uint8_t bitMask;
  switch(ledIndex){
    case 0: bitMask=1<<7; if(state) mcp1_portB &=~bitMask; else mcp1_portB|=bitMask; break;
    case 1: bitMask=1<<6; if(state) mcp1_portB &=~bitMask; else mcp1_portB|=bitMask; break;
    case 2: bitMask=1<<5; if(state) mcp1_portB &=~bitMask; else mcp1_portB|=bitMask; break;
    case 3: bitMask=1<<4; if(state) mcp1_portB &=~bitMask; else mcp1_portB|=bitMask; break;
    case 4: bitMask=1<<3; if(state) mcp1_portB &=~bitMask; else mcp1_portB|=bitMask; break;
    case 5: bitMask=1<<2; if(state) mcp1_portB &=~bitMask; else mcp1_portB|=bitMask; break;
    case 6: bitMask=1<<1; if(state) mcp1_portB &=~bitMask; else mcp1_portB|=bitMask; break;
    case 7: bitMask=1<<0; if(state) mcp1_portB &=~bitMask; else mcp1_portB|=bitMask; break;
    case 8: bitMask=1<<7; if(state) mcp1_portA &=~bitMask; else mcp1_portA|=bitMask; break;
    case 9: bitMask=1<<6; if(state) mcp1_portA &=~bitMask; else mcp1_portA|=bitMask; break;
    case 10: bitMask=1<<5; if(state) mcp1_portA &=~bitMask; else mcp1_portA|=bitMask; break;
    case 11: bitMask=1<<4; if(state) mcp1_portA &=~bitMask; else mcp1_portA|=bitMask; break;
    case 12: bitMask=1<<3; if(state) mcp1_portA &=~bitMask; else mcp1_portA|=bitMask; break;
    case 13: bitMask=1<<2; if(state) mcp1_portA &=~bitMask; else mcp1_portA|=bitMask; break;
    case 14: bitMask=1<<1; if(state) mcp1_portA &=~bitMask; else mcp1_portA|=bitMask; break;
    case 15: bitMask=1<<0; if(state) mcp1_portA &=~bitMask; else mcp1_portA|=bitMask; break;
    case 16: bitMask=1<<0; if(state) mcp2_portA &=~bitMask; else mcp2_portA|=bitMask; break;
    case 17: bitMask=1<<1; if(state) mcp2_portA &=~bitMask; else mcp2_portA|=bitMask; break;
    case 18: bitMask=1<<2; if(state) mcp2_portA &=~bitMask; else mcp2_portA|=bitMask; break;
    case 19: bitMask=1<<3; if(state) mcp2_portA &=~bitMask; else mcp2_portA|=bitMask; break;
    case 20: bitMask=1<<4; if(state) mcp2_portA &=~bitMask; else mcp2_portA|=bitMask; break;
  }
  writeMcpB(MCP1_ADDR,mcp1_portB); writeMcpA(MCP1_ADDR,mcp1_portA);
  writeMcpB(MCP2_ADDR,mcp2_portB); writeMcpA(MCP2_ADDR,mcp2_portA);
}

// ----------------- Setup -----------------
void setup() {
  Wire.begin(); Serial.begin(115200); lcd.begin(16,2);
  pinMode(incButton, INPUT_PULLUP); pinMode(nextButton, INPUT_PULLUP);pinMode(setButton, INPUT_PULLUP);
  pinMode(REED_PIN, INPUT_PULLUP); pinMode(BUZZER_PIN, OUTPUT); digitalWrite(BUZZER_PIN, LOW);
  
  lcd.setCursor(0,0); lcd.print("Medicine Reminder"); lcd.setCursor(0,1); lcd.print("Initializing..."); delay(1500);

  if(!rtc.begin()){ lcd.clear(); lcd.print("RTC not found!"); while(1); }
  if(rtc.lostPower()) rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));

  mcpInit(MCP1_ADDR); mcpInit(MCP2_ADDR);
  for(int i=0;i<21;i++) setLed(i,false);

  EEPROM.begin(10); loadRemindersFromEEPROM(); printRemindersSerial();
  lcd.clear();
}

// ----------------- Loop -----------------
void loop() {
  DateTime now = rtc.now();
  
  // ---------- Display Time ----------
  lcd.setCursor(0,0); lcd.print("Time:");
  printTwoDigits(now.hour()); lcd.print(":");
  printTwoDigits(now.minute()); lcd.print(":");
  printTwoDigits(now.second());

  lcd.setCursor(0,1);
  lcd.print(now.day()); lcd.print("/"); lcd.print(now.month()); lcd.print("/"); lcd.print(now.year());

  // ---------- Set Reminders ----------
  if(digitalRead(setButton)==LOW){ setReminderMode(); }

  // ---------- Check Reminders ----------
  for(int i=0;i<3;i++){
    if(now.hour()==reminderHours[i] && now.minute()==reminderMinutes[i] && now.second()==0){
      alarmActive=true; activeLedIndex=i; alarmStartMillis=millis();
    }
  }

  if(alarmActive) handleAlarm();
  delay(200);
}

// ----------------- Set Reminder Mode -----------------
void setReminderMode(){
  int reminderIndex=0; int stage=0; // stage: 0=hour,1=minute
  lcd.clear(); lcd.print("Set Reminders"); delay(500);

  while(reminderIndex<3){
    lcd.setCursor(0,0); lcd.print("Reminder "); lcd.print(reminderIndex+1);
    lcd.setCursor(0,1); printTwoDigits(reminderHours[reminderIndex]); lcd.print(":"); printTwoDigits(reminderMinutes[reminderIndex]);

    if(digitalRead(incButton)==LOW){
      if(stage==0) reminderHours[reminderIndex]=(reminderHours[reminderIndex]+1)%24;
      else reminderMinutes[reminderIndex]=(reminderMinutes[reminderIndex]+1)%60;
      delay(300);
    }

    if(digitalRead(nextButton)==LOW){
      stage++; while(digitalRead(nextButton)==LOW);
      if(stage>1){ stage=0; reminderIndex++; 
        if(reminderIndex>=3){ saveRemindersToEEPROM(); printRemindersSerial(); lcd.clear(); lcd.print("Reminders Saved"); delay(1000); lcd.clear(); return; }
      }
    }
  }
}

// ----------------- Handle Alarm -----------------
void handleAlarm(){
  unsigned long elapsed = millis()-alarmStartMillis;
  if(elapsed<=alarmDuration){
    setLed(activeLedIndex, ((elapsed/500)%2==0));
    if(digitalRead(REED_PIN)==HIGH){ digitalWrite(BUZZER_PIN, LOW); lcd.setCursor(0,0); lcd.print("OPEN     ");delay(1000); lcd.clear(); }
    else { digitalWrite(BUZZER_PIN,HIGH); lcd.setCursor(0,0); lcd.print("CLOSED   ");delay(1000); lcd.clear(); }
  } else { setLed(activeLedIndex,false); digitalWrite(BUZZER_PIN,LOW); alarmActive=false; activeLedIndex=-1; lcd.clear(); lcd.print("Reminder Done"); delay(1000); lcd.clear(); }
}
