# kaia — component and model sources

## Owned inventory

Reported by the owner. Exact models and revisions are unverified; start with photos of both sides of the board and display, including markings and pin labels.

| Reported item | What to check |
|---|---|
| “Elagoo ESP-32 board with Wifi and bluetooth” | ELEGOO ESP-32 DevKit V1: ESP32-WROOM-32 module, CP2102 USB serial, 30-pin layout. Wi-Fi, NTP, OLED, buttons and Wyoming speech to text verified on the board. |
| USB cable with data and power | Confirm it fits the board and supports serial data. |
| “Inlane 1.3" OLED Graphic Display” | The brief says “Inland.” Works on the board as a 128×64 SH1106 over software SPI (U8g2). Kept as a bench spare. |
| 2.42-inch 128×64 OLED, SSD1309, 7-pin SPI | Owned — in use on the bench prototype (user-reported). Replaces the 1.3-inch Inland panel; see the display section below. |
| 2 magnetic 1W 8Ohm 15x24mm speakers | Owned (user-reported). Use one; keep one spare. 1 W rating reported; confirm the continuous power rating from the part marking and datasheet. |
| [Adafruit #3421](https://www.adafruit.com/product/3421) SPH0645LM4H I²S microphone | Owned — **user-reported purchase** (Dec 2026), working on the bench prototype. Header order `3V GND BCLK LRCLK DOUT SEL` **Sourced** from the Adafruit guide, not measured on the physical board; `3V` is 3.3 V only (1.6–3.6 V). See the microphone pin section. |
| [Adafruit #3006](https://www.adafruit.com/product/3006) MAX98357A I²S amplifier breakout | Owned — **user-reported purchase** (Dec 2026), working on the bench prototype. Header order `LRC BCLK DIN GAIN SD GND Vin` plus SPK+/SPK− screw terminal **Sourced** from the Adafruit guide; not measured on the board. Adafruit lists 19.4 × 17.8 × 3.0 mm (with pre-soldered terminal block); the `Adafruit_3006_MAX98357A` footprint envelope is **Assumed** — remeasure. **Open risk:** 1.8 W into 8 Ω at 5 V is above the reported 1 W speaker rating; see the amp pin section. |
| [Adafruit #805](https://www.adafruit.com/product/805) SPDT slide switch | Owned — **user-reported purchase** (Dec 2026), working on the bench prototype. Three pins at 0.1-inch spacing; the middle pin (common) connects to either outer pin depending on slider position (**Sourced**, Adafruit product page). Used for the Talk lock on GPIO33; physical fit and travel not yet checked. |
| 4 button switches | uxcell/sourcing map right-angle momentary tactile push button, 6×6×5 mm body, 3 mm button, 4-pin THT on a 6.5 × 4.5 mm pin grid, built-in bracket, overall 10.5 × 7 × 7.5 mm (Amazon B008420Z9W / model a12011500ux0292, 20 pcs). Chosen over the earlier vertical B07GN1K4HG 6×6×7 mm part so Talk/Previous/Next can be PCB edge-mounted and pressed sideways. Check each is momentary NO and releases reliably. KiCad footprint is the project-local `kaia:SW_Tactile_RightAngle_6x6x5_4P`; pad grid is from the listing, body/actuator outline and button centre height are **Assumed** until calipers or the vendor drawing confirm them before fabrication. |
| One breadboard and male-to-male jumper wires only | Owned. Check header spacing and accessible rows; wires cannot plug directly onto male pins. |
| LEDs, resistors and other supplies | Owned. No specific use yet. |

## v0.1 — I²S microphone pins

**Sourced: [Adafruit #3421 microphone guide](https://learn.adafruit.com/adafruit-i2s-mems-microphone-breakout/overview).** The SPH0645 breakout power pin is `3V` (not VIN; 1.6–3.6 V, not 5 V tolerant). SEL low selects the left channel; the board has a pull-down.

**Wiring plan:** `3V` → ESP32 `3V3` (3.3 V only), `GND` → `GND`, `BCLK` → `D26`, `LRCLK` (WS) → `D25`, `DOUT` → `D27`, `SEL` → `GND` (left). See `design/wiring/bench.yml` (render with `bash scripts/wiring.sh bench`).

**Calculated / validation pending:** 16 kHz × 2 × 32-bit slots = 1.024 MHz BCLK, below Adafruit’s 2–4 MHz guidance. Reliable SPH0645 capture at this clock is unverified; check BCLK and confirm usable 16 kHz mono 16-bit PCM and signal levels on the board. Physical capture and levels remain unverified.

## v0.1 parts (user-reported)

Official product references only. All three are owned and in use on the bench prototype (user-reported). The electrical limits below still need qualified review.

| Part | Evidence and limits |
|---|---|
| [Adafruit #3421 — SPH0645LM4H](https://www.adafruit.com/product/3421) | Bench and final I²S microphone; see the pin plan and clock validation above. |
| [Adafruit #3006 — MAX98357A mono](https://www.adafruit.com/product/3006) | Rated 1.8 W into 8 Ω at 5 V and 10% distortion, above the reported 1 W speaker rating. Before connection, a qualified reviewer must verify a reliable output limit at the actual supply and gain, including full-scale input. Software volume alone is insufficient. |
| [Adafruit #805 — SPDT slide switch](https://www.adafruit.com/product/805) | Two positions, 0.1-inch pin spacing, three pins. Used for Talk lock on GPIO33; see the Next button and Talk-lock switch pin section. |

No models on file. Record revision, license and limitations under `models/<component>/` when adding assets. Label provisional envelopes separately from exact models.

## v0.1 — MAX98357A amp and speaker pins

**Sourced from the [Adafruit MAX98357 I2S amp guide](https://learn.adafruit.com/adafruit-max98357-i2s-class-d-mono-amp/pinouts), the [Adafruit #3006 product page](https://www.adafruit.com/product/3006) and the [MAX98357A/B datasheet Rev 16](https://www.analog.com/media/en/technical-documentation/data-sheets/MAX98357A-MAX98357B.pdf).**

- Header order (pins 1–7): `LRC`, `BCLK`, `DIN`, `GAIN`, `SD`, `GND`, `Vin`. The speaker connects to the separate SPK+ / SPK− screw terminal (bridge-tied; never ground either terminal).
- Pin plan: `LRC` → ESP32 `D25` (header pin 15), `BCLK` → ESP32 `D26` (pin 17), `DIN` → ESP32 `D13` (pin 25, the DAC data pin reserved in HARDWARE.md), `Vin` → ESP32 `VIN` (pin 29, 5 V from USB), `GND` → `GND`. `GAIN` and `SD` are left open: 9 dB gain, and the board's 1 MΩ pull-up from SD to Vin gives stereo-average output (L+R)/2 at 5 V (**Sourced**, Adafruit guide).
- **I²S sharing (Sourced — [ESP-IDF I²S guide](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/api-reference/peripherals/i2s.html)):** on ESP32, I²S0 TX and RX can run full-duplex and share BCLK and WS; both channels must use the same sample rate and total bits per frame and start/stop together. So the SPH0645 RX (D26 BCLK, D25 LRCLK, D27 DOUT) and MAX98357A TX (same D26/D25, D13 data out) share the two clock lines without a pin conflict. `firmware/kaia/i2s_bus.cpp` runs the shared full-duplex bus (16 kHz, 32-bit stereo slots, legacy driver).
- **Clock (Calculated; Sourced limit):** 16 kHz × 64 = **1.024 MHz BCLK**. MAX98357A requires BCLK at 32, 48 or 64× LRCLK in the range 0.2432–25.804 MHz (datasheet Rev 16), so 64× at 16 kHz is inside the amp's range. The SPH0645's 1.024 MHz clock is still below Adafruit's 2–4 MHz guidance and remains unvalidated on the board.
- **Channel level note:** with `SD` open the amp outputs (L+R)/2. Firmware should write the mono sample to both left and right output slots; sending only one slot halves the level (−6 dB). Confirm on the bench.
- **Open risk (review before powering):** the amp is rated 1.8 W into 8 Ω at 5 V (10% distortion; 1.4 W at 1% THD) and Adafruit recommends a supply rated ≥800 mA for full output, above the reported 1 W speaker rating; a qualified reviewer must confirm a safe output limit, gain and volume ceiling before connection. **Calculated** at 1 W: 1 W / 0.92 efficiency = 1.09 W → **217 mA at 5 V**; ESP32 Wi-Fi TX 240 mA + OLED max 52 mA at 3.3 V ≈ 193 mA at 5 V through the linear regulator, so **≈410 mA at 5 V** vs a 500 mA USB port — thin margin, keep amp leads short, and expect possible brownout on peaks. `Vin` draws from the ESP32 board's USB 5 V through the `VIN` pin; the v1.0 supply architecture stays a separate candidate (see `BATTERY.md`).

## v0.1 — Next button and Talk-lock switch pins

**Sourced from the [Espressif ESP32 datasheet](https://www.espressif.com.cn/sites/default/files/documentation/esp32_datasheet_en.pdf) (pin functions, strapping pins, internal pull-ups, RTC GPIOs) and the measured 30-pin map above.**

- **Next button → GPIO32** (D32, left column, header pin 11). Candidate confirmed: free (not used by mic, amp, OLED or Talk/Previous), not a strapping pin, supports internal pull-up (~45 kΩ typical, **Sourced**), and is RTC-capable for future v1.0 deep-sleep wake. Active **LOW** to GND.
- **Talk-lock switch → GPIO33** (D33, left column, header pin 13). Candidate confirmed: free, not a strapping pin, internal pull-up, RTC-capable. Adafruit #805 common (middle) pin → GND, one outer pin → GPIO33, other outer pin left open. **Locked = LOW** (switch closed to GND); **unlocked = HIGH** through the internal pull-up (open). Level input, not an edge.
- **Strapping/input-only check:** ESP32 strapping pins are GPIO0, 2, 5, 12 and 15 — none used by the plan; GPIO4 (OLED CS) is not a strapping pin. Input-only GPIO34–39 have no internal pull-ups and are avoided for buttons. GPIO32/33 are the optional 32 kHz crystal pins on ESP32-WROOM-32; this DevKit does not fit that crystal (**Assumed** — confirm no crystal on the board). No external resistors needed; add debounce for the Next button and treat the lock as a level.
- **Electrical/bench notes:** pull-up current when pressed is ≈73 µA per input at 3.3 V / 45 kΩ (**Calculated**). Long jumper leads can pick up noise; if the lock reads falsely, add a 10 kΩ external pull-up or 100 nF to GND — **Assumed**, check on the bench.
- **Pending:** the carrier PCB (`kaia.kicad_pcb`) and bench KiCad schematic have no Next/lock pads or routes; the carrier is not redrawn. Firmware already reads GPIO32 and GPIO33.

## Pin order verification (23 December 2026)

**Measured from photos, `design/IMG_2561.HEIC`** (front, USB-C at bottom): ESP32 DevKit V1 30-pin silkscreen, left column top→bottom `EN VP VN D34 D35 D32 D33 D25 D26 D27 D14 D12 D13 GND VIN` (pins 1,3,…,29); right column top→bottom `D23 D22 TX0 RX0 D21 D19 D18 D5 TX2 RX2 D4 D2 D15 GND 3V3` (pins 2,4,…,30). The earlier Inland 1.3-inch OLED back silkscreen was `GND VCC CLK MOSI RES DC CS` (pins 1–7), measured from the same photo. Both match `design/wiring/bench.yml`. The SPH0645 breakout order `3V GND BCLK LRCLK DOUT SEL` is **Sourced** from the Adafruit #3421 guide, not yet measured on the physical board. The KiCad project symbol library `design/schematic/kaia.kicad_sym` encodes these orders.

## Display selection (23 December 2026)

Chosen: a **2.42-inch 128×64 monochrome OLED with SSD1309 controller over 7-pin SPI** (e.g. LCDWiki MSP242X), replacing the 1.3-inch Inland SH1106 panel. It keeps the same 128×64 1-bit UI and U8g2 framebuffer (1 KiB) while increasing the active area from 29.42 × 14.7 mm to **55.01 × 27.49 mm**; firmware only changes the U8g2 constructor from SH1106 to SSD1309.

**Sourced — LCDWiki MSP242X size drawing and page** (`https://lcdwiki.com/2.42inch_SPI_OLED_Module_SKU:MSP242X`): PCB 72.0 × 43.0 mm; 4 × Ø3.0 mm mounting holes on a 68.0 × 39.0 mm grid, 2.0 mm from the edges; 7-pin 2.54 mm header along the **left edge** as viewed from the front, pin 1 at the top; header order `GND, VCC, SCL, SDA, RES, DC, CS`; active area 55.01 × 27.49 mm, 8.50 mm from the top and left PCB edges; panel 60.5 × 37.0 mm; total depth 12.39 mm including header. Supply VCC is 3.3 V on this design (the module also accepts 5 V); logic levels are 3.3 V. The header order, hole positions and left-edge orientation have not yet been measured on the received board — verify before committing the carrier.

## Module 2D outlines (provisional)

`design/schematic/kaia.pretty/` holds project footprints with component outlines (silk/fab) so the PCB shows module bodies, not just header pads: `ELEGOO_ESP32_DevKit_V1_30pin` (51.5 × 28.0 mm, 22.86 mm row spacing, USB overhang at bottom), `SSD1309_2.42in_OLED` (72.0 × 43.0 mm board, 7-pin header on the left edge, four Ø3.0 mm mounting holes on 68 × 39 mm grid, active area 55.01 × 27.49 mm; all from the LCDWiki MSP242X drawing), `Adafruit_3421_SPH0645` (16.7 × 12.7 mm), `Adafruit_3006_MAX98357A` (≈17.8 × 13.5 mm, with pads 8/9 for SPK+/SPK−) and `SW_Tactile_RightAngle_6x6x5_4P`. The earlier `Inland_1.3in_OLED_SH1106` footprint remains in the library as the spare-panel option. **Assumed:** ESP32 length, mic/amp/switch envelopes and header positions (from published dimensions or product photos; amp/switch not calipered), and the ESP32 row spacing. Measure the real boards with calipers before committing the carrier layout.

## 3D models (23 December 2026)

`design/schematic/kaia.3dshapes/` holds 3D bodies attached to the project footprints:
`battery_503040.step` is a **simplified FreeCAD envelope** for the 600 mAh 503040 LiPo + PCM (overall 44.5 × 30 × 5.2 mm: 40 × 30 × 5.0 mm cell, 3.5 mm PCM zone and 1.0 mm lead stub; bbox and 3 solids re-import verified), attached to `kaia.pretty/Battery_503040`; dimensions are **Assumed** from the vendor bare-cell size until the finished pack is measured.
`ESP32-30pin.step` is ELEGOO's **manufacturer STEP** for the 30-pin DevKit V1 (downloaded from `https://wiki.elegoo.com/oshw-getting-started-kits/esp32-30pin.7z`; rotated 90° and centred to match the footprint). No manufacturer STEP files were found for the OLED, Adafruit #3421 SPH0645, Adafruit #3006 MAX98357A or the uxcell right-angle switch, so `SSD1309_2.42in_OLED.step` (PCB 72 × 43 mm, 1.2 mm; iron frame and panel blocks; 7-pin header), `Adafruit_3421_SPH0645.step`, `Adafruit_3006_MAX98357A.step` and `SW_Tactile_RightAngle_6x6x5.step` are **simplified bodies modelled in FreeCAD from the same published/Assumed envelopes** as the 2D outlines — they show placement and approximate height, not exact geometry. The earlier `Inland_1.3in_OLED_SH1106.step` remains for the spare panel. Models are attached in both the `.pretty` footprints and the placed instances in `kaia.kicad_pcb` (updating the library alone does not update already-placed footprints).

## Carrier PCB layout (23 December 2026, 2.42in display revision)

Sri/reviewer built a provisional double-sided 2-layer carrier in `design/schematic/kaia.kicad_pcb`: **73.75 × 46.5 mm outline** (Edge.Cuts x 57.5–131.25, y 60.5–107; **Assumed**; no enclosure defined yet). **Front:** 2.42in SSD1309 OLED centred at (40, 23.6) with its header at the left edge; TALK/PREV switches at the bottom edge with actuators overhanging; no other front components. **Back:** ESP32 DevKit V1 at (40, 27.5) rotated 180° with USB at the top edge and its antenna in the free strip below the OLED; SPH0645 mic at (67, 14); MAX98357A amp at (67, 32.5) with SPK pads. **Copper:** 49 routed tracks (0 vias; two-layer routing through the through-hole pads) and a B.Cu GND pour notched clear of the antenna strip (x 30–50, y 46.5–62; no F.Cu pour). Front/back placement means rear footprints sit under the OLED; the placed U2 footprint's courtyard/silkscreen was removed on the board instance (not in the library) and back-side silkscreen is mirrored to avoid DRC conflicts.

Verification: ERC 0 violations; DRC **0 errors / 0 unconnected**; remaining DRC warnings are 4 `lib_footprint_mismatch` (board footprint edits vs library: trimmed silk/courtyard) and 2 `silk_over_copper` (OLED outline over through-hole pads); schematic parity has the intentional `missing_footprint LS1` warning. Routing was generated by FreeRouting via the KiCad MCP and checked with `kicad-cli pcb drc`; 3D render resolved all six models. Still **Assumed / to measure:** OLED envelope, header and hole positions (LCDWiki MSP242X drawing), module outlines/header positions, board outline, switch actuator overhang, antenna performance with the OLED panel in front of the ESP32, and mounting (no carrier mounting holes yet). Not fabricated or ordered. **No Next (GPIO32) or Talk-lock (GPIO33) pads or routes exist on the carrier yet** — pending, not redrawn for the bench update.

## v1.0 battery and power candidates (23 December 2026)

All v1.0 power parts are **candidates, not approved**; no electrical, charging, protection or thermal item has been reviewed. Acceptance calculations and the smallest-cell decision are in `design/BATTERY.md` §0 and §5; the power tree is `design/wiring/power.yml`.

| Item | Evidence and limits |
|---|---|
| [THOR-503040](https://thorbattery.com/product/thor-503040/) 600 mAh 2C LiPo — recommended minimum, **Architecture A only** | [S] [Product page](https://thorbattery.com/product/thor-503040/) and [datasheet](https://thorbattery.com/?tp_datasheet=5103): 3.7 V 600 mAh (2.22 Wh), bare cell 5×30×40 mm, ~13 g, PCM standard, NTC optional, connector PH2.0 / Molex 1.25 or custom, standard charge 0.2 C (120 mA), max charge 1 C (600 mA), cutoff 3.0 V, MOQ from 10 pcs samples. **Rate conflict unresolved:** datasheet lists max continuous discharge **2 C (1200 mA)**; product-page table lists **600 mA (1 C), model-specific**. With 600 mA the pack fails the 805 mA peak; with 1200 mA it passes at 67 %. Finished pack dimensions with PCM/connector/NTC are **Assumed, pending** (PCM adds ~2 mm length). |
| KBT-702250PL 800 mAh 2C — fallback | [S; listing URL **pending**] 800 mAh, 2 C (1600 mA continuous), 22×50×7 mm, 15 g, protected, 2-pin 2.54 mm JST; passes both architectures (A 50 %, B 63 %). Vendor URL/datasheet not captured. |
| [Adafruit #3898](https://www.adafruit.com/product/3898) / PKCELL LP801735 400 mAh 1.5 C — rejected | 600 mA continuous, 36×17×7.8 mm, 8.2 g, PCM, no NTC; fails 80 % rule (limit 480 mA < 805 mA). |
| [Adafruit #1578](https://www.adafruit.com/product/1578) / PKCELL LP503035 500 mAh 1 C — rejected | 500 mA continuous; fails (80 % limit 400 mA). |
| [YDL503040](https://ydlbattery.com/products/3-7v-600mah-503040-lithium-polymer-ion-battery) 600 mAh — rejected | [S] single-unit $3.73, PCM standard, 10 kΩ NTC default, 2P PH2.0; max discharge **0.5 C (300 mA)** — fails. |
| TinyCircuits ASR00012 1000 mAh 1 C — rejected | 1000 mA continuous; 805 mA is 80.5 % of rating, just outside the rule. URL **pending**. |
| Jauch LP503040JH+PCM 600 mAh 1 C — rejected | 600 mA continuous; fails. URL **pending**. |
| Charger class — [TI BQ24074](https://www.ti.com/lit/ds/symlink/bq24074.pdf) / [Microchip MCP73871](https://www.microchip.com/content/dam/mchp/documents/OTH/ProductDocuments/DataSheets/MCP73871-Data-Sheet-20002090E.pdf) | [S] 1-cell linear power-path chargers. BQ24074: 1.5 A, selectable 100/500 mA USB input limits, battery supplements system peaks. MCP73871: 1.8 A total input, up to 1 A charge. Candidate breakout: [Adafruit BQ24074 USB/DC/Solar charger](https://learn.adafruit.com/adafruit-bq24074-universal-usb-dc-solar-charger-breakout) — USB-C, LOAD output ≤4.4 V, programmable charge current; default 1.0 A needs an ISET change to ~300 mA. Product ID **pending**. |
| 3.3 V low-Iq buck-boost; EN-gated 5 V boost | [S] Espressif requires a ≥500 mA 3.3 V supply; no specific regulator IC selected yet — **pending**. |
| Battery connector — [JST S2B-PH-SM4-TB](https://www.digikey.com/en/products/detail/jst-sales-america-inc/S2B-PH-SM4-TB/926655) (DigiKey 455-S2B-PH-SM4-TBCT-ND) | [S] JST PH 2.0 mm, 2-pin, side-entry SMD right-angle, shrouded/keyed, 2 A rated (AWG #24). Stock KiCad footprint `Connector_JST:JST_PH_S2B-PH-SM4-TB_1x02-1MP_P2.00mm_Horizontal`. Mating pack lead JST PHR-2 + SPH-002T-P0.5S crimps or a pre-made PH lead; a bare THOR cell ships without one. Fallback JST-XH 2.54 mm header if the pack ships a 2.54 mm lead (KBT-702250PL). Candidate, not approved. |

**v1.0 power schematic:** `design/schematic/v1-power/power.kicad_sch` (`power.pdf`) is a separate KiCad project mirroring `design/wiring/power.yml` — USB-C + 2× 5.1 kΩ Rd, power-path charger, JST PH battery connector, NTC, 3.3 V buck-boost, EN-gated 5 V boost, ESP32 power with GPIO placeholders, OLED/mic/amp rails, 1 MΩ/1 MΩ + 100 nF VBAT divider. ERC **0 violations**; netlist checked node-for-node against `power.yml`. All values are **CANDIDATE — NOT APPROVED**. The bench `kaia.kicad_sch` is unchanged.
