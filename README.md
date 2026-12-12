# mipRobot

Balancing controller for a WowWee MiP, using its stock motors and encoders.

## Hardware
- ESP32-WROOM-32 30-pin dev board (USB-C, CP2102)
- MPU6050 (GY-521) IMU
- TB6612FNG motor driver
- ToF sensor (model not yet identified)

## Wiring
| Part pin | ESP32 pin |
|---|---|
| PWMA / AIN1 / AIN2 (left motor) | D25 / D26 / D27 |
| PWMB / BIN1 / BIN2 (right motor) | D33 / D32 / D13 |
| STBY | D4 |
| Left encoder A / B | RX2 / D19 |
| Right encoder A / B | D18 / D23 |
| Encoder VCC, GND (both) | 3V3, common ground |
| MPU6050 and ToF SDA / SCL | D21 / D22 |
| MPU6050 VCC, TB6612 VCC | 3V3 |
| TB6612 VM | Motor battery + |
| All GNDs | Common ground |

Power the ESP32 with 5 V on VIN from a regulator. Do not power the motors from the board.

## Check before powering up
- Motor stall current (battery voltage / winding resistance) is under 3.2 A.
- Encoder type, supply voltage and outputs: no more than 3.3 V into the ESP32.
- ToF sensor model, supply voltage and interface (the wiring above assumes I2C).
