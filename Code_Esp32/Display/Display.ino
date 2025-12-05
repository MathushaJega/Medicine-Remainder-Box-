#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// --- LCD I2C address and size ---
LiquidCrystal_I2C lcd(0x27, 16, 2);

void setup() {
  lcd.init();           // Initialize the LCD
  lcd.backlight();      // Turn on the LCD backlight
  lcd.print("Hello, World!"); // Display message
}

void loop() {
  // No repeating tasks
}
