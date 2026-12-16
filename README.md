# mipRobot

Balancing controller for a WowWee MiP, using its stock motors and encoders.

## Hardware
- ESP32-WROOM-32 30-pin dev board (USB-C, CP2102)
- MPU6050 (GY-521) IMU
- TB6612FNG motor driver
- Distance sensor: appears to be a Sharp GP2Y0A-series analog IR sensor (3 wires, not I2C, not true ToF). Exact model unconfirmed.

## Wiring
| Part pin | ESP32 pin |
|---|---|
| PWMA / AIN1 / AIN2 (left motor) | D25 / D26 / D27 |
| PWMB / BIN1 / BIN2 (right motor) | D33 / D32 / D13 |
| STBY | D4 |
| Left encoder A / B | RX2 / D19 |
| Right encoder A / B | D18 / D23 |
| Encoder VCC, GND (both) | 3V3, common ground |
| MPU6050 SDA / SCL | D21 / D22 |
| IR distance sensor Vo (yellow, analog out) | An ADC1 pin, e.g. D34 or D35 (not yet wired or in config.h). Use a divider if Vo can exceed 3.3 V. |
| IR distance sensor Vcc (red) / GND (black) | 5 V (check the label) / common ground |
| MPU6050 VCC, TB6612 VCC | 3V3 |
| TB6612 VM | Motor battery + |
| All GNDs | Common ground |

Power the ESP32 with 5 V on VIN from a regulator. Do not power the motors from the board.

## Check before powering up
- Motor stall current (battery voltage / winding resistance) is under 3.2 A.
- Encoder type, supply voltage and outputs: no more than 3.3 V into the ESP32.
- Distance sensor: analog IR (Sharp GP2Y0A-style). Confirm the model from the markings, its supply (typically 4.5 to 5.5 V), and that Vo stays at or below 3.3 V into the ESP32.
