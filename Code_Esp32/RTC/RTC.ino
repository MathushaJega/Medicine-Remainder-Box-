#include <Wire.h>
#include <RTClib.h>

RTC_DS3231 rtc;  // or RTC_DS3231 rtc;

void setup() {
  Serial.begin(115200);
  Wire.begin();

  rtc.begin();

  // Uncomment this line once to set the time manually:
  rtc.adjust(DateTime(2025, 11, 3, 10, 19, 0));  
  //             YYYY, MM, DD, HH, MM, SS
  // Example above sets time to: 2025-Oct-25 15:30:00

  Serial.println("RTC time updated!");
}

void loop() {
  DateTime now = rtc.now();
  Serial.print(now.hour());
  Serial.print(":");
  Serial.println(now.minute());
  delay(1000);
}
