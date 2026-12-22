#include <WiFi.h>
#include <WebServer.h>
#include <ESP32Servo.h>

// ============ WIFI ============
const char* ssid = "Robot_Medicament";
const char* password = "medicament123";

WebServer server(80);

// ============ PINS ORIGINAUX ============
// Moteur gauche
#define MLb 16
#define MLa 18

// Moteur droit
#define MRb 26
#define MRa 32

// Ultrason
#define trigPin 23
#define echoPin 22

// Servo de scan
#define servoPin 19

// ============ PARAMETRES ============
#define SEUIL 20
#define DISTANCE_SECURITE 35
#define TURN_TIME 450
#define PASS_TIME 750

#define SERVO_LEFT 150
#define SERVO_CENTER 90
#define SERVO_RIGHT 30

Servo scanServo;

String robotMode = "auto";
char manualCommand = 'S';

float distanceCM = -1;
String robotMessage = "Robot pret";

// ============ MOTEURS ============
void forward() {
  digitalWrite(MLb, HIGH);
  digitalWrite(MLa, LOW);
  digitalWrite(MRb, HIGH);
  digitalWrite(MRa, LOW);
}

void backward() {
  digitalWrite(MLb, LOW);
  digitalWrite(MLa, HIGH);
  digitalWrite(MRb, LOW);
  digitalWrite(MRa, HIGH);
}

void stopRobot() {
  digitalWrite(MLb, LOW);
  digitalWrite(MLa, LOW);
  digitalWrite(MRb, LOW);
  digitalWrite(MRa, LOW);
}

void turnRight() {
  digitalWrite(MLb, HIGH);
  digitalWrite(MLa, LOW);
  digitalWrite(MRb, LOW);
  digitalWrite(MRa, HIGH);
}

void turnLeft() {
  digitalWrite(MLb, LOW);
  digitalWrite(MLa, HIGH);
  digitalWrite(MRb, HIGH);
  digitalWrite(MRa, LOW);
}

// ============ ULTRASON ============
long readRawDistance() {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  long duration = pulseIn(echoPin, HIGH, 18000);
  if (duration == 0) return -1;

  return duration / 58;
}

long readDistance() {
  long values[3];
  int count = 0;

  for (int i = 0; i < 3; i++) {
    long d = readRawDistance();
    if (d > 0) {
      values[count++] = d;
    }
    delay(15);
  }

  if (count == 0) return -1;

  // Trier les mesures et retourner la valeur mediane
  for (int i = 0; i < count - 1; i++) {
    for (int j = i + 1; j < count; j++) {
      if (values[i] > values[j]) {
        long temp = values[i];
        values[i] = values[j];
        values[j] = temp;
      }
    }
  }

  return values[count / 2];
}

// ============ SERVO SCAN ============
long scanDirection(int angle) {
  scanServo.write(angle);
  delay(220);

  long d = readDistance();

  Serial.print("Angle ");
  Serial.print(angle);
  Serial.print(" : ");
  Serial.println(d);

  // Une mesure absente n'est pas consideree comme un chemin libre
  if (d < 0) return 0;

  return d;
}

void scanArea(long &left, long &center, long &right) {
  stopRobot();

  left = scanDirection(SERVO_LEFT);
  center = scanDirection(SERVO_CENTER);
  right = scanDirection(SERVO_RIGHT);

  scanServo.write(SERVO_CENTER);
  delay(150);
}

// ============ EVITEMENT OBSTACLES ============
void avoidObstacle() {
  stopRobot();
  delay(150);

  long leftDistance;
  long centerDistance;
  long rightDistance;

  scanArea(leftDistance, centerDistance, rightDistance);

  bool leftFree = leftDistance > DISTANCE_SECURITE;
  bool rightFree = rightDistance > DISTANCE_SECURITE;

  if (!leftFree && !rightFree) {
    robotMessage = "Chemin bloque - marche arriere";

    backward();
    delay(500);

    stopRobot();
    return;
  }

  if (leftFree && (!rightFree || leftDistance > rightDistance)) {
    robotMessage = "Detour a gauche";

    turnLeft();
    delay(TURN_TIME);

    stopRobot();
    delay(100);

    forward();
    delay(PASS_TIME);

    stopRobot();
    delay(100);

    turnRight();
    delay(TURN_TIME);
  }
  else if (rightFree) {
    robotMessage = "Detour a droite";

    turnRight();
    delay(TURN_TIME);

    stopRobot();
    delay(100);

    forward();
    delay(PASS_TIME);

    stopRobot();
    delay(100);

    turnLeft();
    delay(TURN_TIME);
  }

  stopRobot();
  scanServo.write(SERVO_CENTER);
  delay(150);

  long verification = readDistance();

  if (verification > 0 && verification <= SEUIL) {
    robotMessage = "Obstacle toujours present";
    stopRobot();
  }
  else if (verification < 0) {
    robotMessage = "Pas d'echo - robot arrete";
    stopRobot();
  }
  else {
    robotMessage = "Obstacle evite";
  }
}

// ============ DASHBOARD WEB ============
const char webpage[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="fr">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Robot Medicament</title>

<style>

* {
  box-sizing: border-box;
}

body {
  font-family: 'Segoe UI', Arial, sans-serif;
  background: linear-gradient(
    110deg,
    #7900b8,
    #5900a8,
    #4000a0,
    #3736c9
  );
  background-attachment: fixed;
  margin: 0;
  padding: 25px 15px;
  min-height: 100vh;
  color: white;
}

/* Dashboard container */
.container {
  max-width: 480px;
  margin: 35px auto;
  padding: 30px;
  border-radius: 22px;

  background: rgba(255, 255, 255, 0.12);
  backdrop-filter: blur(15px);
  -webkit-backdrop-filter: blur(15px);

  border: 1px solid rgba(255, 255, 255, 0.2);

  box-shadow: 0 12px 40px rgba(20, 0, 70, 0.3);
}

/* Main title */
h1, h2 {
  text-align: center;
  color: white;
  font-size: 30px;
  font-weight: 800;
  letter-spacing: 2px;
  text-shadow: 0 3px 12px rgba(0, 0, 0, 0.2);
}

h3 {
  color: white;
  font-size: 19px;
  margin-bottom: 18px;
}

p {
  color: #eee3ff;
  line-height: 1.6;
}

/* Cards */
.card {
  background: rgba(255, 255, 255, 0.13);
  padding: 20px;
  margin-top: 20px;
  border-radius: 16px;

  border: 1px solid rgba(255, 255, 255, 0.17);

  box-shadow: 0 5px 18px rgba(20, 0, 70, 0.15);
}

/* Input */
input {
  width: 100%;
  padding: 15px;
  margin: 12px 0;

  border: 2px solid transparent;
  border-radius: 12px;

  background: rgba(255, 255, 255, 0.95);
  color: #3d087c;

  font-size: 16px;
  outline: none;
  transition: 0.3s;
}

input:focus {
  border-color: #bd8cff;
  box-shadow: 0 0 12px #c084fc;
}

input::placeholder {
  color: #8c78a8;
}

/* Buttons */
button {
  width: 100%;
  padding: 15px;
  margin-top: 12px;

  border: none;
  border-radius: 12px;

  background: linear-gradient(
    100deg,
    #a100e8,
    #6235df,
    #4444dc
  );

  color: white;
  font-size: 16px;
  font-weight: bold;

  cursor: pointer;
  transition: all 0.3s;

  box-shadow: 0 5px 15px rgba(30, 0, 100, 0.3);
}

button:hover {
  transform: translateY(-3px);
  box-shadow: 0 8px 22px rgba(20, 0, 100, 0.4);
}

button:active {
  transform: scale(0.97);
}

/* LCD preview */
.lcd {
  background: #c5e3a0;
  color: #263b20;

  border: 7px solid #51436d;
  border-radius: 12px;

  padding: 15px 8px;

  font-family: monospace;
  font-size: 17px;
  font-weight: bold;

  line-height: 2;
  white-space: pre;
  overflow: hidden;
}

/* Status */
#status {
  color: #e8caff;
  font-weight: bold;
  margin-top: 18px;
  text-align: center;
}

/* Responsive mobile */
@media (max-width: 480px) {
  .container {
    margin: 10px auto;
    padding: 20px;
  }

  h2 {
    font-size: 25px;
  }
}

</style>
</head>

<body>
<div class="container">

<h1>Robot Medicament</h1>

<div class="status">
  <p>Mode: <b id="mode">AUTO</b></p>
  <p>Distance: <b id="distance">--</b></p>
  <p>Etat: <b id="state">Pret</b></p>
</div>

<h3>Mode de fonctionnement</h3>

<button class="mode" onclick="setMode('auto')">
  AUTOMATIQUE
</button>

<button class="mode" onclick="setMode('manual')">
  MANUEL
</button>

<h3>Commande manuelle</h3>

<div>
  <button onpointerdown="move('F')"
          onpointerup="move('S')"
          onpointerleave="move('S')"
          onpointercancel="move('S')">⬆</button>
</div>

<div>
  <button onpointerdown="move('L')"
          onpointerup="move('S')"
          onpointerleave="move('S')"
          onpointercancel="move('S')">⬅</button>

  <button class="stop" onclick="move('S')">STOP</button>

  <button onpointerdown="move('R')"
          onpointerup="move('S')"
          onpointerleave="move('S')"
          onpointercancel="move('S')">➡</button>
</div>

<div>
  <button onpointerdown="move('B')"
          onpointerup="move('S')"
          onpointerleave="move('S')"
          onpointercancel="move('S')">⬇</button>
</div>

<br>

<button class="stop" onclick="emergencyStop()">
  ARRET D'URGENCE
</button>

</div>

<script>
function setMode(m) {
  fetch('/mode?m=' + m);
}

function move(d) {
  fetch('/move?d=' + d);
}

function emergencyStop() {
  fetch('/stop');
}

function updateStatus() {
  fetch('/status')
    .then(r => r.json())
    .then(data => {
      document.getElementById('mode').innerText = data.mode;
      document.getElementById('distance').innerText = data.distance;
      document.getElementById('state').innerText = data.message;
    })
    .catch(e => {});
}

setInterval(updateStatus, 700);
updateStatus();
</script>

</body>
</html>
)rawliteral";

// ============ ROUTES WEB ============
void handleRoot() {
  server.send_P(200, "text/html", webpage);
}

void handleMode() {
  if (server.hasArg("m")) {
    String m = server.arg("m");

    if (m == "auto" || m == "manual") {
      robotMode = m;
      manualCommand = 'S';
      stopRobot();

      robotMessage = (m == "auto")
        ? "Mode automatique"
        : "Mode manuel";
    }
  }

  server.send(200, "text/plain", "OK");
}

void handleMove() {
  if (server.hasArg("d")) {
    String d = server.arg("d");

    if (d.length() > 0) {
      char c = d.charAt(0);

      if (c == 'F' || c == 'B' ||
          c == 'L' || c == 'R' || c == 'S') {
        robotMode = "manual";
        manualCommand = c;
        robotMessage = "Commande manuelle";
      }
    }
  }

  server.send(200, "text/plain", "OK");
}

void handleStop() {
  manualCommand = 'S';
  robotMode = "manual";
  stopRobot();

  robotMessage = "ARRET D'URGENCE";

  server.send(200, "text/plain", "STOP");
}

void handleStatus() {
  String d = (distanceCM < 0)
    ? "Pas d'echo"
    : String(distanceCM, 1) + " cm";

  String json = "{";
  json += "\"mode\":\"" + robotMode + "\",";
  json += "\"distance\":\"" + d + "\",";
  json += "\"message\":\"" + robotMessage + "\"";
  json += "}";

  server.send(200, "application/json", json);
}

// ============ MODE MANUEL ============
void manualControl() {
  switch (manualCommand) {
    case 'F':
      distanceCM = readDistance();

      if (distanceCM < 0 || distanceCM <= SEUIL) {
        stopRobot();
        robotMessage = "Obstacle ou pas d'echo";
      }
      else {
        forward();
      }
      break;

    case 'B':
      backward();
      break;

    case 'L':
      turnLeft();
      break;

    case 'R':
      turnRight();
      break;

    default:
      stopRobot();
      break;
  }
}

// ============ MODE AUTOMATIQUE ============
void automaticControl() {
  scanServo.write(SERVO_CENTER);

  distanceCM = readDistance();

  if (distanceCM < 0) {
    stopRobot();
    robotMessage = "Pas d'echo - robot arrete";
  }
  else if (distanceCM > SEUIL) {
    forward();
    robotMessage = "Avance automatique";
  }
  else {
    stopRobot();
    robotMessage = "Obstacle detecte";
    avoidObstacle();
  }
}

// ============ SETUP ============
void setup() {
  Serial.begin(115200);

  pinMode(MLa, OUTPUT);
  pinMode(MLb, OUTPUT);
  pinMode(MRa, OUTPUT);
  pinMode(MRb, OUTPUT);

  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  digitalWrite(trigPin, LOW);

  scanServo.setPeriodHertz(50);
  scanServo.attach(servoPin, 500, 2400);
  scanServo.write(SERVO_CENTER);

  stopRobot();

  // Wi-Fi ESP32 en point d'acces
  WiFi.mode(WIFI_AP);
  WiFi.softAP(ssid, password);

  Serial.println();
  Serial.println("ROBOT MEDICAMENT READY");
  Serial.print("IP Dashboard: ");
  Serial.println(WiFi.softAPIP());

  // Serveur web
  server.on("/", handleRoot);
  server.on("/mode", handleMode);
  server.on("/move", handleMove);
  server.on("/stop", handleStop);
  server.on("/status", handleStatus);

  server.begin();
  Serial.println("Dashboard started");
}

// ============ LOOP ============
void loop() {
  server.handleClient();

  if (robotMode == "auto") {
    automaticControl();
  }
  else {
    manualControl();
  }

  delay(30);
}