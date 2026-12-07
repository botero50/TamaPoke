# Waveshare ESP32-S3-Touch-AMOLED-2.06: confirmed on the bench

Measured with our own sketch on a real board (Phase 0), not copied from a web page.

| Item | Result |
|---|---|
| Chip | ESP32-S3 rev 2, 32 MB flash (esptool and `ESP.getFlashChipSize()`), 8 MB OPI PSRAM |
| Panel | CO5300 QSPI 410 x 502, `Arduino_CO5300(bus, RST 8, rotation 0, 410, 502, 22, 0, 0, 0)`; Waveshare's col offset 22 draws the pattern complete and upright |
| Display pins | SCLK 11, CS 12, RST 8, SDIO 4-7 |
| Orientation | rotation 0 is upright; red block top-left, green top-right, text upright |
| Touch | FT3168 at I2C **0x38**, INT 38, RST 9. **Needs a reset pulse on GPIO9 (low 20 ms, then high, wait 100 ms) before the first I2C access**; without it the chip does not answer. Waveshare's `Arduino_FT3x68` (Arduino_DriveBus) reads it; touches drew dots where pressed |
| I2C bus (SDA 15, SCL 14) | 0x18 (ES8311 audio), 0x34 (AXP2101), 0x38 (FT3168), 0x40 (ES7210), 0x51 (PCF85063), 0x6B (QMI8658), 0x7E (not identified) |
| Libraries | Waveshare's bundled Arduino_GFX, Arduino_DriveBus; core 3.3.10 builds them without change |

## Confirmed with the game running (v1.57)
- **Audio:** I2S MCLK 16, BCLK 41, WS 45, DOUT 40, DIN 42, amplifier enable 46 works: taps, cries and the end-of-install sound play.
- **Touch:** the FT3168 stays in ACTIVE mode (register 0x86 = 0, no forced monitor mode, which scanned too slowly) and a small task reads it the moment INT fires and remembers a press that ended before the game loop looked. Quick taps work.
- **Accelerometer and steps:** QMI8658 at about 59 samples/s, 0 dropped, 1.006 g at rest, 0 phantom steps; short walks counted 5-6 steps per 4 s.
- **Screen:** the frame buffer is 466 x 502 with the 466 x 466 design area in the middle and two 18-row bands. The main screen uses the extra rows: clock row, steps and streak move up, bars and buttons move down, menu icon top right, all clear of the rounded corners (estimated corner radius 55 px).

## Battery (v1.58)
- Plugging the USB cable in restarts the chip (reset reason 11), so RAM is lost.
- Screen off on battery: about 12 %/h before, about 6 %/h with the panel off and the slower touch task (400 mAh cell, short runs, percent from the voltage curve). The PWR button wakes the screen normally.

## Not yet confirmed
- Touch coordinates at the four corners (numbers not recorded), the real corner radius.
- RTC, accuracy of the battery gauge and charging readings, battery connector polarity (check before connecting a battery), a long battery run down to empty.
- Board size in mm (the 3D-printed back cover was designed from measurements).
- Screens other than the main one keep the round layout and are shown through the 410-column window; edge items were moved inward.
