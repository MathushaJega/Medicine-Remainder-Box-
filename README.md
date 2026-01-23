# IoT-Based Medicine Reminder System (ESP32)

## Description
This project implements an IoT-enabled medicine reminder system designed for
elderly individuals living alone and patients who require remote caretaker
support. The system focuses on reliable medication scheduling, intake
verification, and remote monitoring using an ESP32-based embedded platform.

The device uses an RTC for accurate timekeeping and supports flexible reminder
schedules across multiple compartments. A magnetic reed sensor verifies medicine
intake by detecting lid openings at scheduled times, while visual and audio
indicators guide users to the correct medication. GSM connectivity enables
remote caretaker interaction and alert notifications.

## Features
- RTC-based accurate medication scheduling
- Three daily reminders across 21 compartments (7 days × 3 doses)
- Custom interval reminders and refill day alerts via push buttons
- Magnetic reed sensor–based intake verification
- Visual guidance using 22 LEDs
- Audio alerts using a buzzer
- GSM (SIM900A) communication for remote caretaker support
- SMS-based schedule configuration and updates
- Intake confirmation and delay alerts
- Device locate and acknowledgment functionality

## Design & Implementation
- Custom ESP32-based PCB designed using EasyEDA
- Integration of RTC, GSM module, sensors, LEDs, user interface, and power circuits
- 3D enclosure designed in FreeCAD for accessibility and compactness
- Battery-powered operation using a 12V lithium battery
- Multi-stage power regulation (5V and 3V) with onboard charging circuit
- Fully assembled and tested physical prototype

## Technologies Used
- ESP32 Microcontroller
- Embedded Systems
- PCB Design (EasyEDA)
- 3D Enclosure Design (FreeCAD)
- GSM Communication (SIM900A)
- Hardware soldering and system integration

## Author
Mathusha Jegakumaran
