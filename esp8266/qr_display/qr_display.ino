#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <SoftwareSerial.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <qrcode.h>
#include <ArduinoJson.h>

// Replace with your own settings. Never share your password/device key.
const char* WIFI_SSID = "YOUR_WIFI_NAME";
const char* WIFI_PASSWORD = "YOUR_WIFI_PASSWORD";
const char* SERVER = "http://YOUR_SERVER_IP:3000"; // Mac IP may change
const char* DEVICE_KEY = "YOUR_DEVICE_KEY";

// OLED: SDA D2, SCL D1. Arduino serial: ESP RX D5, ESP TX D6.
SoftwareSerial uno(D5, D6); // RX, TX
Adafruit_SSD1306 oled(128,64,&Wire,-1);
QRCode qr;
uint8_t qrData[128];
String challenge = "";
String serialLine = "";
unsigned long lastPoll = 0;
unsigned long qrStart = 0;
bool waiting = false;

void showText(const String &a, const String &b="") {
  oled.clearDisplay(); oled.setTextColor(SSD1306_WHITE); oled.setTextSize(1);
  oled.setCursor(0,12); oled.println(a); oled.setCursor(0,30); oled.println(b); oled.display();
}
void showQR(const String &code) {
  qrcode_initText(&qr,qrData,1,ECC_LOW,code.c_str());
  oled.fillScreen(SSD1306_WHITE);
  int scale=2, x=(128-qr.size*scale)/2, y=(64-qr.size*scale)/2;
  for(int yy=0;yy<qr.size;yy++) for(int xx=0;xx<qr.size;xx++)
    if(qrcode_getModule(&qr,xx,yy)) oled.fillRect(x+xx*scale,y+yy*scale,scale,scale,SSD1306_BLACK);
  oled.display();
}
int request(const String &route,const String &method,String &body) {
  WiFiClient client; HTTPClient http;
  http.begin(client,String(SERVER)+route);
  http.addHeader("X-Device-Key",DEVICE_KEY);
  http.setTimeout(3500);
  int code;
  if(method=="POST") {http.addHeader("Content-Type","application/json");code=http.POST("{}");}
  else code=http.GET();
  body = code>0 ? http.getString() : "";
  http.end();return code;
}
void cancelQR() {
  waiting=false;challenge="";showText("Scan cancelled");
}
void armQR() {
  if(WiFi.status()!=WL_CONNECTED) {uno.println("ERROR");showText("WiFi offline");return;}
  showText("Requesting QR...");
  String response;
  int code=request("/device/challenge","POST",response);
  if(code!=201){Serial.printf("Issue error: %d %s\n",code,response.c_str());uno.println("ERROR");showText("Backend error",String(code));return;}
  JsonDocument doc;
  if(deserializeJson(doc,response)){uno.println("ERROR");showText("Bad server JSON");return;}
  challenge=doc["challenge"].as<String>();
  if(challenge.length()!=20){uno.println("ERROR");showText("Bad QR token");return;}
  waiting=true;qrStart=millis();lastPoll=0;
  showQR(challenge);
  Serial.println("QR displayed; scan it with the website.");
}
void setup() {
  Serial.begin(115200);uno.begin(9600);
  Wire.begin(D2,D1);
  if(!oled.begin(SSD1306_SWITCHCAPVCC,0x3C)){Serial.println("OLED missing");while(true)delay(1000);}
  showText("Connecting WiFi...");
  WiFi.mode(WIFI_STA);WiFi.begin(WIFI_SSID,WIFI_PASSWORD);
  unsigned long t=millis();while(WiFi.status()!=WL_CONNECTED && millis()-t<20000){delay(300);}
  if(WiFi.status()==WL_CONNECTED){showText("WiFi connected","Ready for RFID");Serial.println(WiFi.localIP());}
  else showText("WiFi failed","Check hotspot");
}
void loop() {
  while(uno.available()) {
    char c=uno.read();
    if(c=='\n') {
      serialLine.trim();
      if(serialLine=="ARM") armQR();
      else if(serialLine=="CANCEL") cancelQR();
      serialLine="";
    } else if(c!='\r' && serialLine.length()<32) serialLine+=c;
  }
  if(waiting && millis()-qrStart>=60000) {uno.println("EXPIRED");cancelQR();showText("QR expired","Tap card again");}
  if(waiting && millis()-lastPoll>=1800) {
    lastPoll=millis();
    if(WiFi.status()!=WL_CONNECTED) {uno.println("ERROR");cancelQR();return;}
    String response;
    int code=request("/device/status?challenge="+challenge,"GET",response);
    if(code==200){
      JsonDocument doc;
      if(!deserializeJson(doc,response)) {
        String status=doc["status"].as<String>();
        if(status=="GRANTED") {uno.println("UNLOCK");waiting=false;challenge="";showText("ACCESS GRANTED","Door opening...");}
        else if(status=="EXPIRED") {uno.println("EXPIRED");cancelQR();}
      }
    }
  }
  delay(10);
}
