#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>
#include <Wire.h>
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>

// Définition de la taille de l'écran
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
#define OLED_ADDR 0x3C

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// Capteur DHT
#define DHTPIN 2
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// Bouton
#define BUTTON_PIN D7

// Photorésistance
#define PHOTORESISTOR_PIN A0 // Broche de la photorésistance
#define LIGHT_THRESHOLD 50  // Seuil de luminosité pour éteindre l'écran

bool isScreenOff = false; // État de l'écran

// États
volatile bool showTemperature = true;
volatile bool needsRefresh = true;
volatile bool triggerAnimation = false;

// Paramètres d'animation
#define ANIMATION_SPEED 6 // Vitesse de l'animation (1-10)

float h = -1; // Humidité
float t = -99; // Température

unsigned long lastSensorUpdate = 0;
unsigned long lastCheckTime = 0;
unsigned long lastAutoScrollTime =
    0; // Temps de la dernière transition automatique
const unsigned long autoScrollInterval = 10000; // Intervalle de 10 secondes

unsigned long screenOffDelayStart = 0; // Temps de début du délai pour éteindre l'écran
unsigned long screenOnHoldStart = 0;  // Temps de début pour maintenir l'écran allumé
const unsigned long screenDelay = 10000; // Délai de 10 secondes

// Icônes
const unsigned char epd_bitmap_humidity_mid_28dp[] PROGMEM = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x06, 0x00, 0x00, 0x00, 0x0f, 0x00, 0x00, 0x00, 0x1f, 0x80, 0x00,
    0x00, 0x3f, 0xc0, 0x00, 0x00, 0x79, 0xe0, 0x00, 0x00, 0xf0, 0xf0, 0x00,
    0x01, 0xe0, 0x78, 0x00, 0x03, 0xc0, 0x3c, 0x00, 0x03, 0x80, 0x1c, 0x00,
    0x07, 0x00, 0x0e, 0x00, 0x06, 0x00, 0x06, 0x00, 0x06, 0x00, 0x06, 0x00,
    0x06, 0x00, 0x06, 0x00, 0x07, 0xff, 0xfe, 0x00, 0x07, 0xff, 0xfe, 0x00,
    0x07, 0xff, 0xfe, 0x00, 0x07, 0xff, 0xfe, 0x00, 0x03, 0xff, 0xfc, 0x00,
    0x01, 0xff, 0xf8, 0x00, 0x00, 0xff, 0xf0, 0x00, 0x00, 0x7f, 0xe0, 0x00,
    0x00, 0x1f, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00};

const unsigned char epd_bitmap_thermostat_28dp[] PROGMEM = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x01, 0xf0, 0x00, 0x00, 0x03, 0xf0, 0x00, 0x00,
    0x03, 0x39, 0xff, 0x00, 0x03, 0x19, 0xff, 0x00, 0x03, 0x18, 0x00, 0x00,
    0x03, 0x18, 0x00, 0x00, 0x03, 0x18, 0x00, 0x00, 0x03, 0x19, 0xf8, 0x00,
    0x03, 0x19, 0xf8, 0x00, 0x03, 0x18, 0x00, 0x00, 0x07, 0x18, 0x00, 0x00,
    0x0f, 0x1c, 0x00, 0x00, 0x0e, 0x0e, 0x00, 0x00, 0x0c, 0x06, 0x00, 0x00,
    0x0c, 0x06, 0x00, 0x00, 0x0f, 0xfe, 0x00, 0x00, 0x0f, 0xfe, 0x00, 0x00,
    0x0f, 0xfc, 0x00, 0x00, 0x07, 0xfc, 0x00, 0x00, 0x03, 0xf8, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

// Fonction pour dessiner un écran avec un décalage horizontal
void drawScreenContent(int16_t xOffset, bool temp) {
  if (temp) {
    display.drawBitmap(xOffset + 0, 4, epd_bitmap_thermostat_28dp, 28, 28,
                       SSD1306_WHITE);
    display.setTextSize(3);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(xOffset + 30, 8);
    display.print(F(" "));
    if (isnan(t)) {
      display.print(F("Er"));
    } else {
      display.print(int(t));
    }
    display.write(248); // °
    display.print(F("C"));
    // display.print(F(" C"));
  } else {
    display.drawBitmap(xOffset + 0, 4, epd_bitmap_humidity_mid_28dp, 28, 28,
                       SSD1306_WHITE);
    display.setTextSize(3);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(xOffset + 30, 8);
    display.print(F(" "));
    if (isnan(h)) {
      display.print(F("Er"));
    } else {
      display.print(int(h));
    }
    display.print(F(" %"));
  }
}

float easeInOutQuad(float t) {
  return t < 0.5 ? 2 * t * t : -1 + (4 - 2 * t) * t;
}

float easeOutCubic(float t) { return (--t) * t * t + 1; }

// Animation de transition avec easing (défilement vers la gauche)
void animateTransition(bool fromTemp, bool toTemp) {
  bool scrollLeft = fromTemp && !toTemp;  // Temp vers humidité → gauche
  bool scrollRight = !fromTemp && toTemp; // Humidité vers temp → droite

  for (int step = 0; step <= 100; step += ANIMATION_SPEED) {
    float progress = step / 100.0;
    float easedProgress = easeOutCubic(progress);
    int16_t offset = easedProgress * SCREEN_WIDTH;

    display.clearDisplay();

    if (scrollLeft) {
      drawScreenContent(-offset, fromTemp);
      drawScreenContent(SCREEN_WIDTH - offset, toTemp);
    } else if (scrollRight) {
      drawScreenContent(offset, fromTemp);
      drawScreenContent(-SCREEN_WIDTH + offset, toTemp);
    }

    display.display();
  }
}

void refreshScreen() {
  display.clearDisplay();
  drawScreenContent(0, showTemperature);
  display.display();
  needsRefresh = false;
}

void IRAM_ATTR handleButtonPress() {
  static unsigned long lastInterruptTime = 0;
  unsigned long interruptTime = millis();

  if (interruptTime - lastInterruptTime > 200) {
    showTemperature = !showTemperature;
    needsRefresh = true;
    triggerAnimation = true;

    screenOnHoldStart = millis(); // Maintient l'écran allumé pendant 10 secondes
    lastAutoScrollTime = millis(); // Réinitialise le temps de défilement automatique
    if (isScreenOff) {
      display.ssd1306_command(SSD1306_DISPLAYON); // Allume l'écran
      isScreenOff = false;
      needsRefresh = true;
    }
  }

  lastInterruptTime = interruptTime;
}

void showStartupScreen() {
  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 10); // Position centrée approximativement
  display.print(F("LUCAGOC.FR"));
  display.display();
  delay(2000); // Affiche pendant 2 secondes
}

void checkLightLevel() {
  int lightLevel = analogRead(PHOTORESISTOR_PIN);
  Serial.println(lightLevel); // Affiche le niveau de lumière sur le moniteur série

  if (lightLevel < LIGHT_THRESHOLD) {
    if (!isScreenOff && screenOffDelayStart == 0) {
      screenOffDelayStart = millis(); // Démarre le délai pour éteindre l'écran
    } else if (!isScreenOff && millis() - screenOffDelayStart >= screenDelay) {
      display.ssd1306_command(SSD1306_DISPLAYOFF); // Éteint l'écran
      isScreenOff = true;
      screenOffDelayStart = 0; // Réinitialise le délai
    }
  } else {
    screenOffDelayStart = 0; // Réinitialise le délai si la luminosité est suffisante
    if (isScreenOff) {
      display.ssd1306_command(SSD1306_DISPLAYON); // Allume l'écran
      isScreenOff = false;
      needsRefresh = true; // Force une mise à jour de l'écran
    }
  }
}

// === Paramètres WiFi et Home Assistant ===
const char* ssid = "MON_SUPER_SSID";
const char* password = "Miku_123456789";
#define HA_HOST "192.168.1.39" // Adresse IP Home Assistant
#define HA_PORT 8123
#define HA_TOKEN "MON_SUPER_TOKEN" // Remplacez par votre token

// Entités Home Assistant à mettre à jour
#define HA_ENTITY_TEMP "sensor.diy_sensor_temperature"
#define HA_ENTITY_HUM "sensor.diy_sensor_humidity"

void sendToHomeAssistant(float temp, float hum) {
  if (WiFi.status() != WL_CONNECTED) return;

  WiFiClient wifiClient;
  HTTPClient http;
  String url = String("http://") + HA_HOST + ":" + String(HA_PORT) + "/api/states/" + HA_ENTITY_TEMP;
  String payload = "{\"state\": \"" + String(temp, 1) + "\", \"attributes\": {\"unit_of_measurement\": \"°C\"}}";
  http.begin(wifiClient, url);
  http.addHeader("Authorization", String("Bearer ") + HA_TOKEN);
  http.addHeader("Content-Type", "application/json");
  http.sendRequest("POST", payload);
  http.end();

  url = String("http://") + HA_HOST + ":" + String(HA_PORT) + "/api/states/" + HA_ENTITY_HUM;
  payload = "{\"state\": \"" + String(hum, 1) + "\", \"attributes\": {\"unit_of_measurement\": \"%\"}}";
  http.begin(wifiClient, url);
  http.addHeader("Authorization", String("Bearer ") + HA_TOKEN);
  http.addHeader("Content-Type", "application/json");
  http.sendRequest("POST", payload);
  http.end();
}

void setup() {
  Serial.begin(9600);

  // Connexion WiFi pour Home Assistant
  WiFi.begin(ssid, password);
  Serial.print("Connexion WiFi...");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("Connecté !");

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println(F("Échec de l'initialisation de l'écran OLED"));
    while (true)
      ;
  }

  showStartupScreen(); // Affiche l'écran de démarrage

  display.clearDisplay();
  dht.begin();
  delay(2000);

  pinMode(BUTTON_PIN, INPUT);
  attachInterrupt(digitalPinToInterrupt(BUTTON_PIN), handleButtonPress, RISING);

  pinMode(PHOTORESISTOR_PIN, INPUT); // Configure la photorésistance

  lastSensorUpdate = millis();
  lastCheckTime = millis();
}

void loop() {
  unsigned long currentTime = millis();

  // Maintient l'écran allumé pendant 10 secondes après un appui sur le bouton
  if (screenOnHoldStart > 0 && currentTime - screenOnHoldStart >= screenDelay) {
    screenOnHoldStart = 0; // Réinitialise le maintien
  }

  // Mise à jour des capteurs toutes les 2s
  if (currentTime - lastSensorUpdate >= 2000) {
    h = dht.readHumidity();
    t = dht.readTemperature();
    lastSensorUpdate = currentTime;
    needsRefresh = true;

    // Envoi à Home Assistant
    if (!isnan(t) && !isnan(h)) {
      sendToHomeAssistant(t, h);
    }
  }

  // Transition automatique toutes les 10 secondes
  if (currentTime - lastAutoScrollTime >= autoScrollInterval) {
    lastAutoScrollTime = currentTime;
    showTemperature = !showTemperature;
    triggerAnimation = true;
  }

  // Vérifie régulièrement si mise à jour de l'écran nécessaire
  if (currentTime - lastCheckTime >= 100) {
    lastCheckTime = currentTime;

    if (triggerAnimation) {
      bool previousState = !showTemperature; // On vient de l'inverse
      animateTransition(previousState, showTemperature);
      triggerAnimation = false;
    }

    if (needsRefresh) {
      refreshScreen();
    }
  }

  // Vérifie le niveau de luminosité uniquement si l'écran n'est pas maintenu allumé
  if (screenOnHoldStart == 0) {
    checkLightLevel();
  }
}
