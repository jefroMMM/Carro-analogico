#include <WiFi.h>
#include <WebServer.h>

const char* AP_SSID = "ESP32-MotoresCarro";
const char* AP_PASSWORD = "12345678";

const int IN1_PIN = 26; // OUT1/OUT2: lado derecho del carro
const int IN2_PIN = 27; // OUT1/OUT2: lado derecho del carro
const int IN3_PIN = 25; // OUT3/OUT4: lado izquierdo del carro
const int IN4_PIN = 33; // OUT3/OUT4: lado izquierdo del carro

// ENA y ENB estan con jumper. En este montaje la velocidad se regula
// aplicando PWM al pin IN activo y dejando el otro IN del par en LOW.

// Si un lado gira al reves, cambia solo ese valor.
// Queda true en el lado izquierdo por el sintoma reportado: en reversa avanzaba la izquierda.
const bool LEFT_MOTOR_INVERTED = true;
const bool RIGHT_MOTOR_INVERTED = false;

const unsigned long COMMAND_TIMEOUT_MS = 2500;

WebServer server(80);
bool motorsMoving = false;
String lastDirection = "stop";
int lastPwm = 0;
unsigned long lastCommandMs = 0;

int readPwmArg(int defaultPwm) {
  if (!server.hasArg("pwm")) {
    return defaultPwm;
  }

  return constrain(server.arg("pwm").toInt(), 0, 255);
}

void stopMotorPair(int pinA, int pinB) {
  analogWrite(pinA, 0);
  analogWrite(pinB, 0);
  digitalWrite(pinA, LOW);
  digitalWrite(pinB, LOW);
}

void writeStopped() {
  stopMotorPair(IN1_PIN, IN2_PIN);
  stopMotorPair(IN3_PIN, IN4_PIN);

  motorsMoving = false;
  lastDirection = "stop";
  lastPwm = 0;
}

void driveMotorPair(int pinA, int pinB, bool forward, bool inverted, int pwm) {
  pwm = constrain(pwm, 0, 255);
  if (pwm == 0) {
    stopMotorPair(pinA, pinB);
    return;
  }

  bool effectiveForward = inverted ? !forward : forward;
  int activePin = effectiveForward ? pinA : pinB;
  int inactivePin = effectiveForward ? pinB : pinA;

  analogWrite(activePin, pwm);
  digitalWrite(inactivePin, LOW);
}

void moveForward(int pwm) {
  pwm = constrain(pwm, 0, 255);

  driveMotorPair(IN1_PIN, IN2_PIN, true, RIGHT_MOTOR_INVERTED, pwm);
  driveMotorPair(IN3_PIN, IN4_PIN, true, LEFT_MOTOR_INVERTED, pwm);

  motorsMoving = pwm > 0;
  lastDirection = "forward";
  lastPwm = pwm;
  lastCommandMs = millis();
}

void moveReverse(int pwm) {
  pwm = constrain(pwm, 0, 255);

  driveMotorPair(IN1_PIN, IN2_PIN, false, RIGHT_MOTOR_INVERTED, pwm);
  driveMotorPair(IN3_PIN, IN4_PIN, false, LEFT_MOTOR_INVERTED, pwm);

  motorsMoving = pwm > 0;
  lastDirection = "reverse";
  lastPwm = pwm;
  lastCommandMs = millis();
}

void moveLeftOnly(bool forward, int pwm) {
  pwm = constrain(pwm, 0, 255);
  stopMotorPair(IN1_PIN, IN2_PIN);
  driveMotorPair(IN3_PIN, IN4_PIN, forward, LEFT_MOTOR_INVERTED, pwm);
  motorsMoving = pwm > 0;
  lastDirection = forward ? "left-forward-test" : "left-reverse-test";
  lastPwm = pwm;
  lastCommandMs = millis();
}

void moveRightOnly(bool forward, int pwm) {
  pwm = constrain(pwm, 0, 255);
  stopMotorPair(IN3_PIN, IN4_PIN);
  driveMotorPair(IN1_PIN, IN2_PIN, forward, RIGHT_MOTOR_INVERTED, pwm);
  motorsMoving = pwm > 0;
  lastDirection = forward ? "right-forward-test" : "right-reverse-test";
  lastPwm = pwm;
  lastCommandMs = millis();
}

void testOnlyInput(int activePin, const String& inputName) {
  writeStopped();
  analogWrite(activePin, 255);
  motorsMoving = true;
  lastDirection = inputName + "-test";
  lastPwm = 255;
  lastCommandMs = millis();
}

void handleRoot() {
  String message = "ESP32-motorescarro listo\n";
  message += "Endpoints: /forward?pwm=80, /reverse?pwm=45, /stop, /status\n";
  message += "Pruebas: /left-forward, /left-reverse, /right-forward, /right-reverse\n";
  message += "Diagnostico: /test-in1, /test-in2, /test-in3, /test-in4\n";
  server.send(200, "text/plain", message);
}

void handleForward() {
  int pwm = readPwmArg(150);
  moveForward(pwm);
  server.send(200, "text/plain", String("forward pwm=") + pwm);
}

void handleReverse() {
  int pwm = readPwmArg(45);
  moveReverse(pwm);
  server.send(200, "text/plain", String("reverse pwm=") + pwm);
}

void handleLeftForward() {
  int pwm = readPwmArg(120);
  moveLeftOnly(true, pwm);
  server.send(200, "text/plain", String("left forward pwm=") + pwm);
}

void handleLeftReverse() {
  int pwm = readPwmArg(120);
  moveLeftOnly(false, pwm);
  server.send(200, "text/plain", String("left reverse pwm=") + pwm);
}

void handleRightForward() {
  int pwm = readPwmArg(120);
  moveRightOnly(true, pwm);
  server.send(200, "text/plain", String("right forward pwm=") + pwm);
}

void handleRightReverse() {
  int pwm = readPwmArg(120);
  moveRightOnly(false, pwm);
  server.send(200, "text/plain", String("right reverse pwm=") + pwm);
}

void handleTestIn1() {
  testOnlyInput(IN1_PIN, "in1");
  server.send(200, "text/plain", "IN1 activo: GPIO 26");
}

void handleTestIn2() {
  testOnlyInput(IN2_PIN, "in2");
  server.send(200, "text/plain", "IN2 activo: GPIO 27");
}

void handleTestIn3() {
  testOnlyInput(IN3_PIN, "in3");
  server.send(200, "text/plain", "IN3 activo: GPIO 25");
}

void handleTestIn4() {
  testOnlyInput(IN4_PIN, "in4");
  server.send(200, "text/plain", "IN4 activo: GPIO 33");
}

void handleStop() {
  writeStopped();
  lastCommandMs = millis();
  server.send(200, "text/plain", "stop");
}

void handleStatus() {
  String json = "{";
  json += "\"direction\":\"";
  json += lastDirection;
  json += "\",";
  json += "\"pwm\":";
  json += String(lastPwm);
  json += ",";
  json += "\"moving\":";
  json += (motorsMoving ? "true" : "false");
  json += ",";
  json += "\"pwm_on_inputs\":true";
  json += "}";
  server.send(200, "application/json", json);
}

void handleNotFound() {
  server.send(404, "text/plain", "Ruta no encontrada");
}

void setup() {
  Serial.begin(115200);

  pinMode(IN1_PIN, OUTPUT);
  pinMode(IN2_PIN, OUTPUT);
  pinMode(IN3_PIN, OUTPUT);
  pinMode(IN4_PIN, OUTPUT);

  writeStopped();

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);

  Serial.print("Red WiFi creada: ");
  Serial.println(AP_SSID);
  Serial.print("IP del ESP32 de motores: ");
  Serial.println(WiFi.softAPIP());

  server.on("/", HTTP_GET, handleRoot);
  server.on("/forward", HTTP_GET, handleForward);
  server.on("/reverse", HTTP_GET, handleReverse);
  server.on("/left-forward", HTTP_GET, handleLeftForward);
  server.on("/left-reverse", HTTP_GET, handleLeftReverse);
  server.on("/right-forward", HTTP_GET, handleRightForward);
  server.on("/right-reverse", HTTP_GET, handleRightReverse);
  server.on("/test-in1", HTTP_GET, handleTestIn1);
  server.on("/test-in2", HTTP_GET, handleTestIn2);
  server.on("/test-in3", HTTP_GET, handleTestIn3);
  server.on("/test-in4", HTTP_GET, handleTestIn4);
  server.on("/stop", HTTP_GET, handleStop);
  server.on("/status", HTTP_GET, handleStatus);
  server.onNotFound(handleNotFound);
  server.begin();
}

void loop() {
  server.handleClient();

  if (motorsMoving && millis() - lastCommandMs > COMMAND_TIMEOUT_MS) {
    writeStopped();
    Serial.println("Motores detenidos por timeout de comandos");
  }
}
