#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <SPI.h>
#include <MFRC522.h>
#include <ESP32Servo.h>

// =====================================================
// CURA - Smart Medication Box
// ESP32 + RC522 RFID + Servo + I2C LCD 16x2
// =====================================================

// -------------------- PINS ---------------------------
#define SS_PIN    5
#define RST_PIN   27
#define SCK_PIN   18
#define MISO_PIN  19
#define MOSI_PIN  23

#define SERVO_PIN 25
#define LCD_SDA   21
#define LCD_SCL   22

// -------------------- DEVICES ------------------------
LiquidCrystal_I2C lcd(0x27, 16, 2);
MFRC522 rfid(SS_PIN, RST_PIN);
Servo myServo;
WebServer server(80);

// -------------------- WIFI ACCESS POINT --------------
const char* ssid = "Robot_Medicament";
const char* password = "medicament123";

// -------------------- RFID ----------------------------
// Replace this example UID with the UID of your own card.
String authorizedUID = "139A4895";
String lastUID = "AUCUNE CARTE";

// -------------------- SERVO ---------------------------
const int BOX_CLOSED = 90;
const int BOX_OPEN = 0;
const unsigned long OPEN_TIME = 5000;

bool servoOpen = false;
unsigned long servoOpenTime = 0;

// -------------------- SYSTEM STATE --------------------
String robotStatus = "CURA READY";
String lcdLine1 = "CURA READY";
String lcdLine2 = "SCAN RFID CARD";

// Doctor prescription (stored in ESP32 RAM; lost after power-off)
String medicineName = "NO MEDICINE";
String medicineDose = "0";
String medicineTime = "--:--";
bool prescriptionSaved = false;

// =====================================================
// LCD HELPERS
// =====================================================
String lcdText(String value) {
  value.replace("\r", " ");
  value.replace("\n", " ");
  if (value.length() > 16) value = value.substring(0, 16);
  return value;
}

void showLCD(String line1, String line2) {
  lcdLine1 = lcdText(line1);
  lcdLine2 = lcdText(line2);

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(lcdLine1);
  lcd.setCursor(0, 1);
  lcd.print(lcdLine2);
}

// =====================================================
// JSON HELPER
// =====================================================
String jsonEscape(String value) {
  value.replace("\\", "\\\\");
  value.replace("\"", "\\\"");
  value.replace("\n", " ");
  value.replace("\r", " ");
  return value;
}

// =====================================================
// SERVO / BOX
// =====================================================
void openBox() {
  myServo.write(BOX_OPEN);
  servoOpen = true;
  servoOpenTime = millis();
  robotStatus = "ACCESS GRANTED";

  if (prescriptionSaved) {
    showLCD(medicineName, "TAKE " + medicineDose + " AT " + medicineTime);
  } else {
    showLCD("ACCESS GRANTED", "NO PRESCRIPTION");
  }

  Serial.println("ACCESS GRANTED - BOX OPEN");
}

void closeBox() {
  myServo.write(BOX_CLOSED);
  servoOpen = false;
  robotStatus = "BOX CLOSED";
  showLCD("CURA READY", "SCAN RFID CARD");
  Serial.println("BOX CLOSED");
}

// =====================================================
// RFID UID
// =====================================================
String readUID() {
  String cardUID = "";

  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) cardUID += "0";
    cardUID += String(rfid.uid.uidByte[i], HEX);
  }

  cardUID.toUpperCase();
  return cardUID;
}

void checkRFID() {
  if (!rfid.PICC_IsNewCardPresent()) return;
  if (!rfid.PICC_ReadCardSerial()) return;

  String scannedUID = readUID();
  lastUID = scannedUID;

  Serial.print("CARD UID: ");
  Serial.println(scannedUID);

  if (scannedUID == authorizedUID) {
    if (!servoOpen) {
      openBox();
    } else {
      robotStatus = "BOX ALREADY OPEN";
    }
  } else {
    robotStatus = "ACCESS DENIED";
    showLCD("ACCESS DENIED", "INVALID CARD");
    Serial.println("ACCESS DENIED");
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
}

// =====================================================
// DASHBOARD PAGE
// =====================================================
const char webpage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>CURA Dashboard</title>
<style>
* { box-sizing: border-box; }
body {
  margin: 0;
  padding: 20px;
  font-family: Arial, sans-serif;
  color: white;
  background:
    linear-gradient(110deg, #7900b8, #5900a8, #4000a0, #3736c9);
  min-height: 100vh;
}
.container { max-width: 520px; margin: auto; }
h1 { text-align: center; font-size: 34px; letter-spacing: 4px; margin-bottom: 4px; }
.subtitle { text-align: center; opacity: .85; margin-top: 0; }
.card {
  background: rgba(255,255,255,.13);
  border: 1px solid rgba(255,255,255,.22);
  border-radius: 18px;
  padding: 20px;
  margin-top: 18px;
  box-shadow: 0 8px 25px #16002c44;
}
h3 { margin-top: 0; }
.info { line-height: 2; overflow-wrap: anywhere; }
.value { font-weight: bold; color: #e0aaff; }
.lcd {
  background: #263d22;
  color: #b8ed87;
  padding: 14px 8px;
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
  padding: 13px;
  border: none;
  border-radius: 9px;
  margin: 9px 0;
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
  margin-top: 5px;
}
button:active { transform: scale(.98); }
.result { text-align: center; margin-top: 12px; overflow-wrap: anywhere; }
.footer { text-align: center; margin-top: 24px; opacity: .75; font-size: 13px; }
.small { font-size: 13px; opacity: .85; line-height: 1.5; }
</style>
</head>
<body>
<div class="container">
  <h1>CURA</h1>
  <p class="subtitle">Smart Medication Box - Doctor Dashboard</p>

  <div class="card info">
    <h3>System Status</h3>
    Status: <span class="value" id="status">Loading...</span><br>
    RFID UID: <span class="value" id="uid">--</span><br>
    Box: <span class="value" id="box">--</span>
  </div>

  <div class="card">
    <h3>LCD DISPLAY 16x2</h3>
    <div class="lcd" id="lcd">CURA READY
SCAN RFID CARD</div>
  </div>

  <div class="card">
    <h3>Doctor - Medication Prescription</h3>
    <form id="prescriptionForm">
      <input type="text" id="medicine" maxlength="16"
             placeholder="Medicine name (max 16 characters)" required>
      <input type="number" id="dose" min="1" max="99"
             placeholder="Quantity (pills)" required>
      <input type="time" id="medTime" required>
      <button type="submit">SAVE PRESCRIPTION</button>
    </form>
    <p class="small">The LCD will show the medicine, quantity and prescribed time when an authorized RFID card opens the box.</p>
    <p class="result" id="prescriptionResult"></p>
  </div>

  <div class="card">
    <h3>Current Prescription</h3>
    Medicine: <span class="value" id="savedMedicine">NO MEDICINE</span><br>
    Quantity: <span class="value" id="savedDose">0</span><br>
    Time: <span class="value" id="savedTime">--:--</span>
  </div>

  <div class="card">
    <h3>Send Message To LCD</h3>
    <input type="text" id="message" maxlength="32"
           placeholder="Write a message (max 32 characters)">
    <button type="button" onclick="sendMessage()">SEND TO LCD</button>
    <p class="result" id="messageResult"></p>
  </div>

  <div class="card">
    <h3>Instructions</h3>
    <p>1. Connect your phone/computer to CURA Wi-Fi.</p>
    <p>2. Open http://192.168.4.1 in a browser.</p>
    <p>3. Enter the prescription and save it.</p>
    <p>4. Scan an authorized RFID card to open the box.</p>
    <p>5. The box closes automatically after 5 seconds.</p>
  </div>

  <div class="footer">CURA - Smart Medication System</div>
</div>

<script>
async function updateDashboard() {
  try {
    const response = await fetch('/status');
    const data = await response.json();

    document.getElementById('status').innerText = data.status;
    document.getElementById('uid').innerText = data.uid;
    document.getElementById('box').innerText = data.box;
    document.getElementById('lcd').innerText =
      data.lcd1.padEnd(16, ' ').slice(0, 16) + '\\n' +
      data.lcd2.padEnd(16, ' ').slice(0, 16);

    document.getElementById('savedMedicine').innerText = data.medicine;
    document.getElementById('savedDose').innerText = data.dose;
    document.getElementById('savedTime').innerText = data.time;
  } catch (error) {
    document.getElementById('status').innerText = 'ESP32 DISCONNECTED';
  }
}

document.getElementById('prescriptionForm').addEventListener('submit', async function(event) {
  event.preventDefault();

  const medicine = document.getElementById('medicine').value.trim();
  const dose = document.getElementById('dose').value;
  const time = document.getElementById('medTime').value;
  const result = document.getElementById('prescriptionResult');

  if (!medicine || medicine.length > 16 || !dose ||
      Number(dose) < 1 || Number(dose) > 99 || !time) {
    result.innerText = 'Please check all prescription fields.';
    return;
  }

  try {
    const response = await fetch('/prescription', {
      method: 'POST',
      headers: {'Content-Type': 'application/x-www-form-urlencoded'},
      body: 'medicine=' + encodeURIComponent(medicine) +
            '&dose=' + encodeURIComponent(dose) +
            '&time=' + encodeURIComponent(time)
    });

    result.innerText = await response.text();
    if (response.ok) {
      document.getElementById('prescriptionForm').reset();
      updateDashboard();
    }
  } catch (error) {
    result.innerText = 'Connection error!';
  }
});

async function sendMessage() {
  const message = document.getElementById('message').value.trim();
  const result = document.getElementById('messageResult');

  if (!message) {
    result.innerText = 'Write a message first!';
    return;
  }

  try {
    const response = await fetch('/message', {
      method: 'POST',
      headers: {'Content-Type': 'application/x-www-form-urlencoded'},
      body: 'text=' + encodeURIComponent(message)
    });
    result.innerText = await response.text();
    updateDashboard();
  } catch (error) {
    result.innerText = 'Connection error!';
  }
}

setInterval(updateDashboard, 1000);
updateDashboard();
</script>
</body>
</html>
)rawliteral";

// =====================================================
// HTTP HANDLERS
// =====================================================
void handleRoot() {
  server.send_P(200, "text/html", webpage);
}

void handleMessage() {
  if (!server.hasArg("text")) {
    server.send(400, "text/plain", "Message missing");
    return;
  }

  String message = server.arg("text");
  message.trim();
  message.replace("\n", " ");
  message.replace("\r", " ");

  if (message.length() == 0 || message.length() > 32) {
    server.send(400, "text/plain", "Message must contain 1 to 32 characters");
    return;
  }

  String line1 = message.substring(0, min((int)message.length(), 16));
  String line2 = "";
  if (message.length() > 16) line2 = message.substring(16, 32);

  robotStatus = "DASHBOARD MESSAGE";
  showLCD(line1, line2);

  server.send(200, "text/plain", "Message sent to LCD!");
}

void handlePrescription() {
  if (!server.hasArg("medicine") ||
      !server.hasArg("dose") ||
      !server.hasArg("time")) {
    server.send(400, "text/plain", "Missing prescription information");
    return;
  }

  String newMedicine = server.arg("medicine");
  String newDose = server.arg("dose");
  String newTime = server.arg("time");

  newMedicine.trim();
  newDose.trim();
  newTime.trim();

  int doseValue = newDose.toInt();

  if (newMedicine.length() == 0 || newMedicine.length() > 16 ||
      doseValue < 1 || doseValue > 99 ||
      newTime.length() != 5 || newTime.charAt(2) != ':') {
    server.send(400, "text/plain", "Invalid prescription data");
    return;
  }

  // Accept only a valid 24-hour HH:MM time format.
  int hourValue = newTime.substring(0, 2).toInt();
  int minuteValue = newTime.substring(3, 5).toInt();
  if (hourValue < 0 || hourValue > 23 ||
      minuteValue < 0 || minuteValue > 59) {
    server.send(400, "text/plain", "Invalid time");
    return;
  }

  medicineName = newMedicine;
  medicineDose = String(doseValue);
  medicineTime = newTime;
  prescriptionSaved = true;
  robotStatus = "PRESCRIPTION SAVED";

  Serial.println("NEW PRESCRIPTION SAVED");
  Serial.println("Medicine: " + medicineName);
  Serial.println("Quantity: " + medicineDose);
  Serial.println("Time: " + medicineTime);

  showLCD("PRESCRIPTION", "SAVED SUCCESS");
  server.send(200, "text/plain", "Prescription saved successfully!");
}

void handleStatus() {
  String json = "{";

  json += "\"status\":\"" + jsonEscape(robotStatus) + "\",";
  json += "\"uid\":\"" + jsonEscape(lastUID) + "\",";
  json += "\"box\":\"" + String(servoOpen ? "OPEN" : "CLOSED") + "\",";
  json += "\"lcd1\":\"" + jsonEscape(lcdLine1) + "\",";
  json += "\"lcd2\":\"" + jsonEscape(lcdLine2) + "\",";
  json += "\"medicine\":\"" + jsonEscape(prescriptionSaved ? medicineName : "NO MEDICINE") + "\",";
  json += "\"dose\":\"" + jsonEscape(medicineDose) + "\",";
  json += "\"time\":\"" + jsonEscape(medicineTime) + "\"";
  json += "}";

  server.send(200, "application/json", json);
}

// =====================================================
// SETUP
// =====================================================
void setup() {
  Serial.begin(115200);
  delay(500);

  // LCD
  Wire.begin(LCD_SDA, LCD_SCL);
  lcd.init();
  lcd.backlight();
  showLCD("CURA", "INITIALISATION");

  // Servo
  myServo.setPeriodHertz(50);
  myServo.attach(SERVO_PIN, 500, 2400);
  myServo.write(BOX_CLOSED);

  // RFID
  SPI.begin(SCK_PIN, MISO_PIN, MOSI_PIN, SS_PIN);
  rfid.PCD_Init();
  delay(100);

  byte version = rfid.PCD_ReadRegister(rfid.VersionReg);
  Serial.print("RFID VERSION: 0x");
  Serial.println(version, HEX);

  // Wi-Fi Access Point
  WiFi.mode(WIFI_AP);
  bool wifiOK = WiFi.softAP(ssid, password);

  if (wifiOK) {
    Serial.println("WIFI STARTED");
    Serial.print("SSID: ");
    Serial.println(ssid);
    Serial.print("IP ADDRESS: ");
    Serial.println(WiFi.softAPIP());
  } else {
    Serial.println("WIFI FAILED");
  }

  // Web server routes
  server.on("/", HTTP_GET, handleRoot);
  server.on("/message", HTTP_POST, handleMessage);
  server.on("/prescription", HTTP_POST, handlePrescription);
  server.on("/status", HTTP_GET, handleStatus);
  server.begin();

  robotStatus = "CURA READY";
  showLCD("CURA READY", "SCAN RFID CARD");
  Serial.println("CURA READY");
  Serial.println("DASHBOARD READY");
}

// =====================================================
// MAIN LOOP
// =====================================================
void loop() {
  server.handleClient();
  checkRFID();

  if (servoOpen && millis() - servoOpenTime >= OPEN_TIME) {
    closeBox();
  }
}
