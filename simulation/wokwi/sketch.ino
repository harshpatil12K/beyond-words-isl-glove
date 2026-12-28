#include <Arduino.h>
#include <Wire.h>

// ============================================================
// ISL SMART GLOVE - WOKWI VIRTUAL TEST
// Five independently adjustable Wokwi potentiometers
// Finger order: Thumb, Index, Middle, Ring, Pinky
// ============================================================

const int flexPins[5] = {32, 33, 34, 35, 36};
const char* fingerNames[5] = {"Thumb", "Index", "Middle", "Ring", "Pinky"};

int rawValue[5] = {0, 0, 0, 0, 0};
int bendPercent[5] = {0, 0, 0, 0, 0};
int filteredRaw[5] = {0, 0, 0, 0, 0};
bool isBent[5] = {false, false, false, false, false};

// Wokwi 3.3 V potentiometer + 12-bit ESP32 ADC:
// 0 ADC = 0% bend; 4095 ADC = 100% bend.
// Each finger has its own entries so real sensor calibration
// can be added independently later.
const int adcStraight[5] = {0, 0, 0, 0, 0};
const int adcFullyBent[5] = {4095, 4095, 4095, 4095, 4095};

const uint8_t MPU_ADDRESS = 0x68;

const int BEND_ON_THRESHOLD = 55;
const int BEND_OFF_THRESHOLD = 50;

const unsigned long PRINT_INTERVAL_MS = 600;
const unsigned long GESTURE_STABLE_MS = 350;
const unsigned long AUDIO_COOLDOWN_MS = 1800;

unsigned long lastPrint = 0;
unsigned long lastTrigger = 0;
unsigned long pendingGestureSince = 0;

String lastGesture = "UNKNOWN";
String pendingGesture = "UNKNOWN";

// ------------------------------------------------------------
// Read and average several ADC samples to reduce small jitter.
// ------------------------------------------------------------
int readStableADC(int pin) {
  uint32_t total = 0;
  const int sampleCount = 8;

  for (int sample = 0; sample < sampleCount; sample++) {
    total += analogRead(pin);
    delayMicroseconds(150);
  }

  return (int)(total / sampleCount);
}

// ------------------------------------------------------------
// Convert the ADC reading to a calibrated 0-100% bend value.
// ------------------------------------------------------------
int calculateBendPercent(int finger, int adc) {
  const int straight = adcStraight[finger];
  const int bent = adcFullyBent[finger];

  if (straight == bent) return 0;

  float percent = 100.0f * (adc - straight) / (float)(bent - straight);
  percent = constrain(percent, 0.0f, 100.0f);

  return (int)(percent + 0.5f);
}

// ------------------------------------------------------------
// Read all five potentiometers. Each pin is sampled separately.
// ------------------------------------------------------------
void readFingers() {
  for (int i = 0; i < 5; i++) {
    int newReading = readStableADC(flexPins[i]);

    // Low-pass filter: smooth sudden single-sample fluctuations.
    filteredRaw[i] = (int)(0.35f * newReading + 0.65f * filteredRaw[i]);
    rawValue[i] = filteredRaw[i];

    bendPercent[i] = calculateBendPercent(i, rawValue[i]);

    // Hysteresis avoids flickering around the 55% threshold.
    if (isBent[i]) {
      if (bendPercent[i] <= BEND_OFF_THRESHOLD) {
        isBent[i] = false;
      }
    } else {
      if (bendPercent[i] >= BEND_ON_THRESHOLD) {
        isBent[i] = true;
      }
    }
  }
}

// ------------------------------------------------------------
// MPU6050 register write and read.
// ------------------------------------------------------------
bool mpuWrite(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(MPU_ADDRESS);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool readMPU() {
  Wire.beginTransmission(MPU_ADDRESS);
  Wire.write(0x3B);

  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(MPU_ADDRESS, (uint8_t)14, (uint8_t)true) != 14) return false;

  int16_t ax = (Wire.read() << 8) | Wire.read();
  int16_t ay = (Wire.read() << 8) | Wire.read();
  int16_t az = (Wire.read() << 8) | Wire.read();

  Wire.read();
  Wire.read(); // Temperature bytes (not used in this demo)

  int16_t gx = (Wire.read() << 8) | Wire.read();
  int16_t gy = (Wire.read() << 8) | Wire.read();
  int16_t gz = (Wire.read() << 8) | Wire.read();

  Serial.printf("MPU A(x,y,z)=%d,%d,%d  G(x,y,z)=%d,%d,%d\n", ax, ay, az, gx, gy, gz);
  return true;
}

// ------------------------------------------------------------
// Simple placeholder gestures. These are demo patterns only,
// not verified full ISL recognition.
// ------------------------------------------------------------
String classifyDemoGesture() {
  bool allStraight = true;
  bool allBent = true;

  for (int i = 0; i < 5; i++) {
    if (isBent[i]) allStraight = false;
    else allBent = false;
  }

  if (allStraight) return "DEMO_OPEN_HAND";
  if (allBent) return "DEMO_FIST";

  if (isBent[0] && !isBent[1] && !isBent[2] && !isBent[3] && !isBent[4]) {
    return "DEMO_THUMB_ONLY";
  }

  return "UNKNOWN";
}

void requestAudio(const String& gesture) {
  int fileNumber = 0;

  if (gesture == "DEMO_OPEN_HAND") fileNumber = 1;
  else if (gesture == "DEMO_FIST") fileNumber = 2;
  else if (gesture == "DEMO_THUMB_ONLY") fileNumber = 3;

  if (fileNumber > 0) {
    Serial.printf("AUDIO REQUEST: /MP3/000%d.mp3 (virtual test only)\n", fileNumber);
  }
}

// ------------------------------------------------------------
// Setup
// ------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  analogReadResolution(12);
  Wire.begin(21, 22);

  Serial.println();
  Serial.println("========================================");
  Serial.println("       ISL SMART GLOVE - 5 POT TEST");
  Serial.println("========================================");
  Serial.println("Click any potentiometer to focus it.");
  Serial.println("Mouse: drag the knob. Keyboard: Left/Right, PageUp/PageDown, Home/End.");
  Serial.println("Finger order: Thumb, Index, Middle, Ring, Pinky.");

  // Initialize filters from the current positions of all five pots.
  for (int i = 0; i < 5; i++) {
    filteredRaw[i] = readStableADC(flexPins[i]);
  }

  if (mpuWrite(0x6B, 0x00)) {
    Serial.println("MPU6050 detected at I2C address 0x68.");
  } else {
    Serial.println("MPU6050 not detected. Check SDA/SCL/VCC/GND.");
  }

  Serial.println("All five potentiometer inputs are ready.");
}

// ------------------------------------------------------------
// Main loop
// ------------------------------------------------------------
void loop() {
  readFingers();
  String gesture = classifyDemoGesture();

  if (millis() - lastPrint >= PRINT_INTERVAL_MS) {
    lastPrint = millis();

    Serial.println();
    Serial.println("------------ FINGER READINGS ------------");

    for (int i = 0; i < 5; i++) {
      Serial.printf("%-6s | GPIO %2d | ADC: %4d | Bend: %3d%% | %s\n",
                    fingerNames[i], flexPins[i], rawValue[i], bendPercent[i],
                    isBent[i] ? "BENT" : "STRAIGHT");
    }

    Serial.println("-----------------------------------------");
    Serial.print("Demo classification: ");
    Serial.println(gesture);

    if (!readMPU()) {
      Serial.println("MPU6050 read failed.");
    }
  }

  // Require a gesture to remain unchanged briefly before requesting audio.
  if (gesture != pendingGesture) {
    pendingGesture = gesture;
    pendingGestureSince = millis();
  }

  if (gesture != "UNKNOWN" &&
      gesture == pendingGesture &&
      gesture != lastGesture &&
      millis() - pendingGestureSince >= GESTURE_STABLE_MS &&
      millis() - lastTrigger >= AUDIO_COOLDOWN_MS) {

    requestAudio(gesture);
    lastGesture = gesture;
    lastTrigger = millis();
  }

  if (gesture == "UNKNOWN") {
    lastGesture = "UNKNOWN";
  }

  delay(20);
}
