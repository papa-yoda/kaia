# Kaia Rev A: integrated schematic

Open `kaia-rev-a.kicad_pro` in KiCad 10, read `kaia-rev-a.pdf`, or order from `kaia-rev-a-bom.csv`. This is a complete schematic for review, not a fabrication release. The PCB file is a blank placeholder. The bench carrier and separate power study are unchanged.

- **Compute:** solder-down ESP32-S3-WROOM-1-N8R8 (8 MB PSRAM), SPH0645LM4H I²S mic and active-low controls. GPIO35–37 remain unused. Boot and reset stay accessible; application firmware has not been ported to this board.
- **Display:** 4.0-inch 480 × 320 SPI TFT module, LCDWIKI/Elecrow **MSP4030** (ST7796S, no touch), wired to the keyed 8-pin JST-SH harness J2 in the module's header order so other SPI panels can be swapped with a re-pin. The module has a 0.1-inch 14-pin header; the JST-SH pigtail ends in a 14-pin socket or DuPont housings. Backlight is onboard (8 LEDs, ~103 mA, logic high = on) and needs no 5 V rail. The module's internal LDO makes the backlight dim at 3.3 V, so its VCC is fed from **VSYS** (J2 pin 1), not +3V3. R13 (2.2 kΩ) holds BL_PWM low so the backlight stays off while GPIO21 is high-impedance at reset. Vendor documents conflict on panel type (spec table says TN, manual title says IPS); confirm with the vendor before ordering. Module outline 60.88 × 108.0 mm (60.88 × 94.57 mm light area), 14.8 mm max with header.
- **Audio:** MAX98357AETE+T on the charger system rail (VSYS, no dedicated 5 V boost), with shutdown pulled low at reset. Its left slot must carry the mono PCM stream. Evaluate the 8 Ω Same Sky CLS0361-L152 first, with PUI AS03208MS-3-R as a deeper alternative. Compare speech at low pack voltage in a representative acoustic chamber before deciding if a boost is justified. Do not ground either speaker lead.
- **Power and USB:** the same USB-C receptacle routes data to S3 USB Serial/JTAG and VBUS to a BQ24074 power-path charger. A MAX77827AEFD+T buck-boost converts the charger system rail (VSYS, 3.0–4.2 V) to the 3.3 V rail with its EN pin tied to VSYS (always on, 6 µA typ quiescent). The USB input starts in the charger's USB100 mode (EN2 = 0, EN1 = GPIO17 low via 47 kΩ); firmware must only assert GPIO17 (USB500 mode) after it establishes permission for the higher draw. This policy is not implemented, and dedicated-charger/higher-current detection, suspend behavior and weak-host operation still need review. Charging can slow or pause, and the pack can supplement the input, during heavy use. The charger has a pack thermistor input; do not substitute a bare cell or bypass temperature monitoring.

### 3.3 V regulator (MAX77827AEFD+T)

| Part | Connection / value | Basis |
| --- | --- | --- |
| U5 MAX77827AEFD+T | SEL → GND (3.3 V option), EN → VSYS, BIAS → VSYS, IN → VSYS, OUT/OUTS → +3V3, FPWM and POK no-connect | MAX77827 datasheet 19-100546 Rev 5, Table 2 / pin description |
| L1 XAL4020-102MEB | 1 µH, 8.7 A Isat, between LX1 (pin 8) and LX2 (pin 10) on net LX_SW | datasheet p.19 / Table 3 |
| C12 10 µF 0805 | VSYS → GND, at IN (pin 6) | datasheet input capacitor section |
| C11 1 µF 0603 | VSYS → GND, at BIAS (pin 5) | datasheet pin description p.13 |
| C13 22 µF 0805 | +3V3 → GND, at OUT (pin 11) | datasheet output capacitor section |

Note: the stock KiCad symbol names pin 4 `PGND`; the datasheet calls it AGND. Both AGND and PGND are tied to the board ground, which is what the schematic does. The stock symbol/footprint omit pin numbers 7 and 12 because the footprint merges them into pads 6 and 11 — intentional, do not renumber.

### Charger settings (BQ24074, SLUS810N)

- R7 3.24 kΩ on ILIM → 471–497 mA input limit (only active when EN2 = 1, EN1 = 0; in the fixed USB500 mode used here ILIM is ignored but must not float).
- R8 2.94 kΩ 1 % on ISET → 302.7 mA typ fast charge (271–332 mA), ≈30 mA precharge, 0.5 C for the 600 mAh pack.
- ITERM and TMR floating → default 0.1 × ICHG termination (≈30 mA) and 30 min / 5 h safety timers.
- TS pin expects a 10 kΩ NTC to GND (Type-2 / 103AT-2 curve; 0–50 °C window, no series or parallel resistor). Recommended thermistor: **Semitec 103AT-2** (DigiKey 4316-103AT-2-ND, Mouser 954-103AT-2), the exact part TI specifies.
- CE (pin 4) tied to GND (charging enabled).

| Ref | Connector | Pin order (board side, by pad number) | Footprint / MPN |
| --- | --- | --- | --- |
| J2 | 8-pin JST-SH, 1.0 mm, display harness (MSP4030 header order) | VSYS, GND, LCD_CS, LCD_RESET, LCD_DC, LCD_MOSI, LCD_SCLK, LCD_BL_PWM | SM08B-SRSS-TB (JST) |
| J5 | 3-pin 2.54 mm service header, 3.3 V UART | Board TX, board RX, GND | PBC03SAAN (Sullins) |
| J6 | USB-C USB 2.0 receptacle | USB-C standard; native data and charger input | USB4105-GF-A (GCT) |
| J7 | 3-pin JST-PH, 2.0 mm | PACK+, PACK−, pack NTC to PACK− (10 kΩ nominal) | S3B-PH-SM4-TB (JST) |
| J8 | 2-pin JST-GH, 1.25 mm | SPK+, SPK− (both driven) | SM02B-GHS-TB (JST) |

Keying stops reverse insertion, but plug families do not standardize wiring. Verify the cable pin order, polarity, pack protection and thermistor curve before connecting any part. Power and speaker plugs intentionally use different housings.

| Function | S3 GPIO |
| --- | --- |
| Talk / Previous / Next / lock | 1 / 2 / 18 / 14 |
| I²S BCLK / LRCLK / mic output / amp input | 4 / 5 / 6 / 7 |
| LCD clock / MOSI / reset / DC / CS / backlight PWM | 12 / 11 / 13 / 9 / 10 / 21 |
| Amp shutdown control / battery ADC / USB500 enable | 15 / 8 / 17 |
| USB D− / D+; UART RX / TX | 19 / 20; 44 / 43 |

Switch SW6 (Talk lock) is a `Switch:SW_SPDT` symbol: common (pin 2) → TALK_LOCK, throw pin 3 → GND, throw pin 1 no-connect. The part is an E-Switch EG1218 (Adafruit #805), which has 3 pins on 2.54 mm pitch; its project footprint `kaia:SW_Slide_SPDT_EG1218` is drawn from the datasheet dimensions and is **Assumed** until a sample is measured. SW1–SW5 are the owned uxcell right-angle 6×6×5 mm tactile switches (`kaia:SW_Tactile_RightAngle_6x6x5_4P`).

## BOM

`kaia-rev-a-bom.csv` next to this README is the grouped BOM (Refs, Value, Footprint, Qty, MPN, Manufacturer, Description); every part has a footprint and MPN. Regenerate it with:

```
kicad-cli sch export bom --fields "Reference,Value,Footprint,QUANTITY,MPN,Manufacturer,Description" --labels "Refs,Value,Footprint,Qty,MPN,Manufacturer,Description" --group-by "Value,Footprint,MPN,Manufacturer,Description" -o kaia-rev-a-bom.csv kaia-rev-a.kicad_sch
```

Passive MPNs are standard catalogue parts (Yageo RC0603FR-07 series, Samsung CL21/CL10 MLCCs) chosen by value and package; confirm exact voltage/tolerance at order. J5 (generic 2.54 mm header) and the uxcell tactile switch MPN are commodity stand-ins.

## PCB (initial placement)

`kaia-rev-a.kicad_pcb` now carries all 44 footprints from the schematic (66 nets), placed front-side and unrotated in shelf rows on an 80 × 83 mm rectangular outline at (100, 100) mm. This is a starting layout for manual optimisation, not a routed board: no tracks, vias, zones or mounting holes exist and 142 connections are still unrouted. U1's stock footprint includes the antenna keep-out in its courtyard (48 × 41 mm), so it dominates the top-left corner; moving the module to a board edge with the antenna overhanging will shrink the board. DRC currently reports the expected unconnected items plus 21 rule violations from stock footprints versus default board constraints: U1's 0.2 mm thermal-via drills (min hole 0.30 mm), J6 USB-C hole clearance, U5 FC2QFN 0.18 mm pad clearance, and SW6 silkscreen crossing its pads.

## Before routing

Confirm the MSP4030 vendor SKU (no-touch variant), the 2.54 mm header pitch and the IPS/TN panel type before ordering. The module runs its backlight from VSYS through an internal LDO, so brightness falls as the cell drops below ~3.5 V. Review USB VBUS/CC surge protection and input capacitance together with USB attach inrush, then verify programming in both plug orientations, input-current policy and no backfeed to an unpowered host. Qualify charging and thermal behavior against the exact protected pack and test operation with the pack absent. Check whether the panel needs MISO or a tearing-effect signal (neither is on J2). Compare the 600 and 800 mAh candidates with measured peak current; neither is approved. Check runtime at 20 commands and five minutes of playback per day, including backlight and actual sleep draw. Verify mic clocking, speaker acoustics, antenna clearance and installed thickness. No hardware tests have been run. Local speech is not part of this draft.

Sources: [Espressif module datasheet](https://documentation.espressif.com/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf), [Espressif schematic guidelines](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32s3/schematic-checklist.html), [TI BQ24074 datasheet](https://www.ti.com/lit/ds/symlink/bq24074.pdf), [Analog Devices MAX98357A datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/max98357a-max98357b.pdf), [Analog Devices MAX77827 datasheet](https://www.analog.com/media/en/technical-documentation/data-sheets/max77827.pdf), [E-Switch EG1218](https://www.e-switch.com/product/eg-series-subminiature-slide-switch/), [LCDWIKI MSP4030/MSP4031 spec](https://www.lcdwiki.com/res/MSP4030_MSP4031/MSP4030_MSP4031_Specification_EN_V1.0.pdf), [Elecrow DLS31040B 4.0 inch SPI module manual](https://www.elecrow.com/download/product/DLS31040B/4.0inch_SPI_Module_User_Manual.pdf), [Semitec 103AT-2](https://www.digikey.com/en/products/detail/semitec-usa-corp/103at-2/16579059), `../../wiring/bench.yml`, and `../../BATTERY.md` (earlier calculation assumptions, not measurements).

Check with `kicad-cli sch erc --severity-all --exit-code-violations kaia-rev-a.kicad_sch`. ERC reports one warning: the stock MAX98357A symbol marks its exposed pad “Unspecified” and it is tied to GND per the vendor datasheet. The pad is intentionally grounded; do not remove the tie to silence ERC.
