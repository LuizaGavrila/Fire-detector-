#include "secrets.h"
#include <WiFi.h>
#include "ThingSpeak.h"
#include <DHT.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>


const char* WIFI_SSID = SECRET_SSID;     
const char* WIFI_PASS = SECRET_PASS;   

unsigned long const CHANNEL_ID = SECRET_CH_ID;    
const char* WRITE_API_KEY = SECRET_WRITE_APIKEY;  

//Definirea pinilor
#define DHTPIN 5       
#define SMOKE_PIN 35   
#define FLAME_PIN 14   
#define BUZZER_PIN 13  
#define LED_RED 16     
#define LED_GREEN 17   
#define DHTTYPE DHT22  
#define I2C_SDA_PIN 21 
#define I2C_SCL_PIN 22 


const int SMOKE_OFFSET_CORRECTION = 320;
// Pragurile 
const int PRAG_FUM_ALERTA = 120; 
const float PRAG_TEMP_ALERTA = 30.00; 

// Initializare componente
DHT dht(DHTPIN, DHTTYPE);
LiquidCrystal_I2C lcd(0x27, 16, 2); 

WiFiClient client;
bool alarmActive = false;
unsigned long lastLcd = 0;
unsigned long lastThingSpeakUpdate = 0;
const long updateInterval = 30000; 

void connectWiFi() {
  Serial.print("Conectare la ");
  Serial.println(WIFI_SSID);
  
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    digitalWrite(LED_GREEN, HIGH);
    delay(250);
    digitalWrite(LED_GREEN, LOW);
  }
  
  Serial.println("");
  Serial.println("WiFi Conectat!");
  Serial.print("Adresa IP: ");
  Serial.println(WiFi.localIP());
}

void setup() {
  Serial.begin(115200); 
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN); 

  pinMode(FLAME_PIN, INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  
  digitalWrite(BUZZER_PIN, LOW); 
  digitalWrite(LED_RED, LOW);
  digitalWrite(LED_GREEN, LOW);

  lcd.init();
  lcd.backlight();
  lcd.setCursor(0,0); lcd.print("Monitorizare Foc");
  lcd.setCursor(0,1); lcd.print("Init Wi-Fi...");
  
  connectWiFi();
  ThingSpeak.begin(client);
  dht.begin();
  lcd.clear();
  Serial.println("--- SETUP FINALIZAT ---"); 
}

void loop() {
  
  // 1. Citirea Senzorilor
  float temp = dht.readTemperature();
  int rawSmoke = analogRead(SMOKE_PIN);
int smoke = rawSmoke - SMOKE_OFFSET_CORRECTION;
if (smoke < 0) smoke = 0; 
  int flame = digitalRead(FLAME_PIN);
  
  bool flameDetected = (flame == LOW);
  bool dhtError = isnan(temp); 

  // 2. Logica de Alarmă
  bool alarmCond = (smoke > PRAG_FUM_ALERTA) || 
                   flameDetected || 
                   (!dhtError && (temp > PRAG_TEMP_ALERTA));

  // 3. Control Alarmă (Logica Simpla ON/OFF)
  if (alarmCond && !alarmActive) {
    alarmActive = true;
    digitalWrite(LED_RED, HIGH);
    digitalWrite(LED_GREEN, LOW);
    digitalWrite(BUZZER_PIN, HIGH); 
    Serial.println(">>> ALARMA ACTIVATA! <<<");
  } 
  else if (!alarmCond && alarmActive) {
    alarmActive = false;
    digitalWrite(BUZZER_PIN, LOW); // Oprim Buzzer-ul
    digitalWrite(LED_RED, LOW);
    digitalWrite(LED_GREEN, HIGH);
    Serial.println(">>> ALARMA OPRITA. <<<");
  }

  // 4. Afisare LCD & Serial Monitor
  if (millis() - lastLcd > 500) {

    //Afisare LCD
    lcd.setCursor(0,0);
    if (alarmActive) {
        lcd.print("!!! ALARMA !!!  "); 
    } else {
        lcd.print("T:"); 
        if (dhtError) lcd.print("ERR"); else lcd.print(temp, 1); 
        lcd.print((char)223); lcd.print("C S:"); lcd.print(smoke); 
    }
    
    lcd.setCursor(0,1);
    lcd.print("FLM:"); lcd.print(flameDetected ? "YES " : "NO");
    lcd.print(" ALARM:"); lcd.print(alarmCond ? "ON " : "OFF"); 

    //Afisare Serial Monitor
    Serial.print("SMK:"); Serial.print(smoke); Serial.print(" T:"); Serial.print(temp); 
    Serial.print(" FLM:"); Serial.print(flameDetected ? "ON" : "OFF"); 
    Serial.print(" ALARM:"); Serial.println(alarmCond ? "ON" : "OFF");
    
    lastLcd = millis();
  }

  // 5. Logare pe ThingSpeak
  if (millis() - lastThingSpeakUpdate > updateInterval) {
    if (WiFi.status() == WL_CONNECTED) {
      ThingSpeak.setField(1, temp); 
      ThingSpeak.setField(2, smoke); 
      ThingSpeak.setField(3, alarmActive ? 1 : 0); 

      int x = ThingSpeak.writeFields(CHANNEL_ID, WRITE_API_KEY);
      if(x == 200){
        Serial.println("ThingSpeak update OK.");
      } else {
        Serial.println("ThingSpeak update EROARE: " + String(x));
      }
    } else {
      connectWiFi();
    }
    lastThingSpeakUpdate = millis();
  }
  
  delay(50); 
}