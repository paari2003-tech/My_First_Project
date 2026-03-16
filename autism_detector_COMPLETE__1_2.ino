// ============================================================
//  AUTISM SENSORY OVERLOAD DETECTOR - DIAGNOSTIC VERSION
//  Board  : LGT8F328P
//  Clock  : External 16MHz
//  Serial : 9600 baud
// ============================================================
#include <Wire.h>
#include <BH1750.h>

#define SOUND_PIN   A0
#define LED_GREEN   11
#define LED_YELLOW  10
#define LED_RED     9
#define BUZZER_PIN  8

int SOUND_BASELINE = 0;
int SOUND_WARN     = 0;
int SOUND_ALERT    = 0;

#define LIGHT_SAFE_MAX   200.0
#define LIGHT_WARN_MAX  1000.0
#define BUZZER_HZ        500

BH1750 lightMeter;
bool bh1750Ready = false;
unsigned long lastPrint  = 0;
unsigned long alertStart = 0;
bool inAlert = false;

void allOff() {
  digitalWrite(LED_GREEN,  LOW);
  digitalWrite(LED_YELLOW, LOW);
  digitalWrite(LED_RED,    LOW);
  noTone(BUZZER_PIN);
}

void startupTest() {
  for (int i = 0; i < 3; i++) {
    digitalWrite(LED_GREEN,  HIGH);
    digitalWrite(LED_YELLOW, HIGH);
    digitalWrite(LED_RED,    HIGH);
    delay(300); allOff(); delay(300);
  }
  digitalWrite(LED_GREEN,  HIGH); delay(500); digitalWrite(LED_GREEN,  LOW);
  digitalWrite(LED_YELLOW, HIGH); delay(500); digitalWrite(LED_YELLOW, LOW);
  digitalWrite(LED_RED,    HIGH); delay(500); digitalWrite(LED_RED,    LOW);
  tone(BUZZER_PIN, BUZZER_HZ); delay(400); noTone(BUZZER_PIN);
  delay(200);
}

void calibrateSound() {
  Serial.println("  Stay QUIET 3 seconds...");
  for (int i = 0; i < 6; i++) {
    digitalWrite(LED_GREEN, HIGH); delay(250);
    digitalWrite(LED_GREEN, LOW);  delay(250);
  }
  long total = 0;
  for (int i = 0; i < 100; i++) {
    total += analogRead(SOUND_PIN);
    delay(20);
  }
  SOUND_BASELINE = total / 100;
  SOUND_WARN     = SOUND_BASELINE + 8;
  SOUND_ALERT    = SOUND_BASELINE + 20;
  Serial.print("  Baseline="); Serial.print(SOUND_BASELINE);
  Serial.print(" Warn=");      Serial.print(SOUND_WARN);
  Serial.print(" Alert=");     Serial.println(SOUND_ALERT);

  // Tell user if A0 is floating
  if (SOUND_BASELINE > 200 && SOUND_BASELINE < 300) {
    Serial.println("  WARNING: Sound=254 means A0 wire is loose!");
    Serial.println("  Check: sensor OUT pin -> Arduino A0");
  } else {
    Serial.println("  Sound sensor OK!");
  }

  for (int i = 0; i < 3; i++) {
    digitalWrite(LED_GREEN, HIGH); delay(100);
    digitalWrite(LED_GREEN, LOW);  delay(100);
  }
}

// ── I2C Scanner — finds what address BH1750 is on ───────────
void scanI2C() {
  Serial.println("  Scanning I2C bus...");
  int found = 0;
  for (byte addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    byte err = Wire.endTransmission();
    if (err == 0) {
      Serial.print("  Found device at address 0x");
      if (addr < 16) Serial.print("0");
      Serial.println(addr, HEX);
      found++;
    }
  }
  if (found == 0) {
    Serial.println("  No I2C devices found!");
    Serial.println("  Check SDA->A4  SCL->A5");
    Serial.println("  Check ADDR->GND rail");
    Serial.println("  Check VCC->red rail");
  } else {
    Serial.print("  Total devices found: ");
    Serial.println(found);
  }
}

void setup() {
  Serial.begin(9600);
  delay(500);

  pinMode(LED_GREEN,  OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(LED_RED,    OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  allOff();

  Serial.println("=========================================");
  Serial.println("   AUTISM SENSORY OVERLOAD DETECTOR");
  Serial.println("   LGT8F328P  |  External 16MHz");
  Serial.println("=========================================");

  // I2C init
  Wire.begin();
  delay(500);

  // Scan first — shows if BH1750 is even visible
  scanI2C();

  // Try BH1750
  delay(200);
  if (lightMeter.begin(BH1750::CONTINUOUS_HIGH_RES_MODE)) {
    bh1750Ready = true;
    delay(300);
    float test = lightMeter.readLightLevel();
    Serial.println("  BH1750 : OK!");
    Serial.print("  Test lux = ");
    Serial.println(test);
  } else {
    bh1750Ready = false;
    Serial.println("  BH1750 : FAILED");
  }

  Serial.println("=========================================");
  startupTest();
  calibrateSound();

  Serial.println("=========================================");
  Serial.print("  Sound WARN  > "); Serial.println(SOUND_WARN);
  Serial.print("  Sound ALERT > "); Serial.println(SOUND_ALERT);
  Serial.println("  Light WARN  > 200 lux");
  Serial.println("  Light ALERT > 1000 lux");
  Serial.println("=========================================");
  Serial.println("Sound | Light | State          | Trigger");
  Serial.println("-----------------------------------------");
}

void loop() {
  int   soundVal = analogRead(SOUND_PIN);
  float lightVal = 0.0;

  if (bh1750Ready) {
    lightVal = lightMeter.readLightLevel();
    if (lightVal < 0 || lightVal > 100000) lightVal = 0;
  }

  int state = 0;
  if      (soundVal > SOUND_ALERT  || lightVal > LIGHT_WARN_MAX)  state = 2;
  else if (soundVal > SOUND_WARN   || lightVal > LIGHT_SAFE_MAX)  state = 1;
  else                                                              state = 0;

  if (state == 2 && !inAlert) { alertStart = millis(); inAlert = true; }
  if (state != 2) inAlert = false;

  allOff();
  if      (state == 0) { digitalWrite(LED_GREEN,  HIGH); }
  else if (state == 1) { digitalWrite(LED_YELLOW, HIGH); }
  else                 { digitalWrite(LED_RED, HIGH); tone(BUZZER_PIN, BUZZER_HZ); }

  if (millis() - lastPrint > 500) {
    Serial.print(soundVal);
    Serial.print(" | ");
    Serial.print(lightVal, 1);
    Serial.print(" | ");

    if      (state == 0) Serial.print("SAFE    GREEN   | ");
    else if (state == 1) Serial.print("WARNING YELLOW  | ");
    else {
      Serial.print("ALERT   RED     | ");
      Serial.print((millis() - alertStart) / 1000);
      Serial.print("s | ");
    }

    if      (soundVal > SOUND_ALERT && lightVal > LIGHT_WARN_MAX) Serial.println("BOTH");
    else if (soundVal > SOUND_ALERT)    Serial.println("SOUND");
    else if (lightVal > LIGHT_WARN_MAX) Serial.println("LIGHT");
    else if (soundVal > SOUND_WARN)     Serial.println("sound-warn");
    else if (lightVal > LIGHT_SAFE_MAX) Serial.println("light-warn");
    else                                Serial.println("-");

    lastPrint = millis();
  }
  delay(50);
}
