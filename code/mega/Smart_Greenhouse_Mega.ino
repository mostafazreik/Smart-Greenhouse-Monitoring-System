#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>

// ==================================================
// DHT11
// ==================================================
#define DHT_PIN 2
#define DHT_TYPE DHT11

// ==================================================
// Capteurs analogiques
// ==================================================
#define WATER_PIN A0
#define SOIL_PIN A1
#define SOUND_ANALOG_PIN A2
#define LDR_PIN A3

// ==================================================
// Laser et buzzer
// ==================================================
#define LASER_RECEIVER_PIN 3
#define BUZZER_PIN 4
#define LASER_POWER_PIN 6

/*
  LOW signifie que le récepteur reçoit le laser.
  Si le fonctionnement est inversé, remplacer LOW par HIGH.
*/
#define LASER_RECEIVED_STATE LOW

// ==================================================
// Sorties
// ==================================================
#define LED_PIN 7
#define FAN_PIN 8
#define RELAY_PIN 9

// ==================================================
// Capteur de débit
// Arduino Mega : signal du capteur sur D18
// ==================================================
#define FLOW_PIN 18

// ==================================================
// Seuils
// ==================================================
#define DRY_VALUE 700
#define LIGHT_THRESHOLD 400
#define FAN_TEMPERATURE 30

#define SOUND_MAX_LEVEL 200
#define SOUND_ALARM_PERCENT 80
#define SOUND_ALARM_HOLD_TIME 1000UL

#define PAGE_DURATION 3000UL

// Valeur approximative pour le YF-S201
const float FLOW_PULSES_PER_LITER = 450.0;

// ==================================================
// Objets
// ==================================================
LiquidCrystal_I2C lcd(0x27, 16, 2);
DHT dht(DHT_PIN, DHT_TYPE);

// ==================================================
// Variables DHT11
// ==================================================
float temperature = NAN;
float humidity = NAN;

unsigned long lastDhtRead = 0;

// ==================================================
// Variables du capteur sonore
// ==================================================
unsigned long lastSoundDetectionTime = 0;

// ==================================================
// Variables du débitmètre
// ==================================================
volatile unsigned long flowPulseCount = 0;

unsigned long lastFlowUpdate = 0;

float flowRateLMin = 0.0;
float totalLiters = 0.0;

// ==================================================
// Variables LCD et moniteur série
// ==================================================
unsigned long lcdCycleStart = 0;
unsigned long lastLcdUpdate = 0;
unsigned long lastSerialUpdate = 0;

// ==================================================
// Interruption du débitmètre
// ==================================================
void countFlowPulse() {
  flowPulseCount++;
}

// ==================================================
// Effacer une ligne du LCD
// ==================================================
void clearLcdLine(byte line) {
  lcd.setCursor(0, line);
  lcd.print("                ");
}

// ==================================================
// Mesurer l'amplitude sonore
// ==================================================
int readSoundAmplitude() {
  int minimumValue = 1023;
  int maximumValue = 0;

  unsigned long measurementStart = millis();

  while (millis() - measurementStart < 50) {
    int soundSample = analogRead(SOUND_ANALOG_PIN);

    if (soundSample < minimumValue) {
      minimumValue = soundSample;
    }

    if (soundSample > maximumValue) {
      maximumValue = soundSample;
    }
  }

  return maximumValue - minimumValue;
}

// ==================================================
// Afficher le niveau d'eau
// ==================================================
void printWaterLevel(int waterValue) {
  if (waterValue < 100) {
    lcd.print("Empty");
  } else if (waterValue < 350) {
    lcd.print("Low");
  } else if (waterValue < 500) {
    lcd.print("Medium");
  } else {
    lcd.print("Full");
  }
}

// ==================================================
// SETUP
// ==================================================
void setup() {
  Serial.begin(9600);

  // LCD
  lcd.init();
  lcd.backlight();
  lcd.clear();

  // DHT11
  dht.begin();

  // Configuration des sorties
  pinMode(LED_PIN, OUTPUT);
  pinMode(FAN_PIN, OUTPUT);
  pinMode(RELAY_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LASER_POWER_PIN, OUTPUT);

  // Récepteur laser
  pinMode(LASER_RECEIVER_PIN, INPUT);

  // Débitmètre
  pinMode(FLOW_PIN, INPUT_PULLUP);

  attachInterrupt(
    digitalPinToInterrupt(FLOW_PIN),
    countFlowPulse,
    FALLING
  );

  // États initiaux
  digitalWrite(RELAY_PIN, HIGH); // Relais actif à LOW
  digitalWrite(LED_PIN, LOW);
  digitalWrite(FAN_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);
  digitalWrite(LASER_POWER_PIN, HIGH);

  lastFlowUpdate = millis();

  lcd.setCursor(0, 0);
  lcd.print("System Starting");

  lcd.setCursor(0, 1);
  lcd.print("Please wait...");

  delay(1500);

  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print("System Ready");

  lcd.setCursor(0, 1);
  lcd.print("Monitoring ON");

  delay(1500);

  lcd.clear();

  lcdCycleStart = millis();
}

// ==================================================
// LOOP
// ==================================================
void loop() {
  unsigned long currentMillis = millis();

  // ==================================================
  // Lecture du DHT11 toutes les 2 secondes
  // ==================================================
  if (currentMillis - lastDhtRead >= 2000 || lastDhtRead == 0) {
    lastDhtRead = currentMillis;

    float newTemperature = dht.readTemperature();
    float newHumidity = dht.readHumidity();

    if (!isnan(newTemperature)) {
      temperature = newTemperature;
    }

    if (!isnan(newHumidity)) {
      humidity = newHumidity;
    }
  }

  // ==================================================
  // Calcul du débit toutes les secondes
  // ==================================================
  if (currentMillis - lastFlowUpdate >= 1000) {
    unsigned long elapsedTime = currentMillis - lastFlowUpdate;
    unsigned long pulses;

    noInterrupts();

    pulses = flowPulseCount;
    flowPulseCount = 0;

    interrupts();

    flowRateLMin =
      (pulses * 60000.0) /
      (elapsedTime * FLOW_PULSES_PER_LITER);

    totalLiters += pulses / FLOW_PULSES_PER_LITER;

    lastFlowUpdate = currentMillis;
  }

  // ==================================================
  // Lecture des capteurs analogiques
  // ==================================================
  int waterValue = analogRead(WATER_PIN);
  int soilValue = analogRead(SOIL_PIN);
  int lightValue = analogRead(LDR_PIN);

  // ==================================================
  // Lecture du capteur sonore
  // ==================================================
  int soundAmplitude = readSoundAmplitude();

  int soundPercent = map(
    soundAmplitude,
    0,
    SOUND_MAX_LEVEL,
    0,
    100
  );

  soundPercent = constrain(soundPercent, 0, 100);

  currentMillis = millis();

  if (soundPercent >= SOUND_ALARM_PERCENT) {
    lastSoundDetectionTime = currentMillis;
  }

  bool soundAlarmActive =
    lastSoundDetectionTime != 0 &&
    currentMillis - lastSoundDetectionTime <
    SOUND_ALARM_HOLD_TIME;

  // ==================================================
  // Lecture du laser
  // ==================================================
  int laserReceiverState = digitalRead(LASER_RECEIVER_PIN);

  bool laserReceived =
    laserReceiverState == LASER_RECEIVED_STATE;

  digitalWrite(LASER_POWER_PIN, HIGH);

  // ==================================================
  // Contrôle de la pompe
  // ==================================================
  bool soilDry = soilValue > DRY_VALUE;
  bool pumpOn = false;

  if (soilDry) {
    digitalWrite(RELAY_PIN, LOW);
    pumpOn = true;
  } else {
    digitalWrite(RELAY_PIN, HIGH);
    pumpOn = false;
  }

  // ==================================================
  // Contrôle de la lampe
  // ==================================================
  bool darkCondition = lightValue < LIGHT_THRESHOLD;
  bool lampOn = false;

  if (darkCondition) {
    digitalWrite(LED_PIN, HIGH);
    lampOn = true;
  } else {
    digitalWrite(LED_PIN, LOW);
    lampOn = false;
  }

  // ==================================================
  // Contrôle du ventilateur
  // ==================================================
  bool fanOn = false;

  if (!isnan(temperature) &&
      temperature > FAN_TEMPERATURE) {

    digitalWrite(FAN_PIN, HIGH);
    fanOn = true;
  } else {
    digitalWrite(FAN_PIN, LOW);
    fanOn = false;
  }

  // ==================================================
  // Contrôle du buzzer
  // ==================================================
  bool laserAlarmActive = !laserReceived;

  bool systemAlarm =
    laserAlarmActive || soundAlarmActive;

  if (systemAlarm) {
    digitalWrite(BUZZER_PIN, HIGH);
  } else {
    digitalWrite(BUZZER_PIN, LOW);
  }

  // ==================================================
  // Affichage LCD
  // ==================================================
  if (currentMillis - lastLcdUpdate >= 500) {
    lastLcdUpdate = currentMillis;

    clearLcdLine(0);
    clearLcdLine(1);

    // Alarme prioritaire
    if (systemAlarm) {
      lcd.setCursor(0, 0);
      lcd.print("!!! ALARM !!!");

      lcd.setCursor(0, 1);

      if (laserAlarmActive && soundAlarmActive) {
        lcd.print("Laser + Noise");
      } else if (laserAlarmActive) {
        lcd.print("Laser beam cut");
      } else {
        lcd.print("Noise detected");
      }
    }

    // Affichage normal : cinq pages
    else {
      byte displayPage =
        ((currentMillis - lcdCycleStart) /
         PAGE_DURATION) % 5;

      // Page 1 : température, humidité, ventilateur
      if (displayPage == 0) {
        lcd.setCursor(0, 0);

        if (isnan(temperature) || isnan(humidity)) {
          lcd.print("DHT Error");
        } else {
          lcd.print("T:");
          lcd.print(temperature, 1);
          lcd.print("C H:");
          lcd.print((int)humidity);
          lcd.print("%");
        }

        lcd.setCursor(0, 1);
        lcd.print("Fan: ");
        lcd.print(fanOn ? "ON" : "OFF");
      }

      // Page 2 : niveau d'eau
      else if (displayPage == 1) {
        lcd.setCursor(0, 0);
        lcd.print("Water Level:");

        lcd.setCursor(0, 1);
        lcd.print("State: ");
        printWaterLevel(waterValue);
      }

      // Page 3 : sol et pompe
      else if (displayPage == 2) {
        lcd.setCursor(0, 0);
        lcd.print("Soil: ");
        lcd.print(soilDry ? "Dry" : "Wet");

        lcd.setCursor(0, 1);
        lcd.print("Pump: ");
        lcd.print(pumpOn ? "ON" : "OFF");
      }

      // Page 4 : lumière et lampe
      else if (displayPage == 3) {
        lcd.setCursor(0, 0);
        lcd.print("Light: ");
        lcd.print(darkCondition ? "Dark" : "Light");

        lcd.setCursor(0, 1);
        lcd.print("Lamp: ");
        lcd.print(lampOn ? "ON" : "OFF");
      }

      // Page 5 : débit
      else {
        lcd.setCursor(0, 0);
        lcd.print("Flow:");
        lcd.print(flowRateLMin, 1);
        lcd.print(" L/min");

        lcd.setCursor(0, 1);
        lcd.print("Total:");
        lcd.print(totalLiters, 2);
        lcd.print(" L");
      }
    }
  }

  // ==================================================
  // Moniteur série toutes les secondes
  // ==================================================
  if (currentMillis - lastSerialUpdate >= 1000) {
    lastSerialUpdate = currentMillis;

    Serial.print("Temperature: ");
    Serial.print(temperature);
    Serial.print(" C");

    Serial.print(" | Humidity: ");
    Serial.print(humidity);
    Serial.print("%");

    Serial.print(" | Fan: ");
    Serial.print(fanOn ? "ON" : "OFF");

    Serial.print(" | Water: ");
    Serial.print(waterValue);

    Serial.print(" | Soil: ");
    Serial.print(soilValue);

    Serial.print(" | Pump: ");
    Serial.print(pumpOn ? "ON" : "OFF");

    Serial.print(" | LDR: ");
    Serial.print(lightValue);

    Serial.print(" | Lamp: ");
    Serial.print(lampOn ? "ON" : "OFF");

    Serial.print(" | Noise: ");
    Serial.print(soundPercent);
    Serial.print("%");

    Serial.print(" | Laser: ");
    Serial.print(
      laserReceived ? "RECEIVED" : "CUT"
    );

    Serial.print(" | Buzzer: ");
    Serial.print(
      systemAlarm ? "ALARM" : "OFF"
    );

    Serial.print(" | Flow: ");
    Serial.print(flowRateLMin, 2);
    Serial.print(" L/min");

    Serial.print(" | Total: ");
    Serial.print(totalLiters, 3);
    Serial.println(" L");
  }
}
