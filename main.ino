#include "SdsDustSensor.h"
#include "RunningAverage.h"   // Library Manager: "RunningAverage" by Rob Tillaart
// #include "Wire.h"
// #include "LiquidCrystal_I2C.h"

const int rxPin = 6;
const int txPin = 7;
const int speakerPin = 5;
const int tasterPin = 2;
const int onboardLEDPin = 13;
const int lightRedPin = 10;
const int lightYellowPin = 9;
const int lightGreenPin = 8;
SdsDustSensor sds(rxPin, txPin);
bool alarm = false;
const int min_alarmcount = 3;
int alarmcount = 0;
// Fixed Feinstaub thresholds, used only until the rolling baseline below is
// filled (i.e. during the first ~baselineWindow loops after power-up).
// PM10 Feinstaub: Grenzwert 15 µg/m³
// PM2.5 Feinstaub: Grenzwert 5 µg/m³
const int threshold_10 = 32;
const int threshold_25 = 16;

// Moving-baseline edge detection (takes over once the baseline is warmed up):
// a rolling average of recent readings forms an adaptive baseline, and the
// alarm fires when a new reading rises more than edgeDelta above that baseline.
const int baselineWindow = 30;    // samples kept for the rolling baseline (~30 loops)
const float edgeDelta_25 = 10.0;  // PM2.5 rise above baseline that counts as an edge (µg/m³)
const float edgeDelta_10 = 15.0;  // PM10 rise above baseline that counts as an edge (µg/m³)
RunningAverage baseline25(baselineWindow);
RunningAverage baseline10(baselineWindow);
volatile int tastercount = 0;

// LiquidCrystal_I2C lcd(0x27, 16, 2);

// #if defined(ARDUINO) && ARDUINO >= 100
// #define printByte(args)  write(args);
// #else
// #define printByte(args)  print(args,BYTE);
// #endif

// uint8_t bell[8]  = {0x4,0xe,0xe,0xe,0x1f,0x0,0x4};
// uint8_t note[8]  = {0x2,0x3,0x2,0xe,0x1e,0xc,0x0};
// uint8_t clock[8] = {0x0,0xe,0x15,0x17,0x11,0xe,0x0};
// uint8_t heart[8] = {0x0,0xa,0x1f,0x1f,0xe,0x4,0x0};
// uint8_t duck[8]  = {0x0,0xc,0x1d,0xf,0xf,0x6,0x0};
// uint8_t check[8] = {0x0,0x1,0x3,0x16,0x1c,0x8,0x0};
// uint8_t cross[8] = {0x0,0x1b,0xe,0x4,0xe,0x1b,0x0};
// uint8_t retarrow[8] = {	0x1,0x1,0x5,0x9,0x1f,0x8,0x4};


void setup() {
  pinMode(onboardLEDPin, OUTPUT);
  Serial.begin(9600);
  sds.begin();

  Serial.println(sds.queryFirmwareVersion().toString()); // prints firmware version
  Serial.println(sds.setActiveReportingMode().toString()); // ensures sensor is in 'active' reporting mode
  Serial.println(sds.setContinuousWorkingPeriod().toString()); // ensures sensor has continuous working period - default but not recommended

  pinMode(speakerPin, OUTPUT);
  pinMode(tasterPin, INPUT);
  pinMode(lightRedPin, OUTPUT);
  pinMode(lightYellowPin, OUTPUT);
  pinMode(lightGreenPin, OUTPUT);

  int checkPin = digitalPinToInterrupt(tasterPin);
  if (checkPin == -1) {
    Serial.println("Not a valid interrupt pin!");
  } else {
    Serial.println("Valid interrupt pin.");
    attachInterrupt(checkPin, pin_ISR, RISING);
  }

  SwitchLights(6);
  digitalWrite(onboardLEDPin, HIGH);
  digitalWrite(speakerPin, HIGH);
  delay(100);
  digitalWrite(onboardLEDPin, LOW);
  digitalWrite(speakerPin, LOW);
  delay(400);


  // lcd.init();
  // lcd.backlight();
  // lcd.createChar(0, bell);
  // lcd.createChar(1, note);
  // lcd.createChar(2, clock);
  // lcd.createChar(3, heart);
  // lcd.createChar(4, duck);
  // lcd.createChar(5, check);
  // lcd.createChar(6, cross);
  // lcd.createChar(7, retarrow);
  // lcd.home();
}

void loop() {
  PmResult pm = sds.readPm();
  if (pm.isOk()) {
    Serial.print("PM2.5 = ");
    Serial.print(pm.pm25);
    Serial.print(", PM10 = ");
    Serial.println(pm.pm10);

    //level 1-5
    //min 1 max 5
    float x = pm.pm25/4;    //1-20
    float y = pm.pm10/9;    //5-45
    int val = constrain((int) max(x, y), 1, 5);
    SwitchLights(val);

    bool triggered;
    if (baseline25.getCount() < baselineWindow) {
      // Baseline not yet warmed up: fall back to the fixed Feinstaub thresholds.
      triggered = (pm.pm10 > threshold_10 || pm.pm25 > threshold_25);
    } else {
      // Adaptive edge detection: compare against the baseline *before* folding
      // this reading into it, so a sharp rise still stands out from the average.
      triggered = (pm.pm25 - baseline25.getAverage() > edgeDelta_25) ||
                  (pm.pm10 - baseline10.getAverage() > edgeDelta_10);
    }

    baseline25.addValue(pm.pm25);
    baseline10.addValue(pm.pm10);

    if (triggered) {
      alarmcount++;
    } else {
      alarmcount--;
    }
    alarmcount = constrain(alarmcount, 0, min_alarmcount);

    if (alarmcount >= min_alarmcount) {alarm = true;}
    if (alarmcount == 0) {alarm = false;}

    // lcd.setCursor(0, 0);
    // lcd.print("PM 10 : ");
    // lcd.print(pm.pm10);
    // lcd.setCursor(15, 0);
    // lcd.printByte(0);
    // lcd.setCursor(0, 1);
    // lcd.print("PM 2.5: ");
    // lcd.print(pm.pm25);

  } else {
    Serial.print("Could not read values from sensor, reason: ");
    Serial.println(pm.statusToString());
    SwitchLights(0);
  }

  if (tastercount == 300) {
    Serial.println("Taster gedrückt - Kein Alarm für 5min!");
  }
  if (tastercount > 0) {tastercount--;}

  if (alarm && tastercount == 0) {
    digitalWrite(onboardLEDPin, HIGH);
    digitalWrite(speakerPin, HIGH);
    delay(250);
    digitalWrite(onboardLEDPin, LOW);
    digitalWrite(speakerPin, LOW);
    delay(250);
  } else{
    delay(500);
  }
}

void pin_ISR() {
  int taster = digitalRead(tasterPin);
  if (taster == HIGH) {
    tastercount = 300;
  }
}

void SwitchLights (int level) {
  // seven levels of lights
  if (level == 0) {
    digitalWrite(lightRedPin, LOW);
    digitalWrite(lightYellowPin, LOW);
    digitalWrite(lightGreenPin, LOW);
  }
  else if (level == 1) {
    digitalWrite(lightRedPin, LOW);
    digitalWrite(lightYellowPin, LOW);
    digitalWrite(lightGreenPin, HIGH);
  }
  else if (level == 2) {
    digitalWrite(lightRedPin, LOW);
    digitalWrite(lightYellowPin, HIGH);
    digitalWrite(lightGreenPin, HIGH);
  }
  else if (level == 3) {
    digitalWrite(lightRedPin, LOW);
    digitalWrite(lightYellowPin, HIGH);
    digitalWrite(lightGreenPin, LOW);
  }
  else if (level == 4) {
    digitalWrite(lightRedPin, HIGH);
    digitalWrite(lightYellowPin, HIGH);
    digitalWrite(lightGreenPin, LOW);
  }
  else if (level == 5) {
    digitalWrite(lightRedPin, HIGH);
    digitalWrite(lightYellowPin, LOW);
    digitalWrite(lightGreenPin, LOW);
  }
  else if (level == 6) {
    digitalWrite(lightRedPin, HIGH);
    digitalWrite(lightYellowPin, HIGH);
    digitalWrite(lightGreenPin, HIGH);
  }
}