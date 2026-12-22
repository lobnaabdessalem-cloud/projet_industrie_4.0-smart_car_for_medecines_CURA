#include "p.h"
#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <SPI.h>
#include <MFRC522.h>
#include <ESP32Servo.h>

// =================================
// PINS
// =================================

#define SS_PIN 5
#define RST_PIN 17

#define SCK_PIN 18
#define MISO_PIN 19
#define MOSI_PIN 23

#define SERVO_PIN 25

#define LCD_SDA 21
#define LCD_SCL 22

// =================================
// LCD
// =================================

LiquidCrystal_I2C lcd(0x27, 16, 2);

String lcdLine1 = "CURA";
String lcdLine2 = "INITIALISATION";

// =================================
// RFID
// =================================

MFRC522 rfid(SS_PIN, RST_PIN);

String authorizedUID = "139A4895";

String lastUID = "AUCUNE CARTE";
String robotStatus = "CURA READY";

// =================================
// SERVO
// =================================

Servo myServo;

#define BOX_CLOSED 90
#define BOX_OPEN 0

const unsigned long OPEN_TIME = 5000;

bool servoOpen = false;
unsigned long servoOpenTime = 0;

// =================================
// WIFI
// =================================

const char* ssid = "Robot_Medicament";
const char* password = "medicament123";

WebServer server(80);

// =================================
// LCD FUNCTION
// =================================

void showLCD(String line1, String line2) {

  lcdLine1 = line1.substring(0, 16);
  lcdLine2 = line2.substring(0, 16);

  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print(lcdLine1);

  lcd.setCursor(0, 1);
  lcd.print(lcdLine2);
}

// =================================
// JSON ESCAPE
// =================================

String jsonEscape(String value) {

  value.replace("\\", "\\\\");
  value.replace("\"", "\\\"");
  value.replace("\n", " ");
  value.replace("\r", " ");

  return value;
}

// =================================
// OPEN BOX
// =================================

void openBox() {

  myServo.write(BOX_OPEN);

  servoOpen = true;
  servoOpenTime = millis();

  robotStatus = "ACCESS GRANTED";

  showLCD("ACCESS GRANTED", "BOX OPEN");

  Serial.println("ACCESS GRANTED");
  Serial.println("BOX OPEN");
}

// =================================
// CLOSE BOX
// =================================

void closeBox() {

  myServo.write(BOX_CLOSED);

  servoOpen = false;

  robotStatus = "BOX CLOSED";

  showLCD("CURA", "BOX CLOSED");

  Serial.println("BOX CLOSED");
}

// =================================
// READ RFID UID
// =================================

String readUID() {

  String cardUID = "";

  for (byte i = 0; i < rfid.uid.size; i++) {

    if (rfid.uid.uidByte[i] < 0x10) {
      cardUID += "0";
    }

    cardUID += String(rfid.uid.uidByte[i], HEX);
  }

  cardUID.toUpperCase();

  return cardUID;
}

// =================================
// DASHBOARD HTML
// =================================

const char webpage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="fr">

<head>

<meta charset="UTF-8">

<meta name="viewport"
content="width=device-width, initial-scale=1">

<title>CURA Dashboard</title>

<style>
* {
  box-sizing: border-box;
}
  background:
    url("data:image/svg+xml,<svg xmlns='http://www.w3.org/2000/svg' width='220' height='220' fill='white' opacity='0.16'><g transform='rotate(35 55 55)'><rect x='25' y='43' width='60' height='24' rx='12'/></g><path d='M150 40h16v18h18v16h-18v18h-16V74h-18V58h18z'/><circle cx='60' cy='160' r='20'/><g transform='rotate(-30 165 165)'><rect x='137' y='154' width='56' height='22' rx='11'/></g></svg>"),
    linear-gradient(110deg, #7900b8, #5900a8, #4000a0, #3736c9);
  background-attachment: fixed;
.container {
  max-width: 480px;
  margin: auto;
}

h1 {
  text-align: center;
  font-size: 34px;
  letter-spacing: 4px;
}

.subtitle {
  text-align: center;
  opacity: 0.8;
}

.card {
  background: rgba(255,255,255,0.13);
  backdrop-filter: blur(12px);
  border: 1px solid rgba(255,255,255,0.2);
  border-radius: 18px;
  padding: 20px;
  margin-top: 20px;
  box-shadow: 0 8px 25px #16002c44;
}

h3 {
  margin-top: 0;
}

.info {
  line-height: 2;
}

.value {
  font-weight: bold;
  color: #e0aaff;
}

.lcd {
  background: #263d22;
  color: #b8ed87;
  padding: 16px 8px;
  border: 6px solid #526c46;
  border-radius: 9px;
  font-family: monospace;
  font-size: 16px;
  font-weight: bold;
  white-space: pre;
  overflow: hidden;
  line-height: 2;
}

input {
  width: 100%;
  padding: 14px;
  border: none;
  border-radius: 9px;
  margin: 12px 0;
  font-size: 16px;
}

button {
  width: 100%;
  padding: 14px;
  border: none;
  border-radius: 9px;
  background: #c77dff;
  color: #260047;
  font-weight: bold;
  font-size: 16px;
  cursor: pointer;
}

button:active {
  transform: scale(0.97);
}

#result {
  text-align: center;
  margin-top: 12px;
}

.footer {
  text-align: center;
  margin-top: 25px;
  opacity: 0.7;
}

</style>

</head>

<body>

<div class="container">

<h1>CURA</h1>

<p class="subtitle">
Smart Medication Box
</p>

<div class="card info">

<h3>System Status</h3>

Etat:
<span class="value" id="status">Loading...</span>

<br>

RFID UID:
<span class="value" id="uid">--</span>

<br>

Box:
<span class="value" id="box">--</span>

</div>

<div class="card">

<h3>LCD DISPLAY 16x2</h3>

<div class="lcd" id="lcd">
CURA
INITIALISATION
</div>

</div>

<div class="card">

<h3>Send Message To LCD</h3>

<input
type="text"
id="message"
maxlength="32"
placeholder="Write your message..."
>

<button onclick="sendMessage()">
SEND TO LCD
</button>

<p id="result"></p>

</div>

<div class="card">

<h3>Instructions</h3>

<p>1. Connect to CURA Wi-Fi.</p>

<p>2. Scan your RFID card.</p>

<p>3. Authorized card opens the box.</p>

<p>4. Box closes automatically after 5 seconds.</p>

<p>5. Send messages directly to LCD.</p>

</div>

<div class="footer">
CURA - Smart Medication System
</div>

</div>

<script>

async function updateDashboard() {

  try {

    const response = await fetch('/status');

    const data = await response.json();

    document.getElementById('status').innerText =
      data.status;

    document.getElementById('uid').innerText =
      data.uid;

    document.getElementById('box').innerText =
      data.box;

    document.getElementById('lcd').innerText =
      data.lcd1.padEnd(16, ' ').slice(0,16)
      + '\n' +
      data.lcd2.padEnd(16, ' ').slice(0,16);

  }

  catch(error) {

    document.getElementById('status').innerText =
      "ESP32 DISCONNECTED";

  }

}

async function sendMessage() {

  const message =
    document.getElementById('message').value;

  const result =
    document.getElementById('result');

  if (message.trim() === "") {

    result.innerText = "Write a message first!";
    return;

  }

  try {

    const response = await fetch('/message', {

      method: 'POST',

      headers: {
        'Content-Type':
        'application/x-www-form-urlencoded'
      },

      body: 'text=' + encodeURIComponent(message)

    });

    result.innerText = await response.text();

    updateDashboard();

  }

  catch(error) {

    result.innerText = "Connection error";

  }

}

setInterval(updateDashboard, 1000);

updateDashboard();

</script>

</body>
</html>
)rawliteral";

// =================================
// DASHBOARD ROOT
// =================================

void handleRoot() {

  server.send_P(200, "text/html", webpage);

}

// =================================
// DASHBOARD MESSAGE TO LCD
// =================================

void handleMessage() {

  if (!server.hasArg("text")) {

    server.send(400, "text/plain", "Message missing");
    return;

  }

  String message = server.arg("text");

  message.trim();

  message.replace("\n", " ");
  message.replace("\r", " ");

  if (message.length() > 32) {
    message = message.substring(0, 32);
  }

  if (message.length() == 0) {

    server.send(400, "text/plain", "Empty message");
    return;

  }

  String line1 = message.substring(
    0, min((int)message.length(), 16)
  );

  String line2 = "";

  if (message.length() > 16) {
    line2 = message.substring(16, 32);
  }

  robotStatus = "DASHBOARD MESSAGE";

  showLCD(line1, line2);

  Serial.print("LCD MESSAGE: ");
  Serial.println(message);

  server.send(200, "text/plain", "Message sent to LCD!");

}

// =================================
// DASHBOARD STATUS
// =================================

void handleStatus() {

  String json = "{";

  json += "\"status\":\"" +
          jsonEscape(robotStatus) + "\",";

  json += "\"uid\":\"" +
          jsonEscape(lastUID) + "\",";

  json += "\"box\":\"" +
          String(servoOpen ? "OPEN" : "CLOSED") + "\",";

  json += "\"lcd1\":\"" +
          jsonEscape(lcdLine1) + "\",";

  json += "\"lcd2\":\"" +
          jsonEscape(lcdLine2) + "\"";

  json += "}";

  server.send(200, "application/json", json);

}

// =================================
// RFID MANAGEMENT
// =================================

void checkRFID() {

  if (!rfid.PICC_IsNewCardPresent()) {
    return;
  }

  if (!rfid.PICC_ReadCardSerial()) {
    return;
  }

  String scannedUID = readUID();

  lastUID = scannedUID;

  Serial.print("CARD UID: ");
  Serial.println(scannedUID);

  if (scannedUID == authorizedUID) {

    openBox();

  }

  else {

    robotStatus = "ACCESS DENIED";

    showLCD("ACCESS DENIED", "INVALID CARD");

    Serial.println("ACCESS DENIED");

  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();

}

// =================================
// SETUP
// =================================

void setup() {
  server.on("p.jpg", []() {
    server.send_P(200, "image/jpeg", (PGM_P)photo_jpg, photo_jpg_len);
  });
  Serial.begin(115200);

  delay(500);

  // LCD

  Wire.begin(LCD_SDA, LCD_SCL);

  lcd.init();
  lcd.backlight();

  showLCD("CURA", "INITIALISATION");

  // SERVO

  myServo.setPeriodHertz(50);

  myServo.attach(SERVO_PIN, 500, 2400);

  myServo.write(BOX_CLOSED);

  // RFID

  SPI.begin(
    SCK_PIN,
    MISO_PIN,
    MOSI_PIN,
    SS_PIN
  );

  rfid.PCD_Init();

  delay(100);

  byte version = rfid.PCD_ReadRegister(
    rfid.VersionReg
  );

  Serial.print("RFID VERSION: 0x");
  Serial.println(version, HEX);

  // WIFI

  WiFi.mode(WIFI_AP);

  bool wifiOK = WiFi.softAP(ssid, password);

  if (wifiOK) {

    Serial.println("WIFI STARTED");

    Serial.print("SSID: ");
    Serial.println(ssid);

    Serial.print("IP ADDRESS: ");
    Serial.println(WiFi.softAPIP());

  }

  else {

    Serial.println("WIFI FAILED");

  }

  // SERVER

  server.on("/", HTTP_GET, handleRoot);

  server.on("/message", HTTP_POST, handleMessage);

  server.on("/status", HTTP_GET, handleStatus);

  server.begin();

  robotStatus = "CURA READY";

  showLCD("CURA READY", "SCAN RFID CARD");

  Serial.println("CURA READY");

  Serial.println("DASHBOARD READY");

}

// =================================
// LOOP
// =================================

void loop() {

  // Dashboard requests

  server.handleClient();

  // RFID

  checkRFID();

  // Automatic box closing

  if (servoOpen &&
      millis() - servoOpenTime >= OPEN_TIME) {

    closeBox();

  }

}
