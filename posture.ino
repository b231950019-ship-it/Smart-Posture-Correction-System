#include <bluefruit.h>
#include <Wire.h>

BLEUart bleuart;

#define BMI160_ADDR 0x68
#define LED_PIN LED_BUILTIN
#define MOTOR_PIN D6

float WARN_ANGLE_LIMIT = 35.0;
float BAD_ANGLE_LIMIT = 15.0;

unsigned long BAD_HOLD_TIME = 20000;
unsigned long SEND_INTERVAL = 500;

bool bmiReady = false;
bool badStarted = false;
bool countedThisBad = false;

unsigned long badStartTime = 0;
unsigned long lastSend = 0;
unsigned long lastBlink = 0;

int badCount = 0;
bool ledState = false;

void ledOn()  { digitalWrite(LED_PIN, LOW);  }
void ledOff() { digitalWrite(LED_PIN, HIGH); }

void writeReg(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(BMI160_ADDR);
  Wire.write(reg);
  Wire.write(value);
  Wire.endTransmission();
}

uint8_t readReg(uint8_t reg) {
  Wire.beginTransmission(BMI160_ADDR);
  Wire.write(reg);
  Wire.endTransmission(false);
  Wire.requestFrom(BMI160_ADDR, 1);
  if (Wire.available()) return Wire.read();
  return 0;
}

int16_t read16(uint8_t reg) {
  Wire.beginTransmission(BMI160_ADDR);
  Wire.write(reg);
  Wire.endTransmission(false);
  Wire.requestFrom(BMI160_ADDR, 2);

  uint8_t lsb = Wire.read();
  uint8_t msb = Wire.read();

  return (int16_t)((msb << 😎 | lsb);
}

bool initBMI160() {
  uint8_t chipID = readReg(0x00);

  if (chipID != 0xD1) return false;

  writeReg(0x7E, 0x11);
  delay(100);

  writeReg(0x7E, 0x15);
  delay(100);

  writeReg(0x41, 0x03);
  delay(20);

  return true;
}

void startBLE() {

  Bluefruit.begin();

  // Signal power
  Bluefruit.setTxPower(12);

  // Device name
  Bluefruit.setName("PostureDevice");

  bleuart.begin();

  // Advertising packet
  Bluefruit.Advertising.clearData();

  Bluefruit.Advertising.addFlags(
    BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE
  );

  Bluefruit.Advertising.addTxPower();

  // NAME-ийг advertising packet дотор оруулна
  Bluefruit.Advertising.addName();

  // UART service
  Bluefruit.Advertising.addService(bleuart);

  // Scan response
  Bluefruit.ScanResponse.clearData();
  Bluefruit.ScanResponse.addName();

  // Faster advertising
  Bluefruit.Advertising.setInterval(32, 48);

  // Never timeout
  Bluefruit.Advertising.setFastTimeout(0);

  Bluefruit.Advertising.restartOnDisconnect(true);

  // Start forever
  Bluefruit.Advertising.start(0);

  Serial.println("BLE Advertising Started");
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  pinMode(MOTOR_PIN, OUTPUT);

  ledOff();
  digitalWrite(MOTOR_PIN, LOW);

  Serial.begin(115200);

  startBLE();

  Wire.begin();
  delay(300);

  bmiReady = initBMI160();

  Serial.println(bmiReady ? "BMI160 READY" : "BMI160 NOT READY");
  Serial.println("BLE READY: PostureDevice");
}

void loop() {
  updateLed();

  if (millis() - lastSend < SEND_INTERVAL) return;
  lastSend = millis();

  if (!bmiReady) {
    bleuart.println("ERR:BMI");
    Serial.println("BMI160_NOT_READY");
    return;
  }

  int16_t axRaw = read16(0x12);
  int16_t ayRaw = read16(0x14);
  int16_t azRaw = read16(0x16);

  float ax = axRaw / 16384.0f;
  float ay = ayRaw / 16384.0f;
  float az = azRaw / 16384.0f;

  float pitch = atan2(
    -ay,
    sqrt(ax * ax + az * az)
  ) * 180.0 / PI;

  float roll = atan2(
    ax,
    sqrt(ay * ay + az * az)
  ) * 180.0 / PI;

  float absPitch = abs(pitch);

  String status = "GOOD";

  if (absPitch < BAD_ANGLE_LIMIT) {
    status = "BAD";
  }
  else if (absPitch < WARN_ANGLE_LIMIT) {
    status = "WARN";
  }
  else {
    status = "GOOD";
  }

  bool vibroOn = false;

  if (status == "BAD") {

    if (!badStarted) {
      badStarted = true;
      badStartTime = millis();
      countedThisBad = false;
    }

    if (millis() - badStartTime >= BAD_HOLD_TIME) {
      vibroOn = true;
      digitalWrite(MOTOR_PIN, HIGH);

      if (!countedThisBad) {
        badCount++;
        countedThisBad = true;
      }

    } else {
      digitalWrite(MOTOR_PIN, LOW);
    }

  } else {
    badStarted = false;
    countedThisBad = false;
    vibroOn = false;
    digitalWrite(MOTOR_PIN, LOW);
  }

  unsigned long badElapsed = 0;

  if (status == "BAD" && badStarted) {
    badElapsed = millis() - badStartTime;
  }

  String msg =
      "P:" + String(pitch, 1)
    + ",R:" + String(roll, 1)
    + ",S:" + status
    + ",V:" + String(vibroOn ? 1 : 0)
    + ",C:" + String(badCount)
    + ",ELAPSED:" + String(badElapsed);

  bleuart.println(msg);
  Serial.println(msg);
}

void updateLed() {
  if (Bluefruit.connected()) {
    ledOff();
  } else {
    if (millis() - lastBlink >= 300) {
      lastBlink = millis();
      ledState = !ledState;

      if (ledState) ledOn();
      else ledOff();
    }
  }
}