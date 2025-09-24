# ESP32 Electricity-Price-to-LED

![](./src/img/lamp.png)

Turn your ESP32 into a tiny electricity-price indicator.  
Every ~15 minutes it fetches the **current Nordics spot price** from `porssisahko.net`, prints it to Serial, and lights **4 NeoPixels**. The LEDs are **always on**; their **color** transitions **green → red** based on configurable thresholds.

---

## What it does

- Syncs time via NTP and sets timezone to **Europe/Helsinki** (DST-aware).
- Calls `https://api.porssisahko.net/v2/price.json?date=<UTC ISO time>` to get the **price at “now”**.
- Prints: `[YYYY-MM-DD HH:MM Helsinki] Current price: <x.xx> c/kWh`.
- Sets the color of all 4 NeoPixels:
  - ≤ `PRICE_GREEN_C` → **pure green**
  - ≥ `PRICE_RED_C` → **pure red**
  - In between → smooth gradient.
- **Error handling:** if Wi-Fi/HTTP/JSON fails, all LEDs turn **blue**.
- Schedules the next fetch exactly at the **next quarter-hour boundary**.

---

## Hardware

- **ESP32 Dev Module** (any common board using the Arduino core).
- **4× NeoPixel** (WS2812B/compatible) strip or ring.
- **Power:** 5 V for the LEDs (ESP32 can stay on USB).  
  _Important:_ **common GND** between LED 5 V supply and ESP32.
- **Data line:** from ESP32 **GPIO 16** (default) → NeoPixel **DIN**.
- Recommended: **330 Ω** series resistor on data; **≥470 µF** capacitor across 5 V and GND near the strip.

**Pin summary**

- Data: GPIO **16** (configurable)
- GND: ESP32 GND ↔ LED GND ↔ PSU GND
- +5 V: PSU 5 V ↔ LED +5 V

---

## Software prerequisites

- **Arduino IDE** (2.x recommended).
- **ESP32 Arduino core** by Espressif:
  1. IDE → _File_ → _Preferences_ → “Additional Boards Manager URLs” add  
     `https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json`
  2. _Tools_ → _Board_ → _Boards Manager…_ → search **esp32** → Install.
- **Libraries** (IDE → _Tools_ → _Manage Libraries…_):
  - **Adafruit NeoPixel**
  - **ArduinoJson** (v6+)

---

## Configure the sketch

Open your `.ino` sketch and edit these constants:

```cpp
// Wi-Fi
const char* ssid     = "YOUR_WIFI";
const char* password = "YOUR_PASS";

// NeoPixels
#define NEOPIXEL_PIN     16      // change if your data pin differs
#define N_PIXELS         4
#define NEOPIXEL_BRIGHT  40     // 0..255

// Thresholds (c/kWh)
const float PRICE_GREEN_C = 0.0f;   // at/below => pure green
const float PRICE_RED_C   = 16.0f;  // at/above => pure red
```

## Assembly

1. **3D-print the housing**  
   Print the provided [parts](./stl/housing.zip), or your own design sized for an ESP32 dev module and a 4-LED strip.  
   ![3D-printed parts](./src/img/3D-printed-parts.jpg)

2. **Laser-cut the acrylic plate**  
   Open [`acrylic_plate.svg`](./svg/acrylic_plate.svg), adjust the engraving if needed, and cut from **3 mm clear acrylic**.  
   ![Laser-cut acrylic plate](./src/img/acrylic.jpg)

3. **Prepare the NeoPixels (4 LEDs)**  
   Cut a 4-LED segment. Solder **female jumper wires** to **5V**, **DIN**, and **GND** pads on the **input** side (follow the arrow).  
   ![Four NeoPixels with jumpers](./src/img/neopixels.jpg)

4. **Install the LED strip**  
   Slide the 4-LED segment into the slot at the top of the housing. Ensure the **DIN end** is closest to where the ESP32 will sit.  
   ![LED strip slot in the top housing](./src/img/led-strip-slot.png)

5. **Mount the ESP32**  
   Connect a USB cable to the ESP32 for power/flashing, place the board in the bottom housing, and secure it with the printed clip.

6. **Wire the LEDs to the ESP32**

   - **GND** → ESP32 **GND**
   - **DIN** → ESP32 **GPIO 16**
   - **+5 V** → ESP32 **5 V** (or external 5 V supply; keep grounds common)
     > If your file is named differently, ensure the README link matches (e.g., fix `wiering.jpg` → `wiring.jpg`).  
     > ![Wiring](./src/img/wiering.jpg)

7. **Close the base & insert the acrylic**  
   Close the lamp base, then slide the engraved acrylic plate into the slot.  
   ![Final assembly](./src/img/assembly.jpg)

---

### Quick test before closing up

1. Plug in the ESP32 via USB.
2. Flash the firmware.
3. You should see all 4 LEDs **lit** (green↔red based on current price). If they’re **blue**, the device is offline/error.
4. If colors are odd or flicker: check **GND**, add the **330 Ω** series resistor on **DIN**, and ensure the **DIN** end of the strip faces the ESP32.

---
