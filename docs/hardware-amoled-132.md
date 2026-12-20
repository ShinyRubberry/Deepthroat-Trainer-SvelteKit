# Hardware: Waveshare ESP32-S3-Touch-AMOLED-1.32

Source of every number on this page: the vendor demo repository
`github.com/waveshareteam/ESP32-S3-Touch-AMOLED-1.32`, files
`Example/Arduino/04_BATT_PWR_Test/{user_config.h,lcd_touch.cpp,lvgl_port.cpp,src/vbat_bsp/vbat_bsp.cpp}`,
read 9 Dec 2026. The wiki tables are not used: they describe the LCD-1.85 board and
contradict this unit.

## 1. What the unit is

| Item | Value |
|---|---|
| Module | ESP32-S3-PICO-1-N8R8: **8 MB flash**, 8 MB octal PSRAM |
| Display | 1.32" round **AMOLED, 466x466**, controller **CO5300**, QSPI |
| Touch | **CST820**, address 0x15 |
| IMU | QMI8658 at 0x6A |
| Audio | ES8311 codec (I2S + I2C control) |
| Storage | **no TF card slot** |
| Buttons | PWR and BOOT only. There is **no reset button**: a reset is a power cycle |
| Header | 12-pin SH1.0, carries 3V3, GND and the I2C bus used by the ToF sensor |

The 8 MB flash reading from the ROM (`Device 4017`) matches the N8R8 module, so the
16 MB figures of the LCD-1.85 do not apply and a 16 MB partition table cannot be
flashed (it panics at boot with `partition 3 invalid ... exceeds flash chip size`).

## 2. Pin map (vendor demo)

| Function | GPIO |
|---|---|
| QSPI CS | 10 |
| QSPI PCLK | 11 |
| QSPI D0..D3 | 12, 13, 14, 15 |
| Panel RST | 8 |
| Panel TE | 9 |
| Backlight | none (AMOLED; brightness register 0x51) |
| I2C SDA / SCL | **47 / 48** |
| Touch RST | 7 |
| Touch INT | 6 |
| Power latch enable | **18** (drive HIGH or the board powers down) |
| PWR key input | 17 |
| Battery ADC | ADC1 channel 3 = GPIO4, divider 1:2 |

## 3. Panel

The vendor demo drives the CO5300 through Espressif's `esp_lcd_sh8601` panel driver
with its own command table, at 40 MHz, in quad mode, 16 bit/pixel, `lcd_cmd_bits 32`,
`lcd_param_bits 8`. Its window commands are `0x2A = 00 06 01 D7` and
`0x2B = 00 00 01 D1`, and its flush callback adds **0x06 to every x** - the visible
466 px window starts at column 6 of a 480x480 GRAM.

This firmware instead uses the Arduino GFX library's `Arduino_CO5300` class, which
carries its own init table (sleep out, `SPIMODECTL 0x80`, `0x3A 0x55`, brightness
`0x51 0xBF`, display on) and expresses the same offset through `col_offset1 = 6`.
If a future unit stays dark with that table, the vendor sequence above is the
fallback: it is the table that is known to run on this glass.

The GRAM columns outside the window (0..5 and 472..479) power up green and show as
edge lines once the panel lights, and the visible window itself is green until the
first frame arrives. `TrainerDisplay::begin()` clears both outside strips black,
resets the driver's cached window (`setRotation(0)`), and pushes one black frame so
the panel is blank from the first moment of boot.

The board is mounted 90° clockwise from upright, so the UI canvas is software
rotated 90° counter-clockwise (`TRAINER_PANEL_ROTATION 3` on the canvas; the CO5300
itself does not rotate) and touch coordinates are mapped back with
`menuRotateTouch()`.

## 4. Power

`Set_VbatPowerON()` in the vendor demo is `gpio_set_level(18, 1)`, and it is the first
line of `setup()`. Without it the ESP32 runs from USB while the panel, the touch
controller and every I2C part stay unpowered - a dead I2C bus that no pin change can
fix. The PWR key on GPIO17 is read by the demo to decide when to shut the board down
(drive GPIO18 low).

## 5. What changed in this firmware for this board

- `src/TrainerBoardAmoled132.h` replaces the LCD-1.85 board layer; the TCA9554
  expander support and the ST77916 init table are removed.
- `TrainerDisplay` builds `Arduino_CO5300` over `Arduino_ESP32QSPI`, resets the panel
  on GPIO8 and sets brightness through the panel instead of a PWM line.
- `TrainerTouch` cold-starts the CST820 on GPIO7; the register frame reader is
  unchanged (CST816 family layout).
- `setup()` raises the power latch on GPIO18 before anything else, and both the sensor
  and the touch controller now live on the single bus 47/48.
- Round layout recentred on 233/233 with the gauge at R 178..206, the goal tick at
  210..218 and the peak tick at 219..226.

## 6. The distance sensor on the header

The board has no ranging chip of its own: the vendor documentation lists the panel,
the CST820 and the ES8311, and nothing else. The device at 0x29 is the sensor on the
12-pin header, and it is a **VL53L4CD**.

| Fact | Value |
| --- | --- |
| Model id | `IDENTIFICATION__MODEL_ID` (0x010F) reads `0xEBAA` |
| Range | 1 to 1300 mm, 18 degree field of view |
| Address | 0x29, shared bus SDA 47 / SCL 48 with the CST820 (0x15) and the ES8311 (0x18) |
| Driver | `pololu/VL53L4CD@^1.0.0` for the register layer, `src/TrainerSensor.cpp` for the non-blocking wrapper |
| Sample spacing | 25 ms, 20 ms timing budget |

Do not probe register `0x000`. On this part it is `SOFT_RESET`, and the read returns
the device-info block `01 29 02 10 ...`, which every VL6180X-style model check reports
as a bogus id. The first port in this tree did exactly that and reported
`unknown (id 0x01)` for a healthy sensor.

The part needs ST's Ultra Lite Driver configuration before it ranges at all; that is
why the Pololu library is used instead of a hand-written register sequence. Without
the configuration the interrupt status never changes and every poll returns nothing.

Past 1.3 m the part still reports a distance but sets `range status 4`. The firmware
keeps those samples out of the maths and reports both numbers in the status line:

```
[status] up 13 s | display ok | sensor VL53L4CD 0xEBAA continuous range -1/1739 mm ...
```

That line is how a sensor pointed at a far wall (1739 mm measured, no usable range) is
told apart from a sensor that sees nothing at all. A signal rate of 400 to 576 kcps
with sigma 14 mm on that target proves the emitter, the detector and the I2C link all
work.

## 7. The 433 MHz output on the header

The shock output uses the same 12-pin header as the sensor. The complete net list,
read from the schematic's own text layer (not from a picture of it):

| Pin | Net | Pin | Net |
| --- | --- | --- | --- |
| 1 | GND | 7 | ESP_I2C_SCL (GPIO48) |
| 2 | VSYS | 8 | ESP_I2C_SDA (GPIO47) |
| 3 | VCC3V3 | 9 | D_N |
| 4 | GP0 (GPIO0) | 10 | D_P |
| 5 | GP1 (GPIO1) | 11 | U0TXD |
| 6 | GP2 (GPIO2) | 12 | U0RXD |

So the header offers three GPIOs, and one of them is not really spare: GP0 is the
IO0 strap, tied to the BOOT button, so an output that pulls it at reset changes how
the board boots. The transmitter data line goes to **GP1, pin 5**; the module is fed
from **pin 2 VSYS** (the cell) rather than pin 3, because an OOK module draws its peak
current in bursts and a 3V3 LDO output droops there.

GP1 and GP2 are free by elimination: the vendor demo and this board layer claim
neither, and no other net on the board reaches them. The schematic's GPIO allocation
table was not read column by column, so this is an inference from the net list and
not a written statement.

The transmitter itself is a bare ASK/OOK module (FS1000A, WL102 class) with no chip
of its own: the carrier is switched by the data line, and the pulse lengths come
from the receiver family. `src/TrainerShockFrames.h` holds the five families ported
from OpenShock's firmware (CaiXianlin, Petrainer, Petrainer 998DR, Wellturn T330,
D80), and `src/TrainerShock.cpp` drives the line from one RMT channel at 1 MHz,
which is how OpenShock does it and why the firmware needs no bit-banging loop.

The collars targeted are Type 1 (CrashOverride85/collar), sent with the CaiXianlin
encoder. A matching OOK receiver on GP2 (pin 6) or the pin in `shock_rx_pin` feeds
an RMT RX channel and `src/TrainerShockDecode.h`, which reads a paired remote's
transmitter ID and channel from one press.

## 8. Open items

- ES8311 audio: not implemented. The earlier plan of WAV files from a TF card cannot
  work on this board - there is no card slot. Audio must come from LittleFS or from
  the network, played through the ES8311.
- The 433 MHz path is proven as an API, not as radio: no module was on the bench, so
  nothing has confirmed that a real receiver reacts to the frames.
- The collars are Type 1, driven with the CaiXianlin timings and byte order; the
  model selector is disabled while the other families stay untested. The learn
  receiver's pin is still a temporary `shock_rx_pin` setting until its wiring is
  traced.
