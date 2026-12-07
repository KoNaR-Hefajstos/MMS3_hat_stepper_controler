# TMC5130A stepper HAT – Zephyr example

Moves the motor one turn forward and one turn back forever. It logs `XACTUAL` on the USB console (`/dev/ttyACM0`) and blinks baseboard `led0`.

- Board: `konar_mms3/stm32f405xx`, HAT in **slot 0** (change `hat@0`/`reg` in `boards/konar_mms3_stm32f405xx.overlay`)
- The TMC5130 is driven over raw SPI (`src/tmc5130.c`) through the HAT SPI bridge. Zephyr's `adi,tmc51xx` driver targets the TMC5160. It can't select the RV1 analog current scale, and its enable only sets `TOFF`.
- Motor power must be on VS (jumper J8). Without it the chip doesn't answer, and the app retries every second.
- Current: `IRUN`/`IHOLD` in `src/main.c` (16 ≈ 0.4 A rms). `USE_RV1_CURRENT_SCALE 1` lets RV1 scale it.

## Build / flash

```sh
~/zephyrproject/mms build src/main.c
# flash with the Black Magic Probe (the board's default runner is probe-rs)
~/zephyr-sdk-1.0.1/gnu/arm-zephyr-eabi/bin/arm-zephyr-eabi-gdb -nx -batch \
  -ex "target extended-remote /dev/ttyBmpGdb" -ex "monitor swd_scan" -ex "attach 1" \
  -ex load -ex kill ~/zephyrproject/build/Software/zephyr/zephyr.elf
picocom -b 115200 /dev/ttyACM0
```
