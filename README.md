# Bomb Countdown Trainer (Arduino + OLED)

## Overview
This project is a training/game sketch for Arduino with SSD1306 OLED, buttons, LEDs, and a buzzer.
It simulates a protected countdown workflow with a detonation code, cancel code, lockout, and acceleration logic.

## Features
- 10-step detonation code entry
- Countdown start via dedicated button
- Optional cancel sequence (double press + cancel code)
- Lockout after repeated invalid detonation attempts
- OLED UI feedback, buzzer signals, and LED blinking states

## Hardware
- Arduino-compatible board (5V logic assumed by current pin map)
- SSD1306 OLED 128x64 (I2C, address `0x3C`)
- 4 push buttons
- 3 LEDs + resistors
- 1 buzzer

## Pin Mapping
- `D2`: start/cancel button (`PIN_BUTTON_START`)
- `D3`: code button `1`
- `D4`: code button `2`
- `D5`: code button `3`
- `D6`: buzzer
- `D7`: LED 1
- `D8`: LED 2
- `D9`: LED 3

## Dependencies
- `Wire`
- `Adafruit GFX Library`
- `Adafruit SSD1306`

## Configuration
Edit constants in `bomb.ino`:
- `detCode[]` and `cancelCode[]`
- `COUNTDOWN_SECONDS`
- `DET_FAIL_LIMIT`
- `LOCK_DURATION`
- `SPEED_MULTIPLIER`

## Build and Flash
1. Open `bomb.ino` in Arduino IDE.
2. Select your board and port.
3. Install required libraries.
4. Upload and open Serial Monitor if needed for diagnostics.

## Runtime Flow
1. Enter the detonation code.
2. Press `START` to begin countdown.
3. Optional cancel flow: double press `START`, enter cancel code.
4. Wrong cancel code accelerates countdown.
5. Timer end triggers `BOOM!` state and reset.

## Safety Note
This repository is a simulation/game project for education and interaction design. Do not use it in any harmful context.

## License
MIT. See `LICENSE`.
