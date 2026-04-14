Meshtastic firmware only supports I2C PMS sensors.
It is both easier and more afforable to use ANY UART based PMS sensor than to find one with I2C support.
This is ESP32 code that communicate over UART with PMS sensor on one side and emulate PMSA003I I2C sensor supported by Meshtastic firmware.


PMS UART -> EPS32 (UART-to-I2C) -> Meshtastic Node


ESP32-PMS-to-I2C-Meshtastic.ino - code for reading from regular UART PMS sensor and providing data over I2C to Meshtastic
PMS9003M_Emulator.ino - code just for emulation of PMSA003I I2C sensor that works with Meshtastic
ESP32-AirQ.ino - code for reading PMS data over UART, averaging for a minut, then suspending sensor reading for a minute (save sensor life)

You only need ESP32-PMS-to-I2C-Meshtastic.ino.
Connect I2C (SDL,SCL) pins to Meshtastic Node. And UART pins to PMS, so as Suspend pin. Configure UART and Suspend pin.
