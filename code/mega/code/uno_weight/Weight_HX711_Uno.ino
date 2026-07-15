#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include "HX711.h"

// ==================================================
// HX711
// ==================================================
#define HX711_DT 4
#define HX711_SCK 5

// ==================================================
// Facteur de calibration
// ==================================================
const float CALIBRATION_FACTOR = 495.5135;

// ==================================================
// Objets
// ==================================================
HX711 scale;

LiquidCrystal_I2C lcd(0x27, 16, 2);

// ==================================================
// SETUP
// ==================================================
void setup() {
  Serial.begin(9600);

  // Initialisation du LCD
  lcd.init();
  lcd.backlight();
  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print("Initialisation");

  lcd.setCursor(0, 1);
  lcd.print("Please wait...");

  // Initialisation du HX711
  scale.begin(HX711_DT, HX711_SCK);

  delay(2000);

  // Vérification de la connexion
  if (!scale.wait_ready_timeout(3000)) {
    lcd.clear();

    lcd.setCursor(0, 0);
    lcd.print("HX711 Error");

    lcd.setCursor(0, 1);
    lcd.print("Check wiring");

    Serial.println("HX711 non detecte !");

    while (true) {
      delay(100);
    }
  }

  // Appliquer le facteur de calibration
  scale.set_scale(CALIBRATION_FACTOR);

  // Mise à zéro
  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print("Remove weight");

  lcd.setCursor(0, 1);
  lcd.print("Zero in 5 sec");

  Serial.println("Retirez tout poids de la plateforme.");
  Serial.println("Mise a zero dans 5 secondes...");

  delay(5000);

  scale.tare(30);

  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print("Scale ready!");

  lcd.setCursor(0, 1);
  lcd.print("Place object");

  Serial.println("Balance prete !");

  delay(1500);

  lcd.clear();
}

// ==================================================
// LOOP
// ==================================================
void loop() {
  if (scale.wait_ready_timeout(1000)) {
    // Moyenne de 15 mesures
    float weight = scale.get_units(15);

    // Supprimer les petites variations autour de zéro
    if (weight > -2.0 && weight < 2.0) {
      weight = 0.0;
    }

    // Effacer les anciennes valeurs
    lcd.setCursor(0, 0);
    lcd.print("Weight:         ");

    lcd.setCursor(0, 1);
    lcd.print("                ");

    // Afficher le poids
    lcd.setCursor(0, 1);
    lcd.print(weight, 1);
    lcd.print(" g");

    // Moniteur série
    Serial.print("Weight: ");
    Serial.print(weight, 1);
    Serial.println(" g");
  } else {
    lcd.clear();

    lcd.setCursor(0, 0);
    lcd.print("HX711 Error");

    lcd.setCursor(0, 1);
    lcd.print("Check wiring");

    Serial.println("HX711 non detecte !");
  }

  delay(500);
}
