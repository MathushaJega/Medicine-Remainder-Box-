#include <Wire.h>
#include <RTClib.h>
#include <LiquidCrystal.h>

// ---------------- LCD Connections (ESP32) ----------------
// RS and RW pins are not used (use EN=19, D4=18, D5=5, D6=4, D7=2)
const int rs = 23;  // Optional RS pin if used, otherwise connect to GND
const int en = 19;
const int d4 = 18;
const int d5 = 5;
const int d6 = 4;
const int d7 = 2;

LiquidCrystal lcd(rs, en, d4, d5, d6, d7);

// ---------------- RTC ----------------
RTC_DS1307 rtc;

// ---------------- Buttons (ESP32 GPIOs) ----------------
#define setButton 32
#define incButton 33
#define nextButton 25

int HOUR = 0, MINUT = 0, SECOND = 0;

void setup() {
  Wire.begin();
  rtc.begin();
  lcd.begin(16, 2);

  pinMode(setButton, INPUT_PULLUP);
  pinMode(incButton, INPUT_PULLUP);
  pinMode(nextButton, INPUT_PULLUP);

  lcd.setCursor(0, 0);
  lcd.print("Manual Time Set");
  delay(1500);
  lcd.clear();

  // If RTC not running, set current compile time
  if (!rtc.isrunning()) {
    rtc.adjust(DateTime(__DATE__, __TIME__));
  }
}

void loop() {
  if (digitalRead(setButton) == LOW) {
    setTimeManually();
  }

  displayTime();
  delay(500);
}

void setTimeManually() {
  int stage = 0; // 0=hour, 1=minute, 2=second

  DateTime now = rtc.now();
  HOUR = now.hour();
  MINUT = now.minute();
  SECOND = now.second();

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Set Time Mode");
  lcd.setCursor(0, 1);
  lcd.print("Press NEXT >>");

  // 🔹 Wait for NEXT button instead of delay
  while (digitalRead(nextButton) == HIGH);
  while (digitalRead(nextButton) == LOW);  // wait for release
  lcd.clear();

  while (true) {
    lcd.setCursor(0, 0);
    lcd.print("Set ");
    if (stage == 0) lcd.print("Hour  ");
    else if (stage == 1) lcd.print("Minute");
    else lcd.print("Second");

    lcd.setCursor(0, 1);
    lcd.print(HOUR);
    lcd.print(":");
    lcd.print(MINUT);
    lcd.print(":");
    lcd.print(SECOND);
    lcd.print("  ");

    // Increment button
    if (digitalRead(incButton) == LOW) {
      if (stage == 0) {
        HOUR = (HOUR + 1) % 24;
      } else if (stage == 1) {
        MINUT = (MINUT + 1) % 60;
      } else {
        SECOND = (SECOND + 1) % 60;
      }
      delay(300);
    }

    // Next button moves to next field
    if (digitalRead(nextButton) == LOW) {
      stage++;
      while (digitalRead(nextButton) == LOW); // wait release

      if (stage > 2) {
        rtc.adjust(DateTime(2025, 1, 1, HOUR, MINUT, SECOND));
        lcd.clear();
        lcd.print("Time Saved!");
        delay(1000);
        lcd.clear();
        return;
      }
    }
  }
}

void displayTime() {
  DateTime now = rtc.now();

  lcd.setCursor(0, 0);
  lcd.print("Time: ");
  lcd.print(now.hour());
  lcd.print(":");
  lcd.print(now.minute());
  lcd.print(":");
  lcd.print(now.second());

  lcd.setCursor(0, 1);
  lcd.print("Date: ");
  lcd.print(now.day());
  lcd.print("/");
  lcd.print(now.month());
  lcd.print("/");
  lcd.print(now.year());
}
