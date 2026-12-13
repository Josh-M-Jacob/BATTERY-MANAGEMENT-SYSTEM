# 2S-Li ion Battery Management System

Arduino Uno based pack-level monitoring and protection for a 2S 18650 Li-ion battery (6.0 V to 8.4 V).

**Status:** The code compiles and has passed a simulated logic test. Hardware testing is in progress.

## Features
- Overvoltage (> 8.4 V), undervoltage (< 6.0 V), overcurrent (> 5 A) and overtemperature (> 45 °C) protection
- Relay disconnects the load on any fault
- Auto-recovery 3 minutes after the fault clears, using DS3231 Alarm 1
- Time-stamped CSV logging to microSD, mirrored on the Serial Monitor
- Load stays disconnected at start-up until the readings are checked

## Components
Arduino Uno R3, 2 x 18650 cells, ACS712-20A current sensor, LM35, 30 kΩ and 10 kΩ resistors, active-low relay module, DS3231 RTC, microSD module, AMS1117-5.0 regulator

## Connections
| Module | Pin | Arduino |
|---|---|---|
| ACS712 | OUT | A0 |
| Voltage divider (30 kΩ / 10 kΩ) | Junction | A1 |
| LM35 | VOUT | A2 |
| Relay | IN | D2 |
| microSD | CS, MOSI, MISO, SCK | D10, D11, D12, D13 |
| DS3231 | SDA, SCL | A4, A5 |

Power modules from 5 V and join all grounds. Disconnect the regulator output from the 5 V pin when USB is connected.

## Getting Started
1. Install **RTClib** (Adafruit) from the Arduino Library Manager.
2. Format the microSD card as FAT32.
3. Set `ACS712_SENS` to match your sensor: `0.100` (20 A) or `0.185` (5 A).
4. Upload the sketch and open the Serial Monitor at 9600 baud.

## Log Format
`Date,Time,Voltage(V),Temperature(C),Current(A),Relay,Status`

Status is `NORMAL`, `OVERVOLTAGE`, `UNDERVOLTAGE`, `OVERCURRENT`, `OVERTEMP` or `RECOVERY_WAIT`.

## Limitations
- Monitors total pack voltage only, with no per-cell monitoring or balancing
- Does not control charging
- Software overcurrent trip is not short-circuit protection

## Safety
Li-ion cells can catch fire if misused. Test with a current-limited bench supply first, and use an inline fuse and a 2S protection board with real cells.
