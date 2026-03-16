#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <WiFiClient.h>
#include <ESP32Servo.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Adafruit_NeoPixel.h>
#include "DHT.h"
#include <Adafruit_PN532.h>

#ifdef __AVR__
#include <avr/power.h>
#endif

const char* ssid = "lovri";
const char* password = "12345678";

WiFiServer server(80);


#define fanPin1 19
#define fanPin2 18
#define servoPin 5
#define servoPin2 13
#define waterPin 34
#define gasPin 23
#define buzPin 25
#define pyroelectric 14
#define led_y 12
#define LED_PIN 26
#define LED_COUNT 4
#define DHTPIN 17
#define DHTTYPE DHT22
// IRQ i RST pinovi
#define PN532_IRQ   (2)
#define PN532_RESET (3)


// PN532 instanca i TwoWire (Wire)
TwoWire myWire2=TwoWire(1); // KORISTI SE DRUGI I2C PORT ZA KOMUNIKACIJU
Adafruit_PN532 nfc(PN532_IRQ, PN532_RESET, &myWire2);
String allowedCardID = "6DD17A05"; // Dozvoljeni ID kartice


LiquidCrystal_I2C mylcd(0x27, 16, 2);
Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);
Servo myservo;
Servo myservo2;
DHT dht(DHTPIN, DHTTYPE);

bool manualWindowOverride = false;
bool fanOn = false;
bool rgbEnabled = false;
bool rgbRunning = false;


// kod za buzzer
void beep(int pin, int freq, int duration_ms) {
  int period = 1000000 / freq; //u mikrosekundama
  int cycles = (duration_ms * 1000) / period;  //koliko puta treba generirati ciklus da bismo dobili ton zadane dužine
  for (int i = 0; i < cycles; i++) {
    digitalWrite(pin, HIGH);
    delayMicroseconds(period / 2);
    digitalWrite(pin, LOW);
    delayMicroseconds(period / 2);
  }
}

// --------- FUNKCIJE ZA IZVEDBU LIGHT-SHOWA --------------

unsigned long prevMillisColorWipe = 0;
int colorWipeIndex = 0;
bool colorWipeActive = false;
uint32_t colorWipeColor;
int colorWipeWait;

// Definicija niza boja
uint32_t wipeColors[] = {
  strip.Color(255, 0, 0),     // crvena
  strip.Color(0, 255, 0),     // zelena
  strip.Color(0, 0, 255),     // plava
  strip.Color(255, 255, 0),   // žuta
  strip.Color(0, 255, 255),   // tirkizna
  strip.Color(255, 0, 255),   // ljubičasta
  strip.Color(255, 255, 255), // bijela
  strip.Color(255, 128, 0),   // narančasta
  strip.Color(128, 0, 255),   // ljubičasta tamna
  strip.Color(0, 128, 128)    // teal
};

// Koliko boja ima u nizu
int wipeColorsCount = sizeof(wipeColors) / sizeof(wipeColors[0]);


void startColorWipe(uint32_t color, int wait) {
  colorWipeColor = color;
  colorWipeWait = wait;
  colorWipeIndex = 0;
  colorWipeActive = true;
}

int currentWipe = 0;

void updateColorWipe() {
  if (!colorWipeActive || !rgbEnabled) return;

  unsigned long currentMillis = millis();
  if (currentMillis - prevMillisColorWipe >= (unsigned long)colorWipeWait) {
    prevMillisColorWipe = currentMillis;

    if (colorWipeIndex < strip.numPixels()) {
      strip.setPixelColor(colorWipeIndex, colorWipeColor);
      strip.show();
      colorWipeIndex++;
    } else {
      colorWipeActive = false;
      // kad završi trenutna boja, idi na sljedeću
      currentWipe++;
      if (currentWipe < wipeColorsCount && rgbEnabled) {
        startColorWipe(wipeColors[currentWipe], colorWipeWait);
      }
    }
  }
}

// THEATER CHASE
bool chaseRainbowActive = false;
unsigned long prevMillisChase = 0;
int chaseStep = 0;
int chaseHue = 0;
int chaseWait = 50;


void startTheaterChaseRainbow(int wait) {
  chaseStep = 0;
  chaseHue = 0;
  chaseWait = wait;
  chaseRainbowActive = true;
}

void updateTheaterChaseRainbow() {
  if (!chaseRainbowActive || !rgbEnabled) return;

  unsigned long currentMillis = millis();
  if (currentMillis - prevMillisChase >= (unsigned long)chaseWait) {
    prevMillisChase = currentMillis;

    strip.clear();
    for (int c = chaseStep; c < strip.numPixels(); c += 3) {
      int hue = chaseHue + c * 65536L / strip.numPixels();
      uint32_t color = strip.gamma32(strip.ColorHSV(hue));
      strip.setPixelColor(c, color);
    }
    strip.show();

    chaseStep++;
    if (chaseStep >= 3) {
      chaseStep = 0;
      chaseHue += 65536 / 90;
    }
  }
}


bool rainbowActive = false;
unsigned long prevMillisRainbow = 0;
int rainbowFirstPixelHue = 0;
int rainbowWait = 10;

void startRainbow(int wait) {
  rainbowFirstPixelHue = 0;
  rainbowWait = wait;
  rainbowActive = true;
}

void updateRainbow() {
  if (!rainbowActive || !rgbEnabled) return;

  unsigned long currentMillis = millis();
  if (currentMillis - prevMillisRainbow >= (unsigned long)rainbowWait) {
    prevMillisRainbow = currentMillis;

    for (int i = 0; i < strip.numPixels(); i++) {
      int pixelHue = rainbowFirstPixelHue + (i * 65536L / strip.numPixels());
      strip.setPixelColor(i, strip.gamma32(strip.ColorHSV(pixelHue)));
    }
    strip.show();

    rainbowFirstPixelHue += 256;
    if (rainbowFirstPixelHue >= 5 * 65536) {
      rainbowFirstPixelHue = 0; // ponovno od početka
    }
  }
}

void theaterChaseRainbow(int wait) {
  if (!rgbEnabled) return;
  int firstPixelHue = 0;
  for (int a = 0; a < 30; a++) {
    for (int b = 0; b < 3; b++) {
      strip.clear();
      for (int c = b; c < strip.numPixels(); c += 3) {
        int hue = firstPixelHue + c * 65536L / strip.numPixels();
        uint32_t color = strip.gamma32(strip.ColorHSV(hue));
        strip.setPixelColor(c, color);
      }
      strip.show();
      delay(wait);
      firstPixelHue += 65536 / 90;
    }
  }
}



void setSolidColor(uint32_t color) { // boja u formatu NeoPixela
  if (!rgbEnabled) return;
  for (int i = 0; i < strip.numPixels(); i++) {
    strip.setPixelColor(i, color);
  }
  strip.show();
}

//strip je instanca klase Adafruit pretvara tri odvojena broja u jednu vrijednost koju NeoPixel razumi
uint32_t scaleColor(uint32_t color, uint8_t brightness) {
  uint8_t r = (color >> 16) & 0xFF; //svaka rgb komponenta se izražava od 0-255, osiguranje da gornji bitovi ne budu nenula maska 0xFF uzima zadnjih 8 bita
  uint8_t g = (color >> 8) & 0xFF;
  uint8_t b =  color & 0xFF;

  //skaliranje boja prema zadanoj svjetlini, privremeno pretvaramo iz 8-bitnog u 16-bitni jer 8-bitni ne bi mogao pohraniti boju i jacinu svjetlosti
  r = (uint16_t)r * brightness / 255;
  g = (uint16_t)g * brightness / 255;
  b = (uint16_t)b * brightness / 255;

  return strip.Color(r, g, b);
}

void setSolidColorWithBrightness(uint32_t color, uint8_t brightness) {
  strip.clear();
  uint32_t scaled = scaleColor(color, brightness);
  for (int i = 0; i < strip.numPixels(); i++) {
    strip.setPixelColor(i, scaled);
  }
  strip.show();
}

int getBrightnessFromReq(String req) {
  int bPos = req.indexOf("b="); // pozicija stringa u URL-u
  if (bPos == -1) return 255; // 255 je puni odsjaj
  String bs = req.substring(bPos + 2);
  int amp = bs.indexOf('&');
  if (amp != -1) bs = bs.substring(0, amp);
  int val = bs.toInt();
  if (val < 0) val = 0;
  if (val > 255) val = 255;
  return val;
}

// --- DISKO ---
bool discoActive = false;
unsigned long prevMillisDisco = 0;
int discoWait = 200;  // brzina mijenjanja boja
int discoColorIndex = 0; // indeks trenutne boje u nizu

uint32_t discoColors[] = {
  strip.Color(255, 0, 0),     // crvena
  strip.Color(0, 255, 0),     // zelena
  strip.Color(0, 0, 255),     // plava
  strip.Color(255, 255, 0),   // žuta
  strip.Color(0, 255, 255),   // cyan
  strip.Color(255, 0, 255),   // magenta
  strip.Color(255, 255, 255)  // bijela
};

int discoColorsCount = sizeof(discoColors) / sizeof(discoColors[0]);

void startDisco(int wait) {
  discoWait = wait;
  discoColorIndex = 0;
  discoActive = true;
}

//millis vraća broj milisekundi prošle od pokretanja mikrokontrolera, long jer broj sekundi može biti jako velik
void updateDisco() {
  if (!discoActive || !rgbEnabled) return;

  unsigned long currentMillis = millis();
  if (currentMillis - prevMillisDisco >= (unsigned long)discoWait) {
    prevMillisDisco = currentMillis;

    // postavit strip u jednu boju
    strip.fill(discoColors[discoColorIndex]);
    strip.show();

    discoColorIndex++;
    if (discoColorIndex >= discoColorsCount) {
      discoColorIndex = 0;  // ispočetka
    }
  }
}


// ---------------------  FUNKCIONALNOST RGB ------------------------

void rgbModule() {
  rgbEnabled = true;
  if (!rgbEnabled) return;
  //colorWipe(strip.Color(255, 0, 0), 50);
  //colorWipe(strip.Color(0, 255, 0), 50);
  //colorWipe(strip.Color(0, 0, 255), 50);
  // theaterChase(strip.Color(127, 127, 127), 50);
  // theaterChase(strip.Color(127, 0, 0), 50);
  // theaterChase(strip.Color(0, 0, 127), 50);
  startRainbow(10);
  startTheaterChaseRainbow(10);
}





//  -------------- OTKLJUCAVANJE I ZAKLJUCAVANJE VRATA -------------------

void doorUnlockServo() {
  for (int pos = 0; pos <= 180; pos++) {
    myservo2.write(pos);
    delay(15);
  }
}

void doorLockServo() {
  for (int pos = 180; pos >= 0; pos--) {
    myservo2.write(pos);
    delay(15);
  }
}

// ---------------------  SENZOR PLINA ------------------------

void gasSensor() {
  if (millis() < 30000) return;
  boolean gasVal = digitalRead(gasPin);
  Serial.print("Vrijednost senzora plina: ");
  Serial.println(gasVal);
  if (gasVal == 0) 
    beep(buzPin, 2000, 300);
}

// ---------------------  SENZOR VLAGE  ------------------------

void steamSensor() {
  int water_val = analogRead(waterPin);  //vrijednost od 0-4095
  Serial.print("Vrijednost senzora vlage: ");
  Serial.println(water_val);
  delay(200);
  if (water_val > 1500) {
    Serial.println("Voda detektirana! Zatvaram prozor.");
    myservo.write(0);
    delay(200);
  }
}

// ---------------------  SENZOR PRISUTNOSTI  ------------------------

void pyroelectricSensor() {
  boolean val = digitalRead(pyroelectric);  //digitalread čita 0 ili 1
  Serial.print("PIR = ");
  Serial.println(val);
  digitalWrite(led_y, val ? HIGH : LOW);
}


// ---------------------  SENZOR TEMPERATURE I VLAGE  ------------------------

// SIMBOL STUPNJA 
byte degreeSymbol[8] = {
  0b00110, 
  0b01001, 
  0b00110, 
  0b00000,
  0b00000,
  0b00000,
  0b00000,
  0b00000
};

unsigned long previousDHTMillis = 0;
const unsigned long dhtInterval = 2000; // 2 sekunde

void dhtSensor() {
  unsigned long currentMillis = millis();

  if (currentMillis - previousDHTMillis >= dhtInterval) {
    previousDHTMillis = currentMillis;

    float h = dht.readHumidity();
    float t = dht.readTemperature();

    if (isnan(h) || isnan(t)) {
      Serial.println("Failed to read from DHT sensor!");
      mylcd.clear();
      mylcd.setCursor(0, 0);
      mylcd.print("Sensor error");
    } 
    else 
    {
      Serial.printf("Humidity: %.1f%%  Temp: %.1f°C\n", h, t);
      mylcd.clear();
      mylcd.setCursor(0, 0);
      mylcd.printf("T = %.1f", t);
      mylcd.write(byte(0)); // simbol stupnja, ne koristimo mylcd.printf jer ovo nije tekstualni niz već grafički opis znaka
      mylcd.printf("C");
      mylcd.setCursor(0, 1);
      mylcd.printf("H = %.1f %%", h);
    }
    // provjera ako je temperatura veca od 30 stupnjeva
    if(t >= 30.0){
      digitalWrite(fanPin1, LOW);
      analogWrite(fanPin2, 100);
      fanOn = true;
    }
    else if(fanOn==true && t < 30.0)
    {
      digitalWrite(fanPin1, LOW);
      analogWrite(fanPin2, 0);
      fanOn = false;
    }

  }

}



// --------------------------  RFID PN532 ------------------------------


void checkRFID() 
{
  uint8_t uid[7] = {0}; //buffer od 7bajtova(ovisno o MIFARE) i inicijalizira ga nulama
  uint8_t uidLength;

  //metoda biblioteke nfc
  bool success = nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLength, 50); // timeout 50ms
  if (success) {
    String scannedID = "";
    for (uint8_t i = 0; i < uidLength; i++) {
      if (uid[i] < 0x10) scannedID += "0";
      scannedID += String(uid[i], HEX);
    }
    scannedID.toUpperCase();

    Serial.print("ID KARTICE: ");
    Serial.println(scannedID);

    if (scannedID == allowedCardID) {
      Serial.println("Pristup dozvoljen. Otvaram vrata...");
      doorUnlockServo();
    } else {
      Serial.println("Pristup odbijen.");
      mylcd.clear();
      mylcd.setCursor(1,0);
      mylcd.print("Pristup odbijen");
      delay(2000); // pricekaj 2 sekunde da se ispise
    }
  }
}


// MELODIJA

void svirajTon(int frekvencija, int trajanje) {
  tone(buzPin, frekvencija);
  delay(trajanje);
  noTone(buzPin);
  delay(50); 
}

void svirajMelodiju() {
  // Oda radosti
  int tempo = 300;
  svirajTon(262, tempo); // C4
  svirajTon(262, tempo);
  svirajTon(294, tempo); // D
  svirajTon(330, tempo); // E
  svirajTon(330, tempo);
  svirajTon(294, tempo);
  svirajTon(262, tempo);
  svirajTon(247, tempo); // B
  svirajTon(220, tempo); // A
  svirajTon(220, tempo);
  svirajTon(247, tempo);
  svirajTon(262, tempo);
  svirajTon(262, tempo);
  svirajTon(247, tempo);
  svirajTon(247, tempo);
}

// SETUP FUNKCIJA KOJA SE IZVRŠAVA SAMO JEDNOM

void setup() {
  pinMode(waterPin, INPUT);
  pinMode(gasPin, INPUT);
  pinMode(pyroelectric, INPUT);
  pinMode(buzPin, OUTPUT);
  pinMode(fanPin1, OUTPUT);
  pinMode(fanPin2, OUTPUT);
  pinMode(led_y, OUTPUT);

  strip.begin();  // inicijalizira traku
  strip.show();   
  strip.setBrightness(50);

  Wire.begin(32, 33); // I2C pinovi
  Serial.begin(9600);
  mylcd.createChar(0, degreeSymbol); // stvara vlastiti simbol na LCD na prvom mjestu
  mylcd.init();
  mylcd.backlight();
  dht.begin();

  WiFi.begin(ssid, password);   // spajanje na wi-fi
  while (WiFi.status() != WL_CONNECTED) {  // WL-statusna konstanta
    delay(500);
    Serial.print(".");
  }

  //4 hardverska timera za PWM uređaje
  ESP32PWM::allocateTimer(0);
  ESP32PWM::allocateTimer(1);
  ESP32PWM::allocateTimer(2);
  ESP32PWM::allocateTimer(3);

  myservo.setPeriodHertz(50);  // standardni period za servo motor
  myservo.attach(servoPin, 1000, 2000); // pin i maksimalni puls

  myservo2.setPeriodHertz(50);
  myservo2.attach(servoPin2, 1000, 2000);

  // pn532
  myWire2.begin(27,16); //druga I2C sabirnica
  nfc.begin();
  uint32_t versiondata = nfc.getFirmwareVersion(); //je li RFID I NFC povezan
  if (!versiondata) {
    Serial.println("PN532 not found via I2C. ");
    while (1); // zaustavi se
  }

  nfc.SAMConfig(); // omogući čitanje za kartice
  Serial.println("Ready to read NFC card UID...");

  Serial.println();
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());

  server.begin(); // starta HTTP server na ESP32
  MDNS.addService("http", "tcp", 80); // Multicast DNS, pronalaženje ESP32 po imenu
  mylcd.setCursor(0, 0);
  mylcd.print("ip:");
  mylcd.setCursor(0, 1);
  mylcd.print(WiFi.localIP());
}

void loop() {

  gasSensor();
  steamSensor();
  pyroelectricSensor();
  dhtSensor();
  updateColorWipe();
  updateRainbow();
  updateTheaterChaseRainbow();
  updateDisco();
  checkRFID();

  WiFiClient client = server.available();  //postoji li klijent koji je posla zahtjev preglednik
  if (!client) {
    delay(100);
    return;
  }

  while (client.connected() && !client.available()) {
    delay(1);
  }

  String req = client.readStringUntil('\r');
  int addr_start = req.indexOf(' ');
  int addr_end = req.indexOf(' ', addr_start + 1);
  if (addr_start == -1 || addr_end == -1) return;

  req = req.substring(addr_start + 1, addr_end);
  Serial.println("Primljen zahtjev: " + req);
  String s;

  if (req == "/") 
  {
    IPAddress ip = WiFi.localIP();
    s = "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n";
    s += "<!DOCTYPE html><html><head><title>ESP32 Kontrola</title>";
    s += "<meta name='viewport' content='width=device-width, initial-scale=1'>";
    s += "<style>";
    s += "body { font-family: Arial, sans-serif; background: #d0ebff; color: #222; padding: 20px; text-align: center; }";
    s += "h1 { color: #0077cc; font-size: 36px; margin-bottom: 10px; }";
    s += "h2 { color: #005999; font-size: 28px; margin-top: 30px; }";
    s += ".section { margin: 20px auto; padding: 20px; border-radius: 12px; background: #ffffff; box-shadow: 0 4px 10px rgba(0,0,0,0.1); width: 80%; max-width: 600px; }";
    s += "button { background: #0077cc; border: none; color: white; padding: 14px 28px; margin: 10px; font-size: 16px; border-radius: 8px; cursor: pointer; transition: background 0.3s; }";
    s += "button:hover { background: #005999; }";
    s += "</style></head><body>";

    s += "<h1>Moja Pamenta Kuca</h1>";
    s += "<p><strong>IP adresa:</strong> " + ip.toString() + "</p>";

    s += "<div class='section'><h2>Ventilator</h2>";
    //s += "<button onclick=\"location.href='/fan/on'\">Ukljuci</button>";
    s += "<button onclick=\"location.href='/fan/low'\">Niska brzina</button>";
    s += "<button onclick=\"location.href='/fan/medium'\">Srednja brzina</button>";
    s += "<button onclick=\"location.href='/fan/high'\">Visoka brzina</button>";
    s += "<button onclick=\"location.href='/fan/off'\">Iskljuci</button></div>";

    s += "<div class='section'><h2>Prozor</h2>";
    s += "<button onclick=\"location.href='/window/open'\">Otvori</button>";
    s += "<button onclick=\"location.href='/window/half_open'\">Djelomicno otvori</button>";
    s += "<button onclick=\"location.href='/window/close'\">Zatvori</button></div>";

    s += "<div class='section'><h2>RGB Svjetla</h2>";
    s += "<button onclick=\"location.href='/rgb/on'\">Ukljuci</button>";
    s += "<button onclick=\"location.href='/rgb/off'\">Iskljuci</button><br>";
    s += "<button onclick=\"location.href='/rgb/red'\" style='background:#cc0000;'>Crvena</button>";
    s += "<button onclick=\"location.href='/rgb/green'\" style='background:#00aa00;'>Zelena</button>";
    s += "<button onclick=\"location.href='/rgb/blue'\" style='background:#0033cc;'>Plava</button>";
    s += "<button onclick=\"location.href='/rgb/white'\" style='background:#777;'>Bijela</button>";
    s += "<button onclick=\"location.href='/rgb/yellow'\" style='background:#ffff33; color:#000;'>Zuta</button>";
    s += "<button onclick=\"location.href='/rgb/purple'\" style='background:#cc66ff;'>Ljubicasta</button></div>";


    s += "<div class='section'><h2>Vrata</h2>";
    s += "<button onclick=\"location.href='/door/unlock'\">Otkljucaj</button>";
    s += "<button onclick=\"location.href='/door/lock'\">Zakljucaj</button></div>";

    s += "</body></html>";
    client.print(s);
    return;
  }
  if (req == "/fan/off") {
    digitalWrite(fanPin1, LOW);
    analogWrite(fanPin2, 0);
    client.println("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n");
    client.println("<!DOCTYPE html><html><head><meta charset='UTF-8'>");
    client.println("<style>body{background:#d0ebff;font-family:Arial;text-align:center;padding:40px;}");
    client.println("a{display:inline-block;margin-top:20px;padding:10px 20px;background:#0077cc;color:#fff;text-decoration:none;border-radius:6px;}</style>");
    client.println("</head><body>");
    client.println("<h2>Ventilator iskljucen</h2>");
    client.println("<a href='/'>Nazad</a>");
    client.println("</body></html>");
  } 
  else if (req == "/fan/low") {
    digitalWrite(fanPin1, LOW);
    analogWrite(fanPin2, 100);  // niska brzina 
    client.println("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n");
    client.println("<!DOCTYPE html><html><head><meta charset='UTF-8'>");
    client.println("<style>body{background:#d0ebff;font-family:Arial;text-align:center;padding:40px;}");
    client.println("a{display:inline-block;margin-top:20px;padding:10px 20px;background:#0077cc;color:#fff;text-decoration:none;border-radius:6px;}</style>");
    client.println("</head><body>");
    client.println("<h2>Ventilator na prvoj brzini</h2>");
    client.println("<a href='/'>Nazad</a>");
    client.println("</body></html>");
  }

  else if (req == "/fan/medium") {
    digitalWrite(fanPin1, LOW);
    analogWrite(fanPin2, 150);  // srednja brzina
    client.println("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n");
    client.println("<!DOCTYPE html><html><head><meta charset='UTF-8'>");
    client.println("<style>body{background:#d0ebff;font-family:Arial;text-align:center;padding:40px;}");
    client.println("a{display:inline-block;margin-top:20px;padding:10px 20px;background:#0077cc;color:#fff;text-decoration:none;border-radius:6px;}</style>");
    client.println("</head><body>");
    client.println("<h2>Ventilator na drugoj brzini</h2>");
    client.println("<a href='/'>Nazad</a>");
    client.println("</body></html>");
  }

  else if (req == "/fan/high") {
    digitalWrite(fanPin1, LOW);
    analogWrite(fanPin2, 200);  // visoka brzina
    client.println("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n");
    client.println("<!DOCTYPE html><html><head><meta charset='UTF-8'>");
    client.println("<style>body{background:#d0ebff;font-family:Arial;text-align:center;padding:40px;}");
    client.println("a{display:inline-block;margin-top:20px;padding:10px 20px;background:#0077cc;color:#fff;text-decoration:none;border-radius:6px;}</style>");
    client.println("</head><body>");
    client.println("<h2>Ventilator na trecoj brzini</h2>");
    client.println("<a href='/'>Nazad</a>");
    client.println("</body></html>");
  } 
  else if (req == "/window/open") {
    myservo.write(176);
    delay(200);
    client.println("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n");
    client.println("<!DOCTYPE html><html><head><meta charset='UTF-8'>");
    client.println("<style>body{background:#d0ebff;font-family:Arial;text-align:center;padding:40px;}");
    client.println("a{display:inline-block;margin-top:20px;padding:10px 20px;background:#0077cc;color:#fff;text-decoration:none;border-radius:6px;}</style>");
    client.println("</head><body>");
    client.println("<h2>Prozor otvoren</h2>");
    client.println("<a href='/'>Nazad</a>");
    client.println("</body></html>");
  } else if (req == "/window/half_open") {
    myservo.write(100);
    delay(200);
    client.println("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n");
    client.println("<!DOCTYPE html><html><head><meta charset='UTF-8'>");
    client.println("<style>body{background:#d0ebff;font-family:Arial;text-align:center;padding:40px;}");
    client.println("a{display:inline-block;margin-top:20px;padding:10px 20px;background:#0077cc;color:#fff;text-decoration:none;border-radius:6px;}</style>");
    client.println("</head><body>");
    client.println("<h2>Prozor djelomicno otvoren</h2>");
    client.println("<a href='/'>Nazad</a>");
    client.println("</body></html>");
  } else if (req == "/window/close") {
    myservo.write(0);
    delay(200);
    client.println("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n");
    client.println("<!DOCTYPE html><html><head><meta charset='UTF-8'>");
    client.println("<style>body{background:#d0ebff;font-family:Arial;text-align:center;padding:40px;}");
    client.println("a{display:inline-block;margin-top:20px;padding:10px 20px;background:#0077cc;color:#fff;text-decoration:none;border-radius:6px;}</style>");
    client.println("</head><body>");
    client.println("<h2>Prozor zatvoren</h2>");
    client.println("<a href='/'>Nazad</a>");
    client.println("</body></html>");
  } else if (req == "/rgb/on") {
    rgbEnabled = true;
    discoActive = true;
    startDisco(200);
    client.println("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n");
    client.println("<!DOCTYPE html><html><head><meta charset='UTF-8'>");
    client.println("<style>body{background:#d0ebff;font-family:Arial;text-align:center;padding:40px;}");
    client.println("a{display:inline-block;margin-top:20px;padding:10px 20px;background:#0077cc;color:#fff;text-decoration:none;border-radius:6px;}</style>");
    client.println("</head><body>");
    client.println("<h2>RGB ukljucen</h2>");
    client.println("<a href='/'>Nazad</a>");
    client.println("</body></html>");

  } else if (req == "/rgb/off") {
    rgbEnabled = false;
    discoActive = false;
    strip.clear();
    strip.show();
    client.println("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n");
    client.println("<!DOCTYPE html><html><head><meta charset='UTF-8'>");
    client.println("<style>body{background:#d0ebff;font-family:Arial;text-align:center;padding:40px;}");
    client.println("a{display:inline-block;margin-top:20px;padding:10px 20px;background:#0077cc;color:#fff;text-decoration:none;border-radius:6px;}</style>");
    client.println("</head><body>");
    client.println("<h2>RGB iskljucen</h2>");
    client.println("<a href='/'>Nazad</a>");
    client.println("</body></html>");
  } 
    else if (req.startsWith("/rgb/red")) {
    rgbEnabled = true;
    discoActive = false;
    int brightness = getBrightnessFromReq(req);
    setSolidColorWithBrightness(strip.Color(255, 0, 0), brightness);

    client.println("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n");
    client.println("<!DOCTYPE html><html><head><meta charset='UTF-8'>");
    client.println("<style>");
    client.println("body{background:#ffdede;font-family:Arial;text-align:center;padding:40px;}");
    client.println("a,button{display:inline-block;margin-top:20px;padding:10px 20px;background:#cc0000;color:#fff;text-decoration:none;border-radius:6px;}");
    client.println("input[type=range]{width:80%;}");
    client.println("</style></head><body>");
    client.println("<h2>Crvena boja ukljucena</h2>");
    client.println("<input type='range' min='0' max='255' value='" + String(brightness) + "' id='dim'>");
    client.println("<p>Brightness: <span id='bval'>" + String(brightness) + "</span></p>"); 
    client.println("<a href='/'>Nazad</a>");
    client.println("<script>");
    client.println("let slider=document.getElementById('dim');");
    client.println("let bval=document.getElementById('bval');"); //dohvaca element u kojem se prikazuje trenutna vrijednost svjetline
    client.println("slider.oninput=()=>{");
    client.println(" bval.innerText=slider.value;"); // ažurira prikaz trenutne svjetline na stranici
    client.println(" fetch(`/rgb/red?b=${slider.value}`);");
    client.println("};");
    client.println("</script>");
    client.println("</body></html>");
  
  } 
  else if (req.startsWith("/rgb/green")) 
  {
    rgbEnabled = true;
    discoActive = false;
    int brightness = getBrightnessFromReq(req);
    setSolidColorWithBrightness(strip.Color(0, 255, 0), brightness);

    client.println("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n");
    client.println("<!DOCTYPE html><html><head><meta charset='UTF-8'>");
    client.println("<style>");
    client.println("body{background:#deffde;font-family:Arial;text-align:center;padding:40px;}");
    client.println("a,button{display:inline-block;margin-top:20px;padding:10px 20px;background:#00aa00;color:#fff;text-decoration:none;border-radius:6px;}");
    client.println("input[type=range]{width:80%;}");
    client.println("</style></head><body>");
    client.println("<h2>Zelena boja ukljucena</h2>");
    client.println("<input type='range' min='0' max='255' value='" + String(brightness) + "' id='dim'>");
    client.println("<p>Brightness: <span id='bval'>" + String(brightness) + "</span></p>");
    client.println("<a href='/'>Nazad</a>");
    client.println("<script>");
    client.println("let slider=document.getElementById('dim');");
    client.println("let bval=document.getElementById('bval');");
    client.println("slider.oninput=()=>{ bval.innerText=slider.value; fetch(`/rgb/green?b=${slider.value}`); };");
    client.println("</script>");
    client.println("</body></html>");
  } 
  else if (req.startsWith("/rgb/blue")) 
  {
    rgbEnabled = true;
    discoActive = false;
    int brightness = getBrightnessFromReq(req);
    setSolidColorWithBrightness(strip.Color(0, 0, 255), brightness);

    client.println("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n");
    client.println("<!DOCTYPE html><html><head><meta charset='UTF-8'>");
    client.println("<style>");
    client.println("body{background:#d0e0ff;font-family:Arial;text-align:center;padding:40px;}");
    client.println("a,button{display:inline-block;margin-top:20px;padding:10px 20px;background:#0033cc;color:#fff;text-decoration:none;border-radius:6px;}");
    client.println("input[type=range]{width:80%;}");
    client.println("</style></head><body>");
    client.println("<h2>Plava boja ukljucena</h2>");
    client.println("<input type='range' min='0' max='255' value='" + String(brightness) + "' id='dim'>");
    client.println("<p>Brightness: <span id='bval'>" + String(brightness) + "</span></p>");
    client.println("<a href='/'>Nazad</a>");
    client.println("<script>");
    client.println("let slider=document.getElementById('dim');");
    client.println("let bval=document.getElementById('bval');");
    client.println("slider.oninput=()=>{ bval.innerText=slider.value; fetch(`/rgb/blue?b=${slider.value}`); };");
    client.println("</script>");
    client.println("</body></html>");
  }
  else if (req.startsWith("/rgb/white")) 
  {
    rgbEnabled = true;
    discoActive = false;
    int brightness = getBrightnessFromReq(req);
    setSolidColorWithBrightness(strip.Color(255, 255, 255), brightness);

    client.println("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n");
    client.println("<!DOCTYPE html><html><head><meta charset='UTF-8'>");
    client.println("<style>");
    client.println("body{background:#ffffff;font-family:Arial;text-align:center;padding:40px;}");
    client.println("a,button{display:inline-block;margin-top:20px;padding:10px 20px;background:#777777;color:#fff;text-decoration:none;border-radius:6px;}");
    client.println("input[type=range]{width:80%;}");
    client.println("</style></head><body>");
    client.println("<h2>Bijela boja ukljucena</h2>");
    client.println("<input type='range' min='0' max='255' value='" + String(brightness) + "' id='dim'>");
    client.println("<p>Brightness: <span id='bval'>" + String(brightness) + "</span></p>");
    client.println("<a href='/'>Nazad</a>");
    client.println("<script>");
    client.println("let slider=document.getElementById('dim');");
    client.println("let bval=document.getElementById('bval');");
    client.println("slider.oninput=()=>{ bval.innerText=slider.value; fetch(`/rgb/white?b=${slider.value}`); };");
    client.println("</script>");
    client.println("</body></html>");
  }

  else if (req.startsWith("/rgb/yellow")) 
  {
    rgbEnabled = true;
    discoActive = false;
    int brightness = getBrightnessFromReq(req);
    setSolidColorWithBrightness(strip.Color(255, 255, 0), brightness);

    client.println("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n");
    client.println("<!DOCTYPE html><html><head><meta charset='UTF-8'>");
    client.println("<style>");
    client.println("body{background:#ffff99;font-family:Arial;text-align:center;padding:40px;}");
    client.println("a,button{display:inline-block;margin-top:20px;padding:10px 20px;background:#aaaa00;color:#fff;text-decoration:none;border-radius:6px;}");
    client.println("input[type=range]{width:80%;}");
    client.println("</style></head><body>");
    client.println("<h2>Zuta boja ukljucena</h2>");
    client.println("<input type='range' min='0' max='255' value='" + String(brightness) + "' id='dim'>");
    client.println("<p>Brightness: <span id='bval'>" + String(brightness) + "</span></p>");
    client.println("<a href='/'>Nazad</a>");
    client.println("<script>");
    client.println("let slider=document.getElementById('dim');");
    client.println("let bval=document.getElementById('bval');");
    client.println("slider.oninput=()=>{ bval.innerText=slider.value; fetch(`/rgb/yellow?b=${slider.value}`); };");
    client.println("</script>");
    client.println("</body></html>");
  }
  else if (req.startsWith("/rgb/purple")) 
  {
    rgbEnabled = true;
    discoActive = false;
    int brightness = getBrightnessFromReq(req);
    setSolidColorWithBrightness(strip.Color(255, 0, 255), brightness);

    client.println("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n");
    client.println("<!DOCTYPE html><html><head><meta charset='UTF-8'>");
    client.println("<style>");
    client.println("body{background:#e6ccff;font-family:Arial;text-align:center;padding:40px;}");
    client.println("a,button{display:inline-block;margin-top:20px;padding:10px 20px;background:#770077;color:#fff;text-decoration:none;border-radius:6px;}");
    client.println("input[type=range]{width:80%;}");
    client.println("</style></head><body>");
    client.println("<h2>Ljubičasta boja ukljucena</h2>");
    client.println("<input type='range' min='0' max='255' value='" + String(brightness) + "' id='dim'>");
    client.println("<p>Brightness: <span id='bval'>" + String(brightness) + "</span></p>");
    client.println("<a href='/'>Nazad</a>");
    client.println("<script>");
    client.println("let slider=document.getElementById('dim');");
    client.println("let bval=document.getElementById('bval');");
    client.println("slider.oninput=()=>{ bval.innerText=slider.value; fetch(`/rgb/purple?b=${slider.value}`); };");
    client.println("</script>");
    client.println("</body></html>");
  }

  else if (req == "/door/unlock") 
  {
    doorUnlockServo();
    client.println("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n");
    client.println("<!DOCTYPE html><html><head><meta charset='UTF-8'>");
    client.println("<style>body{background:#d0ebff;font-family:Arial;text-align:center;padding:40px;}");
    client.println("a{display:inline-block;margin-top:20px;padding:10px 20px;background:#0077cc;color:#fff;text-decoration:none;border-radius:6px;}</style>");
    client.println("</head><body>");
    client.println("<h2>Vrata otkljucana</h2>");
    client.println("<a href='/'>Nazad</a>");
    client.println("</body></html>");
  } 
  else if (req == "/door/lock") {
    doorLockServo();
    client.println("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n");
    client.println("<!DOCTYPE html><html><head><meta charset='UTF-8'>");
    client.println("<style>body{background:#d0ebff;font-family:Arial;text-align:center;padding:40px;}");
    client.println("a{display:inline-block;margin-top:20px;padding:10px 20px;background:#0077cc;color:#fff;text-decoration:none;border-radius:6px;}</style>");
    client.println("</head><body>");
    client.println("<h2>Vrata zakljucana</h2>");
    client.println("<a href='/'>Nazad</a>");
    client.println("</body></html>");
  }
  client.stop();
}
