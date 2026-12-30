#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <MFRC522.h>
#include <LiquidCrystal.h>
#include <Servo.h>
#include <SoftwareSerial.h>
#define RFID_SS 10
#define RFID_RST A0
#define BUZZER 8
#define SERVO_PIN 9
#define PCF_ADDR 0x20
#define LOCK_ANGLE 0
#define UNLOCK_ANGLE 90
LiquidCrystal lcd(2,3,4,5,6,7);
MFRC522 rfid(RFID_SS, RFID_RST);
Servo latch;
SoftwareSerial esp(A1, A2);
const byte ALLOWED_UID[] = {
  0x00, 0x00, 0x00, 0x00
};
const char* PINS[] = {
  "0000", "0000", "0000"
};
const char KEYS[4][4] = {
  {'1','2','3','A'},
  {'4','5','6','B'},
  {'7','8','9','C'},
  {'*','0','#','D'}
};
enum State {
  WAIT_CARD,
  WAIT_PIN,
  WAIT_QR,
  OPEN
};
State state = WAIT_CARD;
String entered = "";
String espLine = "";
unsigned long stateSince = 0;
unsigned long lastKeyAt = 0;

bool keyHeld = false;

// LCD DISPLAY
void lcdMsg(const String &a, const String &b = "") {
  lcd.clear();
  lcd.setCursor(0,0);
  lcd.print(a.substring(0,16));
  lcd.setCursor(0,1);
  lcd.print(b.substring(0,16));
}

// BUZZER
void beep(unsigned int duration) {
  tone(BUZZER, 1800);
  delay(duration);
  noTone(BUZZER);
}

void shortBeeps(byte count) {
  for(byte i = 0; i < count; i++) {
    beep(200);
    if(i + 1 < count) {
      delay(150);
    }
  }
}

// LOCK DOOR
void resetDoor() {
  latch.write(LOCK_ANGLE);
  state = WAIT_CARD;
  entered = "";
  espLine = "";
  Serial.println("STATE: WAIT_CARD");
  Serial.println("SERVO: LOCKED");
  lcdMsg("Tap RFID card", "Door locked");
}

// ACCESS DENIED
void fail(const String &why) {
  Serial.print("ACCESS DENIED: ");
  Serial.println(why);
  lcdMsg("ACCESS DENIED", why);
  beep(5000);
  resetDoor();
}

// RFID AUTHENTICATION
bool authorizedCard() {
  if(rfid.uid.size != sizeof(ALLOWED_UID)) {
    return false;
  }
  for(byte i = 0; i < sizeof(ALLOWED_UID); i++) {
    if(rfid.uid.uidByte[i] != ALLOWED_UID[i]) {
      return false;
    }
  }
  return true;
}

// PCF8574
void writePCF(byte value) {
  Wire.beginTransmission(PCF_ADDR);
  Wire.write(value);
  Wire.endTransmission();
}
byte readPCF() {
  Wire.requestFrom((uint8_t)PCF_ADDR, (uint8_t)1);
  return Wire.available() ? Wire.read() : 0xFF;
}

// KEYPAD SCANNING
char scanKey() {
  for(byte row = 0; row < 4; row++) {
    byte out = 0xFF & ~(1 << row);
    writePCF(out);
    delayMicroseconds(150);
    byte pins = readPCF();
    for(byte col = 0; col < 4; col++) {
      if(!(pins & (1 << (col + 4)))) {
        writePCF(0xFF);
        return KEYS[row][col];
      }
    }
  }
  writePCF(0xFF);
  return 0;
}

// PIN AUTHENTICATION
void handleKey(char key) {
  if(key == '*') {
    entered = "";
  }
  else if(key == '#') {
    bool ok = false;
    for(const char* p : PINS) {
      if(entered == p) {
        ok = true;
      }
    }
    if(!ok) {
      fail("Wrong PIN");
      return;
    }
    Serial.println("PIN ACCEPTED");
    shortBeeps(2);
    entered = "";
    espLine = "";
    // Clear stale serial data
    while(esp.available()) {
      esp.read();
    }
    state = WAIT_QR;
    stateSince = millis();
    lcdMsg("PIN accepted", "Scan OLED QR");
    esp.listen();
    esp.println("ARM");
    Serial.println("STATE: WAIT_QR");
    Serial.println("TX TO ESP: ARM");
    return;
  }
  else if(key >= '0' && key <= '9'
          && entered.length() < 8) {
    entered += key;
  }
  String masked = "";
  for(unsigned int i = 0; i < entered.length(); i++) {
    masked += "*";
  }
  lcdMsg("Enter PIN + #", masked);
}

// ESP8266 COMMAND HANDLER
void handleEspLine(const String &msg) {
  Serial.print("RX FROM ESP: [");
  Serial.print(msg);
  Serial.println("]");
  Serial.print("CURRENT STATE: ");
  Serial.println((int)state);
  if(state != WAIT_QR) {
    Serial.println("COMMAND IGNORED: NOT WAIT_QR");
    return;
  }
  if(msg == "UNLOCK") {
    Serial.println("UNLOCK COMMAND ACCEPTED");
    latch.write(UNLOCK_ANGLE);
    state = OPEN;
    stateSince = millis();
    lcdMsg("ACCESS GRANTED", "Door unlocked");
    Serial.println("SERVO: UNLOCK COMMAND SENT");
    Serial.println("STATE: OPEN");
    shortBeeps(3);
    beep(1000);
  }
  else if(msg == "EXPIRED") {
    fail("QR expired");
  }
  else if(msg == "ERROR") {
    fail("Network error");
  }
  else {
    Serial.println("UNKNOWN ESP COMMAND");
  }
}

// SETUP
void setup() {
  Serial.begin(115200);
  esp.begin(9600);
  esp.listen();
  Wire.begin();
  writePCF(0xFF);
  SPI.begin();
  rfid.PCD_Init();
  pinMode(BUZZER, OUTPUT);
  lcd.begin(16,2);
  latch.attach(SERVO_PIN);
  Serial.println("------------------------");
  Serial.println("SMART DOOR LOCK STARTED");
  Serial.println("ESP SERIAL: 9600 BAUD");
  Serial.println("------------------------");
  resetDoor();
}

// MAIN LOOP
void loop() {
  // Receive ESP8266 commands
  while(esp.available()) {
    char c = esp.read();
    Serial.print("RX BYTE: ");
    Serial.println((uint8_t)c);
    if(c == '\n') {
      espLine.trim();
      if(espLine.length() > 0) {
        handleEspLine(espLine);
      }
      espLine = "";
    }
    else if(c != '\r' && espLine.length() < 32) {
      espLine += c;
    }
  }
  // RFID scanning
  if(state == WAIT_CARD &&
     rfid.PICC_IsNewCardPresent() &&
     rfid.PICC_ReadCardSerial()) {
    bool ok = authorizedCard();
    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();
    if(ok) {
      Serial.println("RFID ACCEPTED");
      state = WAIT_PIN;
      stateSince = millis();
      entered = "";
      Serial.println("STATE: WAIT_PIN");
      lcdMsg("Card accepted", "Enter PIN + #");
      beep(200);
    }
    else {
      fail("Unknown card");
    }
  }
  // Keypad
  if(state == WAIT_PIN) {
    char k = scanKey();
    if(k && !keyHeld && millis() - lastKeyAt > 100) {
      keyHeld = true;
      lastKeyAt = millis();
      handleKey(k);
    }
    if(!k) {
      keyHeld = false;
    }
    if(state == WAIT_PIN &&
       millis() - stateSince > 30000) {
      fail("PIN timeout");
    }
  }
  // QR timeout
  if(state == WAIT_QR &&
     millis() - stateSince > 65000) {
    esp.println("CANCEL");
    Serial.println("TX TO ESP: CANCEL");
    fail("QR timeout");
  }
  // Automatic locking
  if(state == OPEN &&
     millis() - stateSince >= 5000) {
    Serial.println("AUTO LOCK ACTIVATED");
    resetDoor();
    beep(200);
  }
}
