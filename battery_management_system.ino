// 2S Li-ion Battery Management System (Arduino Uno)
// Protection: OV > 8.4 V, UV < 6.0 V, OC > 5 A, OT > 45 C
// Recovery: 3 minutes after the fault clears, using DS3231 Alarm 1
// Logging: CSV on microSD (SPI)

#include <Wire.h>
#include <RTClib.h>
#include <SPI.h>
#include <SD.h>

// ---------- Pins ----------
const int PIN_CURRENT = A0;
const int PIN_VOLTAGE = A1;
const int PIN_TEMP    = A2;
const int PIN_RELAY   = 2;
const int PIN_SD_CS   = 10;

// ---------- Calibration ----------
const float ADC_RES = 1023.0;
const float VREF    = 5.0;
const float R1 = 30000.0;
const float R2 = 10000.0;
const float ACS712_OFFSET = 2.5;
// Must match your module: 0.185 = ACS712 5 A, 0.100 = ACS712 20 A
// Set for the 20 A module (ACS712-20A)
const float ACS712_SENS = 0.100;

// ---------- Limits ----------
const float V_MAX       = 8.4;
const float V_MIN       = 6.0;
const float TEMP_MAX    = 45.0;
const float CURRENT_MAX = 5.0;

const int RELAY_ON  = LOW;    // active-low relay module
const int RELAY_OFF = HIGH;

const int32_t RECOVERY_SECONDS = 180;
const unsigned long LOG_INTERVAL_MS = 5000;
const char LOG_FILE[] = "bms_log.csv";   // SD library needs 8.3 file names

RTC_DS3231 rtc;
bool relayClosed = false;
bool recoveryPending = false;
const char *status = "NORMAL";
unsigned long lastLog = 0;

void setRelay(bool closed) {
  digitalWrite(PIN_RELAY, closed ? RELAY_ON : RELAY_OFF);
  relayClosed = closed;
}

float readAverage(int pin) {
  long sum = 0;
  for (int i = 0; i < 20; i++) {
    sum += analogRead(pin);
    delay(1);
  }
  return (sum / 20.0) * VREF / ADC_RES;   // volts at the pin
}

float readVoltage()     { return readAverage(PIN_VOLTAGE) * (R1 + R2) / R2; }
float readTemperature() { return readAverage(PIN_TEMP) * 100.0; }   // LM35: 10 mV per C
float readCurrent() {
  return fabs((readAverage(PIN_CURRENT) - ACS712_OFFSET) / ACS712_SENS);
}

const char *findFault(float v, float t, float i) {
  if (i > CURRENT_MAX) return "OVERCURRENT";
  if (v > V_MAX)       return "OVERVOLTAGE";
  if (v < V_MIN)       return "UNDERVOLTAGE";
  if (t > TEMP_MAX)    return "OVERTEMP";
  return NULL;
}

void armRecoveryAlarm() {
  rtc.clearAlarm(1);
  rtc.setAlarm1(rtc.now() + TimeSpan(RECOVERY_SECONDS), DS3231_A1_Hour);
  recoveryPending = true;
}

void logData(float v, float t, float i) {
  DateTime now = rtc.now();
  char stamp[] = "YYYY-MM-DD,hh:mm:ss";
  now.toString(stamp);

  File f = SD.open(LOG_FILE, FILE_WRITE);
  Print *outputs[] = { &Serial, f ? &f : NULL };
  for (Print *out : outputs) {
    if (!out) continue;
    out->print(stamp);             out->print(',');
    out->print(v, 2);              out->print(',');
    out->print(t, 1);              out->print(',');
    out->print(i, 2);              out->print(',');
    out->print(relayClosed ? F("RELAY_ON") : F("RELAY_OFF"));
    out->print(',');
    out->println(status);
  }
  if (f) f.close();
}

void setup() {
  // Start with the load disconnected until the first good reading
  setRelay(false);            // set HIGH before OUTPUT so the relay does not click on at boot
  pinMode(PIN_RELAY, OUTPUT);
  Serial.begin(9600);

  if (!rtc.begin()) {
    Serial.println(F("RTC not found. Load stays disconnected."));
    while (1);
  }
  if (rtc.lostPower()) {
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  }
  rtc.writeSqwPinMode(DS3231_OFF);   // alarm flag is read over I2C
  rtc.disableAlarm(2);
  rtc.clearAlarm(1);
  rtc.clearAlarm(2);

  if (!SD.begin(PIN_SD_CS)) {
    Serial.println(F("SD card failed. Protection continues without logging."));
  } else if (!SD.exists(LOG_FILE)) {
    File f = SD.open(LOG_FILE, FILE_WRITE);
    if (f) {
      f.println(F("Date,Time,Voltage(V),Temperature(C),Current(A),Relay,Status"));
      f.close();
    }
  }
}

void loop() {
  float v = readVoltage();
  float t = readTemperature();
  float i = readCurrent();

  const char *fault = findFault(v, t, i);
  const char *previous = status;

  if (fault) {
    setRelay(false);        // disconnect first, then talk to the RTC
    status = fault;
    armRecoveryAlarm();     // timer restarts while the fault persists
  } else if (recoveryPending) {
    status = "RECOVERY_WAIT";
    if (rtc.alarmFired(1)) {
      rtc.clearAlarm(1);
      recoveryPending = false;
      status = "NORMAL";
      setRelay(true);
    }
  } else {
    status = "NORMAL";
    if (!relayClosed) setRelay(true);
  }

  // Log on every change of status, and every 5 seconds
  if (status != previous || millis() - lastLog >= LOG_INTERVAL_MS) {
    lastLog = millis();
    logData(v, t, i);
  }
  delay(100);
}
