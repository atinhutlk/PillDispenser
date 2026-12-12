# Pill Dispenser

An automatic pill dispenser built with a Raspberry Pi Pico W and the Pico C/C++ SDK. A stepper motor rotates an eight-compartment wheel: one calibration compartment and seven dispensing compartments. A piezo sensor checks for drops, an optical sensor locates the wheel, and a LoRa-E5 module sends status messages over LoRaWAN.

The default dispensing interval is **30 seconds**. This is a hardware project; the firmware runs on the Pico W, while the optional Python receiver runs on your computer.

## Features

- Optical wheel calibration and half-step motor control.
- Seven dispensing steps per cycle, with drop detection and LED feedback.
- Cycle state stored in a 24C256 EEPROM, with recovery after a restart.
- LoRaWAN OTAA joining and status uplinks on application port 8.
- Button-operated sensor and LoRa diagnostics.

## Hardware and wiring

Use the **GPIO numbers**, not physical header pin numbers, in this table. The assignments are defined in [`src/pins.h`](src/pins.h).

| Connection | Pico GPIO |
| --- | --- |
| Stepper driver inputs A / B / C / D | GP2 / GP3 / GP6 / GP13 |
| SW0: calibrate / start | GP9 |
| SW1: piezo test | GP8 |
| SW2: LoRa test | GP7 |
| Encoder push button: clear cycle and reboot | GP12 |
| Optical sensor | GP28 |
| Piezo sensor digital output | GP27 |
| Status LED | GP20 |
| Piezo test LED | GP21 |
| LoRa activity LED | GP22 |
| LoRa UART TX / RX | GP4 / GP5 |
| EEPROM I2C SDA / SCL | GP16 / GP17 |

Connect Pico TX to the LoRa module RX and Pico RX to module TX. LoRa communication uses UART1 at 9600 baud. The EEPROM uses I2C0 at 100 kHz and address `0x50`.

Buttons connect their GPIO to ground when pressed; the firmware enables internal pull-ups. Use a suitable motor driver and motor power supply, a common ground, LED current-limiting resistors, and sensor circuitry compatible with Pico 3.3 V GPIO. Do not connect motor coils directly to GPIO pins.

See [`Pill_dispenser.pdf`](Pill_dispenser.pdf) and the [project report](Report/Pill_Dispenser_Cm.pdf) for additional project documentation.

## Build the firmware

### 1. Install the tools

You need Git, CMake 3.12 or newer, Ninja, the Arm GNU embedded toolchain (`arm-none-eabi-gcc`), and the Raspberry Pi Pico C/C++ SDK with its submodules. Ensure the command-line tools are on your `PATH`.

Clone the project and SDK into separate directories:

```sh
git clone https://github.com/atinhutlk/PillDispenser.git
git clone --recurse-submodules https://github.com/raspberrypi/pico-sdk.git
cd PillDispenser
```

If you already have the SDK, use that installation instead.

### 2. Configure the LoRa key

Create **`src/lora_key.h`** with your LoRaWAN application's 32-character hexadecimal AppKey:

```c
#pragma once
#define LORA_APPKEY "REPLACE_WITH_YOUR_32_HEX_APPKEY"
```

Replace the placeholder before using LoRaWAN. This file is required by the build and is excluded from Git by `.gitignore`; keep your real key private.

Register the module's DevEUI and matching OTAA credentials with your LoRaWAN network. The firmware sets OTAA mode, the AppKey, Class A, and port 8. It does not configure the regional frequency plan or AppEUI/JoinEUI, so configure those on the module as required by your network. SW2 prints the module's DevEUI to the serial console.

### 3. Configure and compile

Set `PICO_SDK_PATH` to the SDK directory containing `external/pico_sdk_import.cmake`.

**Windows PowerShell:**

```powershell
$env:PICO_SDK_PATH = "C:\path\to\pico-sdk"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

**Linux / macOS:**

```sh
export PICO_SDK_PATH=/path/to/pico-sdk
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The board is already set to `pico_w` in `CMakeLists.txt`. A successful build produces `build/PillDispenser.uf2` and `build/PillDispenser.elf`.

## Flash and run

1. Disconnect the Pico W from USB.
2. Hold **BOOTSEL** while connecting it to your computer with a USB data cable.
3. Release BOOTSEL when the **RPI-RP2** drive appears.
4. Copy `build/PillDispenser.uf2` onto that drive. The Pico reboots and starts the firmware automatically.

### Read the serial console

USB serial output is **disabled**. Connect a 3.3 V USB-to-UART adapter or a Raspberry Pi Debug Probe to the default Pico SDK UART0 pins: Pico **GP0 (TX)** to adapter RX, and **GND** to adapter GND. Open the adapter's serial port at **115200 baud, 8N1**, without flow control. GP1 is UART0 RX if needed.

At boot, the firmware attempts to join LoRaWAN before initializing the dispenser. This can delay the first dispenser prompt. The dispenser can continue operating if LoRa joining fails, but status uplinks will be unavailable.

### Operate the dispenser

1. Start with an empty wheel. When prompted, press **SW0** to calibrate. The motor locates the optical reference and moves to slot 0.
2. Wait for `Ready. Press SW0 to start.` and the steady status LED.
3. Load the seven dispensing compartments, keeping the calibration compartment empty.
4. Press **SW0** again to start. The first dispensing step occurs after 30 seconds; subsequent steps use the configured interval.
5. Read `SLOT n DROP` or `SLOT n NO DROP` messages on the console or via LoRaWAN. A missed drop flashes the status LED five times.
6. After seven slots, the cycle ends. Empty the wheel before calibrating for another cycle.

While idle or ready, **SW1** starts a five-second piezo test, and **SW2** checks the LoRa module and prints its version and DevEUI.

Pressing the **encoder button** stops the motor and reboots the device, then clears the saved cycle. Remove any remaining contents before starting again. This reset also repeats the startup LoRa join attempt.

### Restart and recovery

The EEPROM stores cycle progress. A restart during the waiting phase starts a fresh 30-second wait. A restart during movement triggers optical realignment before dispensing resumes. If alignment fails or calibration was interrupted, the console asks you to empty the wheel and press SW0 to recalibrate. An EEPROM error stops operation until the storage problem is resolved.

## Optional: receive LoRaWAN messages on your computer

[`lorareceive.py`](lorareceive.py) subscribes to an MQTT broker, filters JSON messages by `deviceInfo.deviceName`, and decodes the base64 `data` field. It requires a reachable broker publishing that message format; it does not communicate directly with the radio module.

Install Python 3 and the receiver dependency:

```sh
python -m pip install "paho-mqtt>=2,<3"
```

Run it with your network's device name and MQTT connection details:

```sh
python lorareceive.py YOUR_DEVICE_NAME BROKER_HOST 1883 "application/#"
```

Arguments are `device_name [broker] [port] [topic]`. If omitted, the broker defaults to `192.168.1.10`, the port to `1883`, and the topic to `application/#`. The script currently uses an unauthenticated, unencrypted MQTT connection; adapt it if your broker requires authentication or TLS.

Example uplinks include `BOOT`, `CALIBRATED`, `CYCLE STARTED`, `SLOT 1 DROP`, and `CYCLE DONE`.

## Configuration and project layout

Adjust behavior in [`src/config.h`](src/config.h), then rebuild and reflash:

| Setting | Default | Purpose |
| --- | --- | --- |
| `SLOT_COUNT` | 8 | Total wheel compartments |
| `DISPENSE_INTERVAL_US` | 30000000 | Interval in microseconds (30 seconds) |
| `STEPS_PER_REV` | 4096 | Motor half-steps per revolution |
| `OFFSET_STEPS` | 150 | Optical reference offset to slot 0 |
| `DROP_WAIT_MS` | 200 | Settling time before reading drop detection |

Motor and optical settings must match your mechanism. Calibration checks the measured revolution, but normal slot movement uses the configured `STEPS_PER_REV` value.

- `src/main.c`: hardware setup and main loop.
- `src/dispenser.c`: dispensing state machine and recovery.
- `src/motor.c`, `src/piezo.c`, `src/button.c`, `src/led.c`: hardware control.
- `src/storage.c`, `src/eeprom.c`, `src/crc.c`: persistent cycle records.
- `src/lora.c`: LoRa-E5 AT commands and uplinks.
- `src/reset.c`: encoder-triggered reset.
- `lorareceive.py`: optional MQTT receiver.

## Troubleshooting

| Problem | Check |
| --- | --- |
| CMake cannot find `pico_sdk_import.cmake` | Set `PICO_SDK_PATH` in the same terminal used for the build. |
| Compiler or Ninja not found | Check the tool installation and `PATH`; use a new build directory after changing toolchains. |
| Missing `lora_key.h` | Create `src/lora_key.h` as described above. |
| No serial output | Use the UART adapter on GP0 at 115200 baud; USB CDC output is disabled. |
| Calibration fails | Check motor driver wiring, optical sensor GP28, wheel alignment, and motor settings. |
| EEPROM error | Check power, common ground, I2C wiring, pull-ups, and address `0x50`. |
| LoRa join fails | Check UART wiring, antenna, network coverage, credentials, and regional configuration. |
| MQTT receiver shows no messages | Check broker access, topic, device name, and the expected JSON payload format. |

