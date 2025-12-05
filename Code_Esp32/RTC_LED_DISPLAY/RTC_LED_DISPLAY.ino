#include <Wire.h>
#include <RTClib.h>
#include <LiquidCrystal.h>

// ----------------- LCD Pins (ESP32) -----------------
const int rs = 23, en = 19, d4 = 18, d5 = 5, d6 = 4, d7 = 2;
LiquidCrystal lcd(rs, en, d4, d5, d6, d7);

// ----------------- RTC -----------------
RTC_DS3231 rtc;

// ----------------- LED -----------------
const int ledPin = 13;

// ----------------- Alarm Time -----------------
const int alarmHour = 16;     // 9:05 AM
const int alarmMinute = 01;
const unsigned long alarmDuration = 5UL * 60UL * 1000UL; // 5 minutes

// ----------------- Timing -----------------
unsigned long alarmStartMillis = 0;
bool alarmActive = false;

void setup() {
  Serial.begin(9600);

  lcd.begin(16, 2);
  lcd.setCursor(0, 0);
  lcd.print("Medicine Reminder");
  lcd.setCursor(0, 1);
  lcd.print("Initializing...");

  pinMode(ledPin, OUTPUT);

  // RTC I2C initialization for ESP32
  Wire.begin(21, 22);  // SDA=GPIO21, SCL=GPIO22

  if (!rtc.begin()) {
    lcd.clear();
    lcd.print("RTC not found!");
    while (1);
  }

  if (rtc.lostPower()) {
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__))); // set time to compile time
  }

  delay(2000);
  lcd.clear();
}

void loop() {
  DateTime now = rtc.now();

  // Display current time
  lcd.setCursor(0, 0);
  lcd.print("Time: ");
  printTwoDigits(now.hour());
  lcd.print(":");
  printTwoDigits(now.minute());
  lcd.print(":");
  printTwoDigits(now.second());

  lcd.setCursor(0, 1);
  lcd.print("Date: ");
  lcd.print(now.day());
  lcd.print("/");
  lcd.print(now.month());
  lcd.print("/");
  lcd.print(now.year());

  // Start alarm at set time
  if (!alarmActive && now.hour() == alarmHour && now.minute() == alarmMinute && now.second() == 0) {
    alarmActive = true;
    alarmStartMillis = millis();
  }

  // Run alarm for 5 minutes
  if (alarmActive) {
    unsigned long elapsed = millis() - alarmStartMillis;
    if (elapsed <= alarmDuration) {
      if ((elapsed / 500) % 2 == 0)
        digitalWrite(ledPin, HIGH);
      else
        digitalWrite(ledPin, LOW);
    } else {
      digitalWrite(ledPin, LOW);
      alarmActive = false;
      lcd.clear();
      lcd.setCursor(0, 0);
      lcd.print("Reminder Done!");
    }
  }

  delay(500); // small delay to prevent LCD flicker
}

// Helper function to print 2 digits
void printTwoDigits(int num) {
  if (num < 10) lcd.print("0");
  lcd.print(num);
}
