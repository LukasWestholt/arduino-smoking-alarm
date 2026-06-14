# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Overview

Single-sketch Arduino firmware (`main.ino`) for a particulate-matter ("Feinstaub"/smoking) alarm built around a Nova SDS011 dust sensor. It reads PM2.5/PM10, drives a three-LED traffic-light indicator, and sounds a speaker when air quality crosses configured thresholds. Inline comments are in German.

## Build & Flash

No build files are committed — build with the Arduino toolchain. Target board is an AVR with a hardware interrupt on D2 (e.g. Arduino Uno/Nano).

```bash
# arduino-cli (adjust FQBN to the actual board)
arduino-cli compile --fqbn arduino:avr:uno .
arduino-cli upload  --fqbn arduino:avr:uno -p /dev/ttyUSB0 .
arduino-cli monitor -p /dev/ttyUSB0 -c baudrate=9600   # serial debug output
```

Required libraries (install via the Arduino IDE Library Manager):
- **SdsDustSensor** (`nettigo/Nova Fitness Sds dust sensors library`)
- **RunningAverage** by Rob Tillaart — rolling baseline for the alarm's edge detection

`LiquidCrystal_I2C` + `Wire` are referenced only in commented-out LCD code.

## Hardware wiring (pin map in `main.ino`)

- D6/D7 — SDS011 sensor RX/TX (software serial via `SdsDustSensor`)
- D5 — speaker, D13 — onboard LED (both pulse together for the alarm)
- D2 — button ("Taster"), wired to a hardware interrupt (`pin_ISR`, RISING)
- D8/D9/D10 — green/yellow/red indicator LEDs

## Architecture & key behaviors

The whole program is `setup()` + a polling `loop()`; understanding three pieces of state is enough to work in it:

- **`SwitchLights(level)`** maps a 0–6 level to a red/yellow/green LED pattern. Levels 1–5 are normal air-quality bands derived from PM readings; `0` = sensor read failure (all off); `6` = all-on, used as a startup self-test. The level is computed each loop from `pm25/4` and `pm10/9`, taking the worst of the two.

o- **Adaptive edge detection + hysteresis (`alarmcount`)** — the alarm trigger is mostly not a fixed threshold. Two `RunningAverage` instances (`baseline25`/`baseline10`, window `baselineWindow`) hold a rolling baseline of recent readings; a loop counts as an "edge" when the new reading rises more than `edgeDelta_25`/`edgeDelta_10` above that baseline (compared *before* the reading is folded into the average). During warm-up — the first `baselineWindow` loops after power-up, while the baseline isn't full yet — it falls back to the fixed `threshold_10`/`threshold_25` Feinstaub limits instead. Each loop increments `alarmcount` on a trigger and decrements otherwise, with `alarmcount` clamped to `[0, min_alarmcount]`. Alarm latches on at `min_alarmcount` (3) and clears at 0. Tune sensitivity via the `edgeDelta_*`, `baselineWindow`, and `threshold_*` constants at the top of the file.

- **Snooze via `tastercount`** — the button ISR sets `volatile tastercount = 300`; each loop decrements it, and the alarm is muted while it is non-zero. Because the loop delay is ~250–500 ms, 300 ticks is the rough "5 minutes" snooze the serial messages refer to. Timing is loop-delay-dependent, not wall-clock — changing the `delay()` values changes the snooze duration.

`loop()` delays 500 ms normally, or pulses the alarm at 250 ms on/off when active.