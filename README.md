# Three-Factor Smart Door Lock
RFID card, keypad PIN and a one-time QR code. Built as a team of four.

The Arduino and ESP8266 sketches are the project code, with private values replaced.
The server and web app are a reference rewrite based on the report.

## Run it
1. In Firebase, enable Email/Password sign-in, add your user and create a Realtime Database (locked mode).
2. Save the service account key as `server/serviceAccountKey.json`.
3. In `server`, copy `.env.example` to `.env`, fill it in, then run `npm install` and `npm start`.
4. Paste your Firebase web settings into `web-app/app.js`.
5. Install the Adafruit SSD1306, Adafruit GFX, QRCode (Richard Moore) and ArduinoJson (v7) libraries.
   Set Wi-Fi, server IP and device key in the ESP8266 sketch and upload it.
6. Set your card ID and PINs in the Arduino sketch and upload it.
7. On your phone (same Wi-Fi), open `http://LAPTOP_IP:3000`. Use the image-file scan
   option if the browser blocks the live camera (it needs HTTPS).
