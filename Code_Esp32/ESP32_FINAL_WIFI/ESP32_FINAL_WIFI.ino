#include <Wire.h>
#include <RTClib.h>
#include <LiquidCrystal_I2C.h>
#include <EEPROM.h>
#include <HardwareSerial.h>
#include <WiFi.h>
#include <ArduinoOTA.h>

// ---------------- LCD Connections (ESP32) ----------------
LiquidCrystal_I2C lcd(0x27, 16, 2);
const char* daysOfWeek[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
//gsm module
HardwareSerial GSM(2);  // UART2 for GSM (RX2 = GPIO16, TX2 = GPIO17)
// ---------------- RTC ----------------
RTC_DS3231 rtc;
bool refillAlertActive = false;
unsigned long refillAlertStartMillis = 0;
const unsigned long refillAlertDelay = 2 * 60 * 1000UL; // 2 minutes delay
bool refillAlertShown = false;
// ---------------- Search Mode ----------------
bool searchModeActive = false;
unsigned long searchStartMillis = 0;
const unsigned long searchDuration = 30 * 1000UL; // 1 minute



// ---------------- Buttons (ESP32 GPIOs) ----------------
#define setButton 32
#define incButton 33
#define decButton 12  // Decrement button
#define nextButton 25
#define specialButton 14  // 4th button for special reminder

// ---------------- Reed & Buzzer ----------------
#define REED_PIN 27
#define BUZZER_PIN 26

// ---------------- MCP23017 (Only One Used) ----------------
#define MCP1_ADDR 0x20
uint8_t mcp1_portA = 0xFF;
uint8_t mcp1_portB = 0xFF;

// ---------------- New LED Connections (Direct ESP32) ----------------
#define MON_LED 18 
#define TUE_LED 5
#define WED_LED 4
#define THU_LED 2 
#define SUN_LED 19 
#define SPECIAL_LED 15  // New LED for special reminder blinking
#define refillButton 13  // GPIO13 for refill day setting

int refillDay = 0;  // store selected refill day (0=Sun,...,6=Sat)

const char caretakerNumber[] = "+94760072991"; // <-- change to your caretaker's phone number

// ---------------- Reminder Slots ----------------
int reminderHours[3];
int reminderMinutes[3];
const unsigned long alarmDuration = 1UL * 60UL * 1000UL; // 1 minute blink
unsigned long alarmStartMillis = 0;
bool alarmActive = false;
int activeLedIndex = -1;

// ---------------- Special Reminder ----------------
int specialHour = 0;
int specialMinute = 0;
int intervalhours = 0;
bool specialModeActive = false;
unsigned long nextSpecialMillis = 0;

// ---------------- Post-blink flag ----------------
bool allLedsFinished = false; // triggers LOW + buzzer after all 21 LEDs

// ---------------- Slot-to-LED Mapping ----------------
// (Adjusted to work with single MCP and direct ESP LEDs)
int slotLedMap[7][3] = {
  {0, 19, 12},  // Sun  
  {1, 18, 13},  // Mon  
  {2, 20, 7},   // Tue  
  {3, 17, 8},   // Wed  
  {4, 16, 9},   // Thu   
  {5, 15, 10},  // Fri  
  {6, 14, 11}   // Sat  
};

// ----------------- Helper Functions -----------------
void printTwoDigits(int num) {
  if (num < 10) lcd.print("0");
  lcd.print(num);
}

void saveRemindersToEEPROM() {
  for (int i = 0; i < 3; i++) {
    EEPROM.write(i * 2, reminderHours[i]);
    EEPROM.write(i * 2 + 1, reminderMinutes[i]);
  }
  EEPROM.commit();
}

void loadRemindersFromEEPROM() {
  for (int i = 0; i < 3; i++) {
    reminderHours[i] = EEPROM.read(i * 2);
    reminderMinutes[i] = EEPROM.read(i * 2 + 1);
  }
}

void printRemindersSerial() {
  Serial.println("Stored Reminder Times:");
  for (int i = 0; i < 3; i++) {
    Serial.print("Reminder ");
    Serial.print(i + 1);
    Serial.print(": ");
    if (reminderHours[i] < 10) Serial.print("0");
    Serial.print(reminderHours[i]);
    Serial.print(":");
    if (reminderMinutes[i] < 10) Serial.print("0");
    Serial.println(reminderMinutes[i]);
  }
}
void SendMessage(const char* number, const char* text) {
  GSM.println("AT+CMGF=1");  // Text mode
  delay(500);
  GSM.print("AT+CMGS=\"");
  GSM.print(number);
  GSM.println("\"");
  delay(500);
  GSM.println(text);
  delay(500);
  GSM.write(26);  // CTRL+Z
  delay(5000);
}
// ----------------- Read Incoming SMS -----------------
String incomingSMS = "";

void checkIncomingSMS() {
  while (GSM.available()) {
    char c = GSM.read();
    incomingSMS += c;
    if (c == '\n') {
      incomingSMS.trim();
      if (incomingSMS.length() > 0) {
        Serial.print("Received SMS: ");
        Serial.println(incomingSMS);
        processSMS(incomingSMS);
        incomingSMS = "";
      }
    }
  }
}

// ----------------- Parse and Process SMS -----------------
void processSMS(String sms) {
  sms.toUpperCase();
  sms.trim();

  if (sms.startsWith("SET")) {
    // Expected format: SET 08:00,13:30,20:00
    sms.replace("SET", "");
    sms.trim();

    int count = 0;
    int lastIndex = 0;
    for (int i = 0; i < sms.length(); i++) {
      if (sms.charAt(i) == ',' || i == sms.length() - 1) {
        String token;
        if (i == sms.length() - 1) token = sms.substring(lastIndex);
        else token = sms.substring(lastIndex, i);

        token.trim();
        int colonIndex = token.indexOf(':');
        if (colonIndex > 0 && count < 3) {
          int h = token.substring(0, colonIndex).toInt();
          int m = token.substring(colonIndex + 1).toInt();
          reminderHours[count] = constrain(h, 0, 23);
          reminderMinutes[count] = constrain(m, 0, 59);
          count++;
        }
        lastIndex = i + 1;
      }
    }

    if (count == 3) {
      saveRemindersToEEPROM();
      printRemindersSerial();
      SendMessage(caretakerNumber, "Reminders updated successfully.");
      Serial.println("Reminders updated via SMS.");
    } else {
      SendMessage(caretakerNumber, "Error: Invalid format. Use SET HH:MM,HH:MM,HH:MM");
      Serial.println("Invalid SMS format received.");
    }
  }
  else if (sms.startsWith("SPECIAL")) {
    // Format: SPECIAL 09:00 INT 4
    sms.replace("SPECIAL", "");
    sms.trim();

    int colonIndex = sms.indexOf(':');
    int intIndex = sms.indexOf("INT");

    if (colonIndex > 0 && intIndex > 0) {
      int h = sms.substring(0, colonIndex).toInt();
      int m = sms.substring(colonIndex + 1, intIndex).toInt();
      h = constrain(h, 0, 23);
      m = constrain(m, 0, 59);

      int interval = sms.substring(intIndex + 3).toInt();
      interval = constrain(interval, 1, 24);  // 1–24 hrs limit

      specialHour = h;
      specialMinute = m;
      intervalhours = interval;
      specialModeActive = true;

      DateTime now = rtc.now();
      unsigned long nowMillis = millis();
      long delayUntilStart =
        ((specialHour * 3600UL + specialMinute * 60UL) -
         (now.hour() * 3600UL + now.minute() * 60UL + now.second())) * 1000L;
      if (delayUntilStart < 0) delayUntilStart += 86400000UL;

      nextSpecialMillis = nowMillis + delayUntilStart;

      SendMessage(caretakerNumber, "Special reminder set successfully.");
      Serial.println("Special reminder updated via SMS.");
    } else {
      SendMessage(caretakerNumber, "Error: Use SPECIAL HH:MM INT X");
      Serial.println("Invalid SPECIAL format.");
    }
  }
  else if (sms.startsWith("SEARCH")) {
    searchModeActive = true;
    searchStartMillis = millis();

    SendMessage(caretakerNumber, "Search mode activated — blinking all LEDs for 1 minute.");
    Serial.println("Search mode activated via SMS.");
  }

  
}
int getReminderIndexFromLed(int led, int day) {
  for (int i = 0; i < 3; i++) {
    if (slotLedMap[day][i] == led) return i;
  }
  return -1;
}





// ----------------- MCP23017 LED Functions -----------------
void mcpInit(uint8_t addr) {
  Wire.beginTransmission(addr);
  Wire.write(0x00); Wire.write(0x00);  // IODIRA
  Wire.endTransmission();
  Wire.beginTransmission(addr);
  Wire.write(0x01); Wire.write(0x00);  // IODIRB
  Wire.endTransmission();
  Wire.beginTransmission(addr);
  Wire.write(0x12); Wire.write(0xFF);  // GPIOA
  Wire.endTransmission();
  Wire.beginTransmission(addr);
  Wire.write(0x13); Wire.write(0xFF);  // GPIOB
  Wire.endTransmission();
}

void writeMcpA(uint8_t addr, uint8_t value) {
  Wire.beginTransmission(addr);
  Wire.write(0x12);
  Wire.write(value);
  Wire.endTransmission();
}
void writeMcpB(uint8_t addr, uint8_t value) {
  Wire.beginTransmission(addr);
  Wire.write(0x13);
  Wire.write(value);
  Wire.endTransmission();
}

// ----------------- Set LED Function -----------------
void setLed(int ledIndex, bool state) {
  uint8_t bitMask;

  // Handle MCP1 LEDs (0–15)
  if (ledIndex >= 0 && ledIndex <= 15) {
    switch (ledIndex) {
      case 0: bitMask = 1 << 7; if (state) mcp1_portB &= ~bitMask; else mcp1_portB |= bitMask; break;
      case 1: bitMask = 1 << 6; if (state) mcp1_portB &= ~bitMask; else mcp1_portB |= bitMask; break;
      case 2: bitMask = 1 << 5; if (state) mcp1_portB &= ~bitMask; else mcp1_portB |= bitMask; break;
      case 3: bitMask = 1 << 4; if (state) mcp1_portB &= ~bitMask; else mcp1_portB |= bitMask; break;
      case 4: bitMask = 1 << 3; if (state) mcp1_portB &= ~bitMask; else mcp1_portB |= bitMask; break;
      case 5: bitMask = 1 << 2; if (state) mcp1_portB &= ~bitMask; else mcp1_portB |= bitMask; break;
      case 6: bitMask = 1 << 1; if (state) mcp1_portB &= ~bitMask; else mcp1_portB |= bitMask; break;
      case 7: bitMask = 1 << 0; if (state) mcp1_portB &= ~bitMask; else mcp1_portB |= bitMask; break;
      case 8: bitMask = 1 << 7; if (state) mcp1_portA &= ~bitMask; else mcp1_portA |= bitMask; break;
      case 9: bitMask = 1 << 6; if (state) mcp1_portA &= ~bitMask; else mcp1_portA |= bitMask; break;
      case 10: bitMask = 1 << 5; if (state) mcp1_portA &= ~bitMask; else mcp1_portA |= bitMask; break;
      case 11: bitMask = 1 << 4; if (state) mcp1_portA &= ~bitMask; else mcp1_portA |= bitMask; break;
      case 12: bitMask = 1 << 3; if (state) mcp1_portA &= ~bitMask; else mcp1_portA |= bitMask; break;
      case 13: bitMask = 1 << 2; if (state) mcp1_portA &= ~bitMask; else mcp1_portA |= bitMask; break;
      case 14: bitMask = 1 << 1; if (state) mcp1_portA &= ~bitMask; else mcp1_portA |= bitMask; break;
      case 15: bitMask = 1 << 0; if (state) mcp1_portA &= ~bitMask; else mcp1_portA |= bitMask; break;
    }
    writeMcpB(MCP1_ADDR, mcp1_portB);
    writeMcpA(MCP1_ADDR, mcp1_portA);
  }

  // Handle new ESP32 LEDs
  else {
    switch (ledIndex) {
      case 19: digitalWrite(MON_LED, state); break;
      case 20: digitalWrite(TUE_LED, state); break;
      case 18: digitalWrite(WED_LED, state); break;
      case 17: digitalWrite(THU_LED, state); break;
      case 16: digitalWrite(SUN_LED, state); break;
      case 21: digitalWrite(SPECIAL_LED, state); break; // special LED
      default: break;
    }
  }
}
// ---------------- Wi-Fi Credentials ----------------
const char *ssid = "Dialog 4G B59";
const char *password = "FD304BAJQ38";

// ----------------- Setup -----------------
void setup() {
  Wire.begin();
  Serial.begin(9600);
    // ---------- Wi-Fi + OTA Initialization ----------
  WiFi.begin(ssid, password);
  lcd.clear();
  lcd.print("Connecting WiFi...");
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi Connected!");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());
  lcd.clear();
  lcd.print("WiFi Connected");

  // OTA Setup
  ArduinoOTA.setHostname("ESP32_Reminder_Box"); // Optional name
  ArduinoOTA
    .onStart([]() {
      String type;
      if (ArduinoOTA.getCommand() == U_FLASH)
        type = "sketch";
      else
        type = "filesystem";
      Serial.println("Start updating " + type);
    })
    .onEnd([]() {
      Serial.println("\nUpdate Complete!");
    })
    .onProgress([](unsigned int progress, unsigned int total) {
      Serial.printf("Progress: %u%%\r", (progress / (total / 100)));
    })
    .onError([](ota_error_t error) {
      Serial.printf("Error[%u]: ", error);
      if (error == OTA_AUTH_ERROR) Serial.println("Auth Failed");
      else if (error == OTA_BEGIN_ERROR) Serial.println("Begin Failed");
      else if (error == OTA_CONNECT_ERROR) Serial.println("Connect Failed");
      else if (error == OTA_RECEIVE_ERROR) Serial.println("Receive Failed");
      else if (error == OTA_END_ERROR) Serial.println("End Failed");
    });

  ArduinoOTA.begin();
  Serial.println("OTA Ready! IP address: " + WiFi.localIP().toString());

    // ---------- GSM Initialization ----------
  GSM.begin(9600, SERIAL_8N1, 16, 17); // RX=16, TX=17
  delay(1000);
  GSM.println("AT");
  delay(500);
  GSM.println("AT+CMGF=1"); // Set SMS text mode
  delay(500);
  GSM.println("AT+CNMI=1,2,0,0,0"); // Live SMS notifications
  delay(500);
  Serial.println("GSM Initialized");
  lcd.init();
  lcd.backlight();

  pinMode(incButton, INPUT_PULLUP);
  pinMode(decButton, INPUT_PULLUP); // decrement
  pinMode(nextButton, INPUT_PULLUP);
  pinMode(setButton, INPUT_PULLUP);
  pinMode(specialButton, INPUT_PULLUP);
  pinMode(refillButton, INPUT_PULLUP);
  pinMode(REED_PIN, INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  // Initialize new ESP32 LED pins
  pinMode(MON_LED, OUTPUT);
  pinMode(TUE_LED, OUTPUT);
  pinMode(WED_LED, OUTPUT);
  pinMode(THU_LED, OUTPUT);
  pinMode(SUN_LED, OUTPUT);
  pinMode(SPECIAL_LED, OUTPUT);
  digitalWrite(MON_LED, LOW);
  digitalWrite(TUE_LED, LOW);
  digitalWrite(WED_LED, LOW);
  digitalWrite(THU_LED, LOW);
  digitalWrite(SUN_LED, LOW);
  digitalWrite(SPECIAL_LED, LOW);

  lcd.setCursor(0, 0);
  lcd.print("Medicine Reminder");
  lcd.setCursor(0, 1);
  lcd.print("Initializing...");
  delay(1500);

  if (!rtc.begin()) {
    lcd.clear();
    lcd.print("RTC not found!");
    while (1);
  }
  if (rtc.lostPower()) rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));

  mcpInit(MCP1_ADDR);
  for (int i = 0; i < 21; i++) setLed(i, false);

  EEPROM.begin(10);
  loadRemindersFromEEPROM();
  printRemindersSerial();

  lcd.clear();
}
void saveRefillDayToEEPROM() {
  EEPROM.write(6, refillDay);
  EEPROM.commit();
}

void loadRefillDayFromEEPROM() {
  refillDay = EEPROM.read(6);
  if (refillDay < 0 || refillDay > 6) refillDay = 0;  // sanity check
}
void setRefillDay() {
  lcd.clear();
  lcd.print("Refill Day:");

  int tempDay = refillDay;
  
  while (true) {
    lcd.setCursor(0, 1);
    lcd.print(daysOfWeek[tempDay]);
    lcd.print("       ");  // clear extra chars

    if (digitalRead(incButton) == LOW) {
      tempDay = (tempDay + 1) % 7;
      delay(300);
    }

    if (digitalRead(decButton) == LOW) {
      tempDay = (tempDay + 6) % 7;  // decrement with wrap
      delay(300);
    }

    if (digitalRead(nextButton) == LOW) {
      refillDay = tempDay;
      saveRefillDayToEEPROM();

      lcd.clear();
      lcd.print("Refill Day Set");
      delay(1000);
      lcd.clear();
      return;
    }
  }
}


// ----------------- Loop -----------------
void loop() {
  ArduinoOTA.handle();

  DateTime now = rtc.now();
  checkIncomingSMS();
  // Display Time
  if (!refillAlertActive || (refillAlertActive && !refillAlertShown)) {
    lcd.setCursor(0, 0);
    lcd.print("Time:");
    printTwoDigits(now.hour());
    lcd.print(":");
    printTwoDigits(now.minute());
    lcd.print(":");
    printTwoDigits(now.second());

    // Display Day and Date
    lcd.setCursor(0, 1);
    lcd.print(daysOfWeek[now.dayOfTheWeek()]);
    lcd.print(" ");
    lcd.print(now.day());
    lcd.print("/");
    lcd.print(now.month());
    lcd.print("/");
    lcd.print(now.year());
    lcd.setCursor(14, 0);
    lcd.print("R");
    lcd.setCursor(13,1);
    lcd.print(daysOfWeek[refillDay]);
  }


  // ---------- Normal Reminder Setup ----------
  if (digitalRead(setButton) == LOW) setReminderMode();

  // ---------- Special Reminder Setup ----------
  if (digitalRead(specialButton) == LOW) setSpecialReminder();
  // refill button
  if (digitalRead(refillButton) == LOW) {
      Serial.println("Refill button pressed!");
      setRefillDay();
}

      
  // ---------- Check Normal Reminders ----------
  static int lastTriggeredMinute[3] = {-1, -1, -1};
  int day = now.dayOfTheWeek();

  for (int i = 0; i < 3; i++) {
    if (now.hour() == reminderHours[i] &&
        now.minute() == reminderMinutes[i] &&
        now.minute() != lastTriggeredMinute[i]) {
      lastTriggeredMinute[i] = now.minute();
      alarmActive = true;
      activeLedIndex = slotLedMap[day][i];
      alarmStartMillis = millis();
    }
  }

  // ---------- Check Special Reminder ----------
  if (specialModeActive) {
    unsigned long currentMillis = millis();
    if (currentMillis >= nextSpecialMillis) {
      alarmActive = true;
      activeLedIndex = 21; // special LED index
      alarmStartMillis = millis();
      nextSpecialMillis = currentMillis + (intervalhours * 3600000UL);
    }
  }

  if (alarmActive) handleAlarm();

  // Handle SPECIAL_LED blinking
  if (specialModeActive && alarmActive && activeLedIndex == 21) {
    unsigned long elapsed = millis() - alarmStartMillis;
    if (elapsed <= alarmDuration) {
      digitalWrite(SPECIAL_LED, ((elapsed / 500) % 2 == 0)); // blink 1 Hz
    } else {
      digitalWrite(SPECIAL_LED, LOW); // turn off after 1 min
    }
  }
  if (refillAlertActive) {
    unsigned long nowMillis = millis();
    if (nowMillis - refillAlertStartMillis >= refillAlertDelay) {
    // Show refill alert if not already shown
      if (!refillAlertShown) {
        lcd.clear();
        lcd.print("Refill the box!");
        digitalWrite(BUZZER_PIN, HIGH);
        refillAlertShown = true;
      }
    }
  }
  else {
  // Ensure buzzer off if refill alert not active
    digitalWrite(BUZZER_PIN, LOW);
  }
    // ---------- Search Mode Operation ----------
  if (searchModeActive) {
    unsigned long elapsed = millis() - searchStartMillis;
    if (elapsed <= searchDuration) {
      // Blink all LEDs and buzzer
      bool blinkState = ((elapsed / 500) % 2 == 0);
      digitalWrite(BUZZER_PIN, blinkState);

      // Blink all LEDs (0–15 MCP + direct ones)
      for (int i = 0; i < 22; i++) {
        setLed(i, blinkState);
      }
    } else {
      // Stop blinking after 1 minute
      searchModeActive = false;
      digitalWrite(BUZZER_PIN, LOW);
      for (int i = 0; i < 22; i++) {
        setLed(i, false);
      }
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Search Mode Ended");
      delay(2000);
      Serial.println("Search mode ended.");
    }
  }

  delay(200);
  // Reset refill alert on refillButton press
  if (refillAlertActive && digitalRead(refillButton) == LOW) {
    refillAlertActive = false;
    digitalWrite(BUZZER_PIN, LOW);
    lcd.clear();
    delay(500);
  }

}

// ----------------- Set Reminder Mode -----------------
void setReminderMode() {
  int reminderIndex = 0;
  int stage = 0;
  lcd.clear();
  lcd.print("Set Reminders");
  delay(500);

  while (reminderIndex < 3) {
    lcd.setCursor(0, 0);
    lcd.print("   Reminder ");
    lcd.print(reminderIndex + 1);
    lcd.setCursor(0, 1);
    printTwoDigits(reminderHours[reminderIndex]);
    lcd.print(":");
    printTwoDigits(reminderMinutes[reminderIndex]);

    if (digitalRead(incButton) == LOW) {
      if (stage == 0)
        reminderHours[reminderIndex] = (reminderHours[reminderIndex] + 1) % 24;
      else
        reminderMinutes[reminderIndex] = (reminderMinutes[reminderIndex] + 1) % 60;
      delay(300);
    }

    if (digitalRead(decButton) == LOW) {
      if (stage == 0)
        reminderHours[reminderIndex] = (reminderHours[reminderIndex] + 23) % 24;
      else
        reminderMinutes[reminderIndex] = (reminderMinutes[reminderIndex] + 59) % 60;
      delay(300);
    }

    if (digitalRead(nextButton) == LOW) {
      stage++;
      while (digitalRead(nextButton) == LOW);
      if (stage > 1) {
        stage = 0;
        reminderIndex++;
        if (reminderIndex >= 3) {
          saveRemindersToEEPROM();
          printRemindersSerial();
          lcd.clear();
          lcd.print("Reminders Saved");
          delay(1000);
          lcd.clear();
          return;
        }
      }
    }
  }
}

// ----------------- Set Special Reminder -----------------
void setSpecialReminder() {
  lcd.clear();
  lcd.print("Set Special Time");
  delay(500);

  int stage = 0;
  int tempHour = specialHour;
  int tempMinute = specialMinute;
  int tempInterval = intervalhours;

  while (true) {
    lcd.setCursor(0, 0);
    if (stage < 2) {
      lcd.print("init_Time: ");
      printTwoDigits(tempHour);
      lcd.print(":");
      printTwoDigits(tempMinute);
    } else {
      lcd.print("Interval : ");
      lcd.setCursor(10, 0);
      lcd.print(tempInterval);
      lcd.print(" hrs ");
    }

    lcd.setCursor(0, 1);
    if (stage == 0) lcd.print("Set Hour press N");
    else if (stage == 1) lcd.print("Set Min  press N");
    else lcd.print("Set Interval    ");

    if (digitalRead(incButton) == LOW) {
      if (stage == 0) tempHour = (tempHour + 1) % 24;
      else if (stage == 1) tempMinute = (tempMinute + 1) % 60;
      else if (stage == 2) tempInterval = (tempInterval + 1) % 60;
      delay(250);
    }

    if (digitalRead(decButton) == LOW) {
      if (stage == 0) tempHour = (tempHour + 23) % 24;
      else if (stage == 1) tempMinute = (tempMinute + 59) % 60;
      else if (stage == 2) tempInterval = (tempInterval + 59) % 60;
      delay(250);
    }

    if (digitalRead(nextButton) == LOW) {
      stage++;
      while (digitalRead(nextButton) == LOW);
      if (stage > 2) {
        specialHour = tempHour;
        specialMinute = tempMinute;
        intervalhours = tempInterval;

        DateTime now = rtc.now();
        unsigned long nowMillis = millis();
        long delayUntilStart =
          ((specialHour * 3600UL + specialMinute * 60UL) -
           (now.hour() * 3600UL + now.minute() * 60UL + now.second())) * 1000L;
        if (delayUntilStart < 0) delayUntilStart += 86400000UL;

        nextSpecialMillis = nowMillis + delayUntilStart;
        specialModeActive = true;

        lcd.clear();
        lcd.print("Special Rem Set!");
        delay(1000);
        lcd.clear();
        return;
      }
    }
  }
}

// ----------------- Handle Alarm -----------------
void handleAlarm() {
  unsigned long elapsed = millis() - alarmStartMillis;
  static bool smsSentDelayed = false;  // Sent "delayed"
  static bool smsSentTaken = false;    // Sent "taken"
  static bool stateRecorded = false;   // Used to end alarm after action taken

  // Blinking LED for reminder active
  if (elapsed <= alarmDuration && !stateRecorded) {
    setLed(activeLedIndex, ((elapsed / 500) % 2 == 0));

    // Check reed switch state
    if (digitalRead(REED_PIN) == HIGH && !smsSentTaken) {  
      // Lid opened → patient took medicine
      digitalWrite(BUZZER_PIN, LOW);
      lcd.setCursor(0, 0);
      lcd.print("OPEN         ");
      delay(3000);

      SendMessage(caretakerNumber, "Medicine taken successfully.");
      Serial.println("SMS sent: Medicine taken successfully.");
      smsSentTaken = true;
      smsSentDelayed = true;  // Prevent “delayed” from sending after open
      stateRecorded = true;   // End alarm after open
    } 
    else if (digitalRead(REED_PIN) == LOW && !smsSentDelayed) {  
      // Lid closed → patient delayed
      digitalWrite(BUZZER_PIN, HIGH);
      lcd.setCursor(0, 0);
      lcd.print("CLOSED       ");
      delay(3000);

      SendMessage(caretakerNumber, "Medicine delayed! Please check the patient.");
      Serial.println("SMS sent: Medicine delayed!");
      smsSentDelayed = true;
    }
  } 
  else {
    // Stop blinking and buzzer after alarm time
    setLed(activeLedIndex, false);
    digitalWrite(BUZZER_PIN, LOW);

    // Reset states for next reminder
    alarmActive = false;
    int today = rtc.now().dayOfTheWeek();
    int reminderIndex = getReminderIndexFromLed(activeLedIndex, today);
    if (!refillAlertActive && today == refillDay && reminderIndex == 2) {  // 3rd reminder finished on refill day
      refillAlertActive = true;
      refillAlertStartMillis = millis();
      refillAlertShown = false;
    }
    activeLedIndex = -1;
    lcd.clear();
    lcd.print("Reminder Done");
    delay(500);

    // Reset SMS flags for next cycle
    smsSentDelayed = false;
    smsSentTaken = false;
    stateRecorded = false;
  }
}

