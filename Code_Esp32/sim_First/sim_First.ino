/*
   GSM SIM900A MINI V3.9.2 with ESP32
   ----------------------------------
   Connections:
   - GSM TX → GPIO16 (RX2)
   - GSM RX → GPIO17 (TX2)
   - GSM VCC → 5V
   - GSM GND → GND (common ground with ESP32)

   Note: SIM900A works at 5V TTL, use a voltage divider on ESP32 TX if needed.
*/

#include <HardwareSerial.h>

HardwareSerial GSM(2);  // Use UART2 (GPIO16 = RX2, GPIO17 = TX2)
char msg;
char call;

void setup() {
  GSM.begin(9600, SERIAL_8N1, 16, 17); // RX, TX for GSM
  Serial.begin(9600); // Serial Monitor

  Serial.println("GSM SIM900A BEGIN");
  Serial.println("Enter character for control option:");
  Serial.println("h : to disconnect a call");
  Serial.println("i : to receive a call");
  Serial.println("s : to send message");
  Serial.println("c : to make a call");
  Serial.println("e : to redial");
  Serial.println();
  delay(100);
}

void loop() {
  if (Serial.available() > 0) {
    switch (Serial.read()) {
      case 's':
        SendMessage();
        break;
      case 'c':
        MakeCall();
        break;
      case 'h':
        HangupCall();
        break;
      case 'e':
        RedialCall();
        break;
      case 'i':
        ReceiveCall();
        break;
    }
  }

  if (GSM.available() > 0) {
    Serial.write(GSM.read());
  }
}

void SendMessage() {
  GSM.println("AT+CMGF=1"); // Set text mode
  delay(1000);
  GSM.println("AT+CMGS=\"+94760072991\""); // Replace with your number
  delay(1000);
  GSM.println("sim900a sms"); // SMS content
  delay(100);
  GSM.write(26); // CTRL+Z to send
  delay(1000);
}

void ReceiveMessage() {
  GSM.println("AT+CNMI=2,2,0,0,0"); // Receive SMS live
  delay(1000);
  if (GSM.available() > 0) {
    msg = GSM.read();
    Serial.print(msg);
  }
}

void MakeCall() {
  GSM.println("ATD+94760072991;"); // Dial number
  Serial.println("Calling...");
  delay(1000);
}

void HangupCall() {
  GSM.println("ATH");
  Serial.println("Hangup Call");
  delay(1000);
}

void ReceiveCall() {
  GSM.println("ATA"); // Answer call
  delay(1000);
  if (GSM.available() > 0) {
    call = GSM.read();
    Serial.print(call);
  }
}

void RedialCall() {
  GSM.println("ATDL");
  Serial.println("Redialing");
  delay(1000);
}
