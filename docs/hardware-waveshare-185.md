# Hardware record — DTT-Trainer board and sensor map

> **Superseded 9 Dec 2026.** This records the Waveshare ESP32-S3-Touch-LCD-1.85, which is
> retired: its panel init never settled. The current board is the AMOLED-1.32, documented in
> `docs/hardware-amoled-132.md`. Keep this file for the pin map and vendor links only.

Verified sources are named per section. Everything here is a fact from the vendor
documentation, not an inference, unless a line says otherwise.

---

## 1. Board B (target): Waveshare ESP32-S3-Touch-LCD-1.85

Source: https://docs.waveshare.com/ESP32-S3-Touch-LCD-1.85 (read 8 Dec 2026)
SKU 28514 = touch version. SKU 28511 = `ESP32-S3-LCD-1.85`, **no touch chip**.

| item | value |
|---|---|
| SoC | ESP32-S3R8, LX7 dual core, 240 MHz |
| flash / PSRAM | 16 MB flash, 8 MB PSRAM (octal) |
| panel | 1.85" IPS round, 360x360, 262K colours |
| panel controller | **ST77916, QSPI** (not RGB parallel) |
| touch | CST816 on its own I2C bus, interrupt line |
| GPIO expander | TCA9554PWR (I2C) — holds LCD_RST, TP_RST, SD_CS, IMU ints |
| audio out | PCM5101 I2S DAC + power amplifier, 8 ohm 2 W speaker header, volume knob |
| storage | TF (microSD) slot, SPI mode |
| also onboard | QMI8658 6-axis IMU, PCF85063 RTC, microphone, battery charger |

### Pin map (from the vendor's own table)

LCD:
```
SDA0 GPIO46   SDA1 GPIO45   SDA2 GPIO42   SDA3 GPIO41
SCK  GPIO40   CS   GPIO21   TE   GPIO18
RST  EXIO2    BL   GPIO5
```

Touch:
```
TP_SDA GPIO1  TP_SCL GPIO3  TP_INT GPIO4  TP_RST EXIO1
```

TF card (SDMMC 1-bit, and this is where the wiki table is wrong):
```
CLK GPIO14   CMD GPIO17   D0 GPIO16   card enable: EXIO4 held high
```

The wiki table lists the slot as "SPI mode, CS EXIO3". The vendor demo is the
code that runs: `SD_Card.cpp` does `SD_MMC.setPins(14, 17, 16, -1, -1, -1)` and
`Set_EXIO(EXIO_PIN4, High)` before `SD_MMC.begin("/sdcard", true, true)`. So it
is SDMMC in 1-bit mode and pin 4 is the card's D3 line, used as an enable. The
demo wins. There is no SPI card path on this board and no chip select to drive.

I2S speaker (PCM5101):
```
DIN GPIO47   LRCK GPIO38   BCK GPIO48
```

Microphone (input, unused by the trainer):
```
WS GPIO2   SCK GPIO15   SD GPIO39
```

IMU QMI8658 and RTC PCF85063 share the external I2C header bus:
```
SDA GPIO11   SCL GPIO10   (RTC_INT GPIO9, IMU_INT1 EXIO5, IMU_INT2 EXIO4)
```

### Consequences for the firmware

1. **The whole RGB-interface layer does not port.** QSPI writes into the ST77916's
   own GRAM, so `TRAINER_TFT_PCLK_HZ`, `TRAINER_TFT_BOUNCE_LINES` and the 460 kB
   canvas flush are T-RGB-only settings. They must not be copied over.
2. **The expander is a boot dependency.** LCD_RST (EXIO2), TP_RST (EXIO1) and
   the card's D3 enable (EXIO4) sit on the TCA9554, so the expander must be
   initialised before the panel, the touch chip or the card can be used. The part
   has eight pins and the vendor API numbers them P1..P8 = bits 0..7 of the output
   register; only P1, P2 and P4 are used by this firmware.
3. **The sensor goes on the external I2C header (GPIO11/10),** which also carries
   the RTC at 0x51 and the IMU at 0x6A. Touch is on a separate bus (GPIO1/3), so
   there is no contention between touch and the ToF sensor.
4. **The card has no chip select at all.** It is SDMMC 1-bit, and its D3 line is
   used as an enable that the expander must raise first: `SD_MMC.begin()` returns
   false on a slot whose enable is still low. That ordering, not a CS pin, is the
   part that differs from the stock examples.
5. **Phase order must be verified on the glass.** 360x360 fits one 16-bit frame in
   ~253 kB, so a shadow canvas still fits in PSRAM and `/rest/frame` crops stay
   possible — but a clean crop no longer proves the glass, because the shadow copy
   is not the thing being scanned out.

---

## 2. Sensor: MRS159A module carrying a VL53L4CD

Sources: ST DS13812 / UM2931 (ULD), module listing for MRS159A.

| item | value |
|---|---|
| range | 1 mm to 1300 mm (module states 1-1300 mm; ST datasheet 0-1200 mm full FoV) |
| I2C address | 0x29 (7-bit) — the ST document writes 0x52 as the 8-bit form |
| bus speed | up to 1 MHz fast mode plus; 400 kHz is safe |
| supply | module 3-5 V DC, VLogic 3-5 V (regulator and level shifters on the module) |
| field of view | 18 degrees |
| emitter | 940 nm |
| rate | up to 100 Hz |
| driver | ST Ultra Lite Driver (STSW-IMG026) — mandatory, register-level init |
| pins | VIN, GND, SDA, SCL, XSHUT, GPIO1 (interrupt) |

### Why this is not a drop-in for the VL6180X

The VL6180X code in `src/VL6180Sensor.*` writes a handful of registers and reads a
range register. The VL53L4CD needs the ULD: a boot sequence, a timing-budget
programming step, a status word check, and a start/stop ranging step. Distance comes
back in millimetres from `VL53L4CD_GetResult()`, so the seam the rest of the firmware
consumes (`depth_mm`) does not change.

The trainer's bands run to 130 mm and the module reaches 1300 mm, so the useful
working range is comfortable and there is no mount-offset blind zone to compensate.

Range of the module exceeds the working range by 10x, so saturation is not a risk;
the risk is the opposite — the beam must be parallel to the carriage travel, or a
long-range reading will pick up the room behind the target.

### Wiring table (hand this to the operator)

| MRS159A pin | Waveshare pin | note |
|---|---|---|
| VIN | 3V3 | module accepts 3-5 V |
| GND | GND | |
| SDA | SDA (GPIO11) | shared with RTC and IMU, no address clash |
| SCL | SCL (GPIO10) | |
| XSHUT | 3V3 | pull high; the driver's address-change step needs it only for multi-sensor |
| GPIO1 | leave open | interrupt not required for polling mode |

---

## 3. Board A (current, kept working): LilyGo T-RGB 2.1

ESP32-S3R8, 16 MB flash, 8 MB OPI PSRAM, ST7701S 480x480 RGB parallel panel,
CST820 touch, XL9535 expander, sensor VL6180X on SDA 8 / SCL 48.

Frozen at 0.40.0 (6 MHz pixel clock under test). The `t-rgb` env must keep building
while the new board is brought up.

---

## 4. Audio plan

- Files on the microSD as **WAV, 16-bit PCM, 44.1 kHz, mono or stereo**. No decoder
  dependency, and a seek is a header offset.
- Playback: I2S standard mode into the PCM5101 (`BCK 48`, `LRCK 38`, `DIN 47`), DMA
  double buffered, read straight from the card in chunks, no full-file buffering.
- Event map holds file names in settings; a missing file is silence, never an error.
- Volume knob is analogue hardware; software volume is a multiplier in the chunk copy.

---

## 5. Build and flash (unchanged rules)

- Build on glaaki: `esp-build.sh /root/dtt-trainer --env <env> --keep`, then scp the
  merged image out of `/opt/projects/dtt-trainer/build/merged/`.
- Flash over serial only, on daoloth, after `ls /dev/ttyACM*` — the port moves.
- The port-open reset trap applies to the new board too; re-measure it.
