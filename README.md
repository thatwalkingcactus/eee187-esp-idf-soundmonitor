# ESP-IDF Wi-Fi Sound Monitoring System

An ESP32-based sound monitoring system developed using **ESP-IDF** and an **INMP441 MEMS microphone**. The system captures audio samples, calculates sound signal levels, and provides a Wi-Fi access point for wireless monitoring through a web interface.

## Features

- Digital audio acquisition using the INMP441 MEMS microphone
- I2S communication using the ESP32
- 16 kHz audio sampling rate
- 32-bit stereo I2S configuration
- RMS calculation for sound level measurement
- dBFS calculation for relative audio level monitoring
- Wi-Fi access point functionality
- Web-based monitoring interface
- HTTP endpoints for sensor readings

## Hardware Requirements

| Component | Description |
|---|---|
| ESP32-WROOM-32 | Main microcontroller |
| INMP441 | Digital MEMS microphone |
| Breadboard | Circuit prototyping |
| Jumper wires | Hardware connections |
| USB cable | Programming and power |

## Hardware Connections

| INMP441 Pin | ESP32 Pin |
|---|---|
| VDD | 3V3 |
| GND | GND |
| SCK / BCLK | GPIO26 |
| WS / LRCL | GPIO25 |
| SD / DOUT | GPIO33 |
| L/R | GND |

## Software Requirements

- ESP-IDF v6.1.1
- ESP32 toolchain
- CMake
- Ninja
- Python
- Visual Studio Code with the ESP-IDF extension (optional)

## Configuration

| Parameter | Value |
|---|---|
| Microcontroller | ESP32-WROOM-32 |
| Development Framework | ESP-IDF |
| Microphone | INMP441 |
| Audio Interface | I2S |
| Sample Rate | 16,000 Hz |
| Data Width | 32 bits |
| Channel Mode | Stereo |
| BCLK | GPIO26 |
| WS | GPIO25 |
| DIN | GPIO33 |

## How It Works

1. The INMP441 captures surrounding sound and converts it into digital audio data.
2. The ESP32 receives the audio data through its I2S peripheral.
3. The firmware processes the captured samples.
4. RMS is calculated to estimate the signal's effective amplitude.
5. The signal level is expressed in dBFS.
6. The ESP32 creates a Wi-Fi access point.
7. A connected device can access the monitoring interface and retrieve sensor readings.

## Building the Project

Open an ESP-IDF terminal and navigate to the project directory.

```powershell
cd wifi_sound_monitor
```

Set the ESP32 target:

```powershell
idf.py set-target esp32
```

Build the project:

```powershell
idf.py build
```

## Flashing the ESP32

Connect the ESP32 to your computer and identify its serial port.

Flash the firmware:

```powershell
idf.py -p COM9 flash
```

Replace `COM9` with your actual serial port.

## Serial Monitoring

Display the ESP32 serial output:

```powershell
idf.py -p COM9 monitor
```

The serial monitor displays the sound monitoring measurements.

Press `Ctrl+]` to exit.

## Wi-Fi Monitoring

After startup, the ESP32 creates a Wi-Fi access point:

| Setting | Value |
|---|---|
| Network Name (SSID) | `SOUND-MONITOR` |
| Password | Check firmware configuration |
| Default IP Address | `192.168.4.1` |

Connect a laptop or mobile device to the ESP32 access point.

Open a browser and visit:

```text
http://192.168.4.1/
```

The application also provides a sensor endpoint:

```text
http://192.168.4.1/sensor
```

## Measurement Notes

- RMS represents the effective amplitude of the sampled audio signal.
- dBFS represents the signal level relative to digital full scale.
- dBFS is not the same as calibrated sound pressure level (dB SPL).
- Accurate real-world sound level measurements require microphone calibration.

## Project Structure

```text
wifi_sound_monitor/
├── main/
│   └── main.c
├── CMakeLists.txt
├── sdkconfig
└── README.md
```

The exact project structure may vary depending on the final source files.

## Author
Dave Daniel V. Cardino
Developed as an embedded systems project using ESP-IDF and the ESP32 platform.