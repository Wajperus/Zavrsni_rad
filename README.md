# IoT Pametna Kuca (ESP32 Smart Home)

Ovaj projekt predstavlja cjelovito rjesenje za automatizaciju doma razvijeno u sklopu zavrsnog rada na **Sveucilistu u Splitu, Sveucilisnom odjelu za strucne studije**. Sustav se temelji na **ESP32** mikrokontroleru i omogucuje inteligentno upravljanje kucanskim funkcijama putem Wi-Fi mreze.

## Kljucne funkcionalnosti

Sustav integrira vise podsustava kojima se upravlja putem **web aplikacije** (HTTP protokol):

* **Kontrola klime:** Pracenje temperature i vlage (DHT22) s automatskom regulacijom ventilacije (DC motor).
* **Sigurnost i pristup:** Kontrola ulaza putem RFID citaca (PN532) s autorizacijom kartica/privjesaka.
* **Detekcija plina:** MQ-2 senzor detektira zapaljive plinove i dim te aktivira zvucni alarm (pasivna zujalica).
* **Pametna rasvjeta:** Daljinsko upravljanje i automatsko paljenje svjetla pri detekciji pokreta (PIR senzor KS0052).
* **Automatizacija otvora:** Automatsko zatvaranje prozora u slucaju kise (senzor pare SEN0121) te upravljanje vratima/prozorima putem servo motora (SG90).
* **Lokalni prikaz:** Prikaz podataka u realnom vremenu na I2C LCD zaslonu 16x2.

## Koristene tehnologije i komponente

* **Mikrokontroler:** ESP32 (Wi-Fi & Bluetooth)
* **Senzori:** DHT22, MQ-2, PN532 (RFID), SEN0121 (Steam), KS0052 (PIR)
* **Izvrsni uredaji:** SG90 Servo motori, 130 DC motor, Pasivna zujalica, LED diode
* **Softver:** Arduino IDE (C++), HTML/CSS/JS (Web sucelje)

## Struktura repozitorija

* `/src` - Izvorni kod za ESP32 (Arduino skice)
* `/web` - Datoteke web sucelja (HTML, CSS, JavaScript)
* `/docs` - Tehnicka dokumentacija, sheme spajanja i slike projekta

## Instalacija i pokretanje

1. **Hardver:** Povežite komponente prema shemi u `/docs` mapi.
2. **Konfiguracija:** U datoteci koda postavite svoje Wi-Fi podatke (SSID i PASSWORD).
3. **Upload:** Pomocu Arduino IDE-a ucitajte kod na ESP32 plocicu.
4. **Pristup:** Otvorite serijski monitor, kopirajte dobivenu IP adresu i zalijepite je u svoj web preglednik.

---

**Autor:** Josip Lovric  
**Mentor:** v. pred. Lada Sartori  
**Komentor:** pred. Ante Vlah  
**Institucija:** Sveuciliste u Splitu, Sveucilisni odjel za strucne studije (2025.)
