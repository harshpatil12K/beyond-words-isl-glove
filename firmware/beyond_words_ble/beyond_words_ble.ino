/*
  Beyond Words — 4-Finger ISL Sign-to-Speech Glove (ESP32 BLE)
  Board: ESP32 Dev Module (ESP32 Arduino Core v3.1.1)
  Upload & Serial Monitor Speed: 115200 baud
  Libraries: Built-in BLEDevice only (no external libraries, no classes)

  Wiring (ADC1 only — BLE safe):
    Thumb  -> GPIO 36 (VP)
    Index  -> GPIO 39 (VN)
    Middle -> GPIO 34 (D34)
    Ring   -> GPIO 35 (D35)
*/

#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"

// Must match app.js BLE settings
#define DEVICE_NAME   "ISL-BeyondWords"
#define SERVICE_UUID  "12345678-1234-5678-1234-56789abcdef0"
#define CHAR_UUID     "12345678-1234-5678-1234-56789abcdef1"

// Pinout & calibration (Thumb, Index, Middle, Ring)
const int NUM_FINGERS = 4;
const int FLEX_PIN[NUM_FINGERS] = {36, 39, 34, 35};
const char* FINGER_NAME[NUM_FINGERS] = {"Thumb", "Index", "Middle", "Ring"};

// Latest calibrated FLAT and BENT readings
int FLAT[NUM_FINGERS] = {615, 597, 402, 222};
int BENT[NUM_FINGERS] = {186,  42,   0, 125};

// Hold-steady debounce time in milliseconds (~0.4 seconds)
const unsigned long HOLD_MS = 400;

BLEServer* pServer = NULL;
BLECharacteristic* pCharacteristic = NULL;

bool wasConnected = false;
String candidateKey = "0000";
String lastSentKey  = "0000";
unsigned long candidateStart = 0;

// Read one flex sensor cleanly (discard 1st read + 50us settle + 16-sample average)
int readFlexSmooth(int pin) {
  analogRead(pin);
  delayMicroseconds(50);

  long sum = 0;
  for (int i = 0; i < 16; i++) {
    sum += analogRead(pin);
  }
  return (int)(sum / 16);
}

// Build the 4-bit sign key like "1010" (1 = Bent, 0 = Flat)
String readSignKey() {
  String key = "";
  for (int i = 0; i < NUM_FINGERS; i++) {
    int raw = readFlexSmooth(FLEX_PIN[i]);
    int threshold = (FLAT[i] + BENT[i]) / 2;

    // All 4 sensors read lower when bent (including Middle dropping to 0 = BENT)
    bool isBent = (raw < threshold);
    key += isBent ? '1' : '0';
  }
  return key;
}

void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0); // Prevent false brownout resets during BLE startup
  Serial.begin(115200);
  delay(500);
  Serial.println("\n--- Beyond Words (4-Finger ISL BLE) Starting ---");

  // 12-bit ADC with 11dB attenuation
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);

  // Initialize BLE (ESP32 Core v3.1.1)
  BLEDevice::init(DEVICE_NAME);
  pServer = BLEDevice::createServer();

  BLEService* pService = pServer->createService(SERVICE_UUID);
  pCharacteristic = pService->createCharacteristic(
    CHAR_UUID,
    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
  );
  pCharacteristic->addDescriptor(new BLE2902());
  pCharacteristic->setValue("0000");

  pService->start();

  BLEAdvertising* pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->setScanResponse(true);
  BLEDevice::startAdvertising();

  Serial.println("BLE ready! Waiting for Android Chrome to connect...");
  Serial.println("Device name: ISL-BeyondWords");
}

void loop() {
  bool isConnected = (pServer->getConnectedCount() > 0);

  // Handle connect / disconnect status cleanly without using any classes
  if (isConnected && !wasConnected) {
    wasConnected = true;
    Serial.println(">> Phone connected!");
  } else if (!isConnected && wasConnected) {
    wasConnected = false;
    Serial.println(">> Phone disconnected. Restarting BLE advertising...");
    delay(300);
    BLEDevice::startAdvertising();
  }

  String currentKey = readSignKey();

  // Check if the hand pose changed
  if (currentKey != candidateKey) {
    candidateKey = currentKey;
    candidateStart = millis();
  }

  // Trigger only after holding the pose steady for HOLD_MS (400 ms)
  if ((millis() - candidateStart >= HOLD_MS) && (currentKey != lastSentKey)) {
    lastSentKey = currentKey;

    if (currentKey == "0000") {
      Serial.println("Rest state (0000) — ready for next sign");
    } else {
      Serial.print("Sign held steady -> ");
      Serial.println(currentKey);

      if (isConnected) {
        pCharacteristic->setValue(currentKey.c_str());
        pCharacteristic->notify();
        Serial.println("   Sent over BLE!");
      }
    }
  }

  delay(20);
}
