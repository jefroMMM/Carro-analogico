#include <WiFi.h>
#include <HTTPClient.h>

const char* WIFI_SSID = "ESP32-MotoresCarro";
const char* WIFI_PASSWORD = "12345678";
const char* MOTOR_BASE_URL = "http://192.168.4.1";

const int SWITCH_FORWARD_PIN = 32;
const int SWITCH_REVERSE_PIN = 33;

const int FORWARD_PWM_STEPS[] = {80, 120, 160, 200, 230};
const int FORWARD_STEP_COUNT = sizeof(FORWARD_PWM_STEPS) / sizeof(FORWARD_PWM_STEPS[0]);
const int REVERSE_PWM = 45;

const unsigned long DEBOUNCE_MS = 50;
const unsigned long ACCELERATION_STEP_MS = 4000;
const unsigned long KEEPALIVE_MS = 1000;
const unsigned long WIFI_RETRY_MS = 3000;

struct DebouncedSwitch {
  int pin;
  bool lastReading;
  bool stableState;
  unsigned long lastChangeMs;
};

DebouncedSwitch forwardSwitch = {SWITCH_FORWARD_PIN, HIGH, HIGH, 0};
DebouncedSwitch reverseSwitch = {SWITCH_REVERSE_PIN, HIGH, HIGH, 0};

enum ControlMode {
  MODE_STOPPED,
  MODE_FORWARD,
  MODE_REVERSE
};

ControlMode currentMode = MODE_STOPPED;
int currentForwardStep = 0;
unsigned long lastForwardStepMs = 0;
unsigned long lastCommandMs = 0;
unsigned long lastWifiRetryMs = 0;

void connectToMotorWifi() {
  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  Serial.print("Conectando a ");
  Serial.println(WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

bool readSwitchPressed(DebouncedSwitch& sw) {
  bool reading = digitalRead(sw.pin);

  if (reading != sw.lastReading) {
    sw.lastChangeMs = millis();
    sw.lastReading = reading;
  }

  if ((millis() - sw.lastChangeMs) > DEBOUNCE_MS) {
    sw.stableState = reading;
  }

  // Con C a GND y NO al GPIO con INPUT_PULLUP, presionado = LOW.
  return sw.stableState == LOW;
}

bool sendMotorCommand(const String& path) {
  if (WiFi.status() != WL_CONNECTED) {
    return false;
  }

  HTTPClient http;
  String url = String(MOTOR_BASE_URL) + path;
  http.setTimeout(1000);
  http.begin(url);
  int responseCode = http.GET();
  http.end();

  Serial.print("Comando: ");
  Serial.print(path);
  Serial.print(" -> HTTP ");
  Serial.println(responseCode);

  return responseCode > 0 && responseCode < 400;
}

void sendStopOnce() {
  if (currentMode != MODE_STOPPED) {
    sendMotorCommand("/stop");
    currentMode = MODE_STOPPED;
    currentForwardStep = 0;
    lastCommandMs = millis();
  }
}

void handleForward(unsigned long now) {
  if (currentMode != MODE_FORWARD) {
    currentMode = MODE_FORWARD;
    currentForwardStep = 0;
    lastForwardStepMs = now;
    lastCommandMs = now;
    sendMotorCommand(String("/forward?pwm=") + FORWARD_PWM_STEPS[currentForwardStep]);
    return;
  }

  if (currentForwardStep < FORWARD_STEP_COUNT - 1 &&
      now - lastForwardStepMs >= ACCELERATION_STEP_MS) {
    currentForwardStep++;
    lastForwardStepMs = now;
    lastCommandMs = now;
    sendMotorCommand(String("/forward?pwm=") + FORWARD_PWM_STEPS[currentForwardStep]);
    return;
  }

  if (now - lastCommandMs >= KEEPALIVE_MS) {
    lastCommandMs = now;
    sendMotorCommand(String("/forward?pwm=") + FORWARD_PWM_STEPS[currentForwardStep]);
  }
}

void handleReverse(unsigned long now) {
  if (currentMode != MODE_REVERSE || now - lastCommandMs >= KEEPALIVE_MS) {
    currentMode = MODE_REVERSE;
    lastCommandMs = now;
    sendMotorCommand(String("/reverse?pwm=") + REVERSE_PWM);
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(SWITCH_FORWARD_PIN, INPUT_PULLUP);
  pinMode(SWITCH_REVERSE_PIN, INPUT_PULLUP);

  connectToMotorWifi();
}

void loop() {
  unsigned long now = millis();

  if (WiFi.status() != WL_CONNECTED && now - lastWifiRetryMs >= WIFI_RETRY_MS) {
    lastWifiRetryMs = now;
    connectToMotorWifi();
  }

  bool forwardPressed = readSwitchPressed(forwardSwitch);
  bool reversePressed = readSwitchPressed(reverseSwitch);

  if (forwardPressed && !reversePressed) {
    handleForward(now);
  } else if (reversePressed && !forwardPressed) {
    handleReverse(now);
  } else {
    // Sin switch presionado, o ambos presionados al mismo tiempo: detener.
    sendStopOnce();
  }

  delay(10);
}
