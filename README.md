# Capacitor Meter

Firmware for an ATmega328P-based capacitor meter. The program uses the AVR analog comparator to detect a capacitor voltage threshold crossing, Timer0 to measure the elapsed charging time, and a 16×2 character LCD to display an estimated capacitance.

> **Status:** This repository currently contains the firmware source (`capmeter.c`). The hardware schematic, wiring diagram, build system, and calibration procedure are not included, so treat the hardware and measurement details below as a guide to the assumptions encoded in the source—not as a verified construction plan.

## Features

- ATmega328P firmware configured for an 8 MHz CPU clock.
- Timer0 compare-match interrupt used as a millisecond timebase.
- Analog comparator interrupt used to capture charge time.
- Four selectable resistor paths, nominally 10 Ω, 1 kΩ, 100 kΩ, and 1 MΩ.
- HD44780-compatible 16×2 LCD interface in 8-bit mode.
- Displays estimated capacitance in nF or µF, or an error message when no valid reading is obtained.

## Repository contents

| File | Description |
| --- | --- |
| `capmeter.c` | Main firmware, LCD routines, resistor control, timer/comparator setup, and measurement logic. |

## Hardware assumptions in the firmware

The source expects an ATmega328P and defines these connections:

| Function | MCU pins | Firmware configuration |
| --- | --- | --- |
| LCD data bus, D0–D7 | PB0–PB7 | PORTB, configured as outputs |
| LCD RS | PC2 | PORTC |
| LCD R/W | PC3 | PORTC; firmware drives this low for writes |
| LCD Enable | PC4 | PORTC |
| Resistor controls R1–R4 | PD0–PD3 | Selected as outputs one at a time |
| Optional debug LED | PC0 | Set high after a valid reading |
| Comparator inputs | AIN0/AIN1 | Digital input buffers disabled in firmware |

The LCD is initialized for an 8-bit, two-line display. Confirm the LCD module pinout and voltage compatibility before wiring it. The resistor-control pins are used to select external resistor paths; the external circuit must be designed so that the selected GPIO and resistor connect to the capacitor in the intended charge/discharge arrangement.

The code declares the nominal resistor values as:

| Index | GPIO | Nominal resistance |
| ---: | --- | ---: |
| 0 | PD0 | 10 Ω |
| 1 | PD1 | 1 kΩ |
| 2 | PD2 | 100 kΩ |
| 3 | PD3 | 1 MΩ |

These are software constants. Ensure they match the actual resistors used in the circuit. In particular, do not connect a capacitor directly to a GPIO in a way that exceeds the pin's current limits; use an appropriate external resistor network.

## How measurement works

For each resistor selection, the main loop:

1. Configures the resistor-control pins and discharges the capacitor through the path associated with PD1 (the firmware comment identifies this as the 1 kΩ path).
2. Resets the elapsed-time counters.
3. Selects a charging resistor.
4. Enables the analog comparator interrupt.
5. Waits for the comparator interrupt or a timeout.
6. Converts the captured time to an estimated capacitance and displays the result if the time is between 1 and 500 ms.

Timer0 is configured in CTC mode with a prescaler of 64 and `OCR0A = 124`. At an 8 MHz CPU clock, this gives a nominal compare-match interval of 1 ms. The timer interrupt increments `timer_count`; when the analog comparator interrupt occurs, the current count is copied to `time`.

The source calculates capacitance using the captured time and selected resistance, with a calibration factor of 1.0986. The result is displayed in µF, or converted to nF for values below 1 µF. This is an estimate: accuracy depends on the circuit, component tolerances, comparator threshold, clock accuracy, and calibration. Validate the formula and calibrate the device against known capacitors before relying on its readings.

## Build

The repository does not currently include a Makefile or other build configuration. With AVR-GCC and AVR-LibC installed, a basic build for an ATmega328P can be performed with:

```sh
avr-gcc -mmcu=atmega328p -DF_CPU=8000000UL -Os -Wall -Wextra \
  -o capmeter.elf capmeter.c
avr-objcopy -O ihex -R .eeprom capmeter.elf capmeter.hex
```

The source also defines `F_CPU` as `8000000UL`. If your toolchain reports a redefinition warning because `F_CPU` is supplied on the command line, remove `-DF_CPU=8000000UL` from the command or remove the source definition, keeping the configured clock consistent with the actual hardware.

## Flashing

Connect a compatible AVR programmer and use the appropriate programmer name and target settings for your hardware. For example, with a USBasp:

```sh
avrdude -c usbasp -p m328p -U flash:w:capmeter.hex:i
```

The programmer option, device signature, and clock/fuse settings may differ for your setup. The firmware assumes the MCU is running at 8 MHz; configure the hardware clock and fuses accordingly. Check the ATmega328P datasheet and your board documentation before changing fuse settings.

## Using the meter

1. Assemble and verify the external capacitor measurement circuit and LCD connections.
2. Confirm that the ATmega328P is running at the firmware's configured 8 MHz clock.
3. Power the circuit. The LCD briefly displays `Cap Meter Ready`.
4. Connect the capacitor to the circuit's intended test points, observing polarity for polarized capacitors.
5. Allow the firmware to discharge and measure the capacitor. A result is shown in nF or µF; if no suitable measurement is captured, the LCD reports an error.

Always discharge capacitors safely before handling or changing connections. Do not use this circuit on charged high-voltage capacitors or in-circuit components unless the measurement setup is designed for that purpose.

## Firmware limits and considerations

- The code accepts charge times from 1 to 500 ms for a successful reading and gives each resistor attempt up to approximately 1000 ms to trigger.
- The display routine treats non-positive results and values above 10,000 µF as out of range.
- The resistor values, calibration constant, threshold behavior, and discharge path are embedded in the source and should be checked against the actual schematic.
- The comparator configuration and interrupt behavior should be verified against the ATmega328P datasheet and the intended analog input wiring.
- Timer and measurement variables are shared between the main loop and interrupt handlers. If modifying the code, review atomic access and timing behavior for the target compiler and MCU.
- This project is intended as a simple, low-cost measurement/learning project, not a precision LCR meter or a safety-rated instrument.

## Troubleshooting

| Symptom | Things to check |
| --- | --- |
| LCD is blank or garbled | Verify LCD power, contrast, ground, 8-bit data wiring, RS/RW/Enable connections, and pin mapping. |
| `Error / No Read` | Check comparator input wiring, resistor network, capacitor connection, MCU clock, and discharge behavior. |
| Readings are inconsistent | Check resistor tolerances, capacitor leakage, wiring/layout noise, power stability, and calibration. |
| Readings are far from expected | Confirm the resistor constants match the physical circuit and validate the charge-time formula using known capacitors. |
| Firmware does not compile | Confirm AVR-GCC and AVR-LibC are installed and that the selected MCU is `atmega328p`. |

## License

No license file is currently included in this repository. Unless a license is added, the project should be treated as having no explicit permission for reuse or redistribution beyond applicable default copyright rules.
