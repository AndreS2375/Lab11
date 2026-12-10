# CS375 Lab 11 — Virtual IoT Device and Driver

This project implements a virtual multi-sensor Linux character driver and a
user-space dashboard.

## Files

- `iot_sensor.c` — Linux kernel module implementing the sensor and log devices.
- `dashboard.c` — User-space dashboard that reads the sensor and displays logs.
- `Makefile` — Builds the kernel module and dashboard.

## Features

- Temperature, humidity, and pressure sensor modes.
- Celsius/Fahrenheit selection for temperature.
- Configurable sensor range through `ioctl`.
- Read and write operations on `/dev/iot_sensor`.
- Recent readings and simulated failures logged through `/dev/iot_log`.
- A semaphore protects exclusive access to the sensor device.
- Simulated sensor failures (approximately 5% of reads).
- Dashboard reports read latency.

## Requirements

Use a Linux machine or Ubuntu virtual machine with kernel headers matching the
running kernel. Kernel module loading may be restricted in containers and
hosted development environments.

On Ubuntu:

```bash
sudo apt update
sudo apt install build-essential linux-headers-$(uname -r)
```

## Build

From this directory:

```bash
make
make dashboard
```

Or build both with:

```bash
make
gcc -Wall -Wextra -O2 -o dashboard dashboard.c
```

## Load and run

```bash
sudo insmod iot_sensor.ko
ls -l /dev/iot_sensor /dev/iot_log
sudo chmod 666 /dev/iot_sensor /dev/iot_log
./dashboard
```

Stop the dashboard with `Ctrl+C`, then unload the module:

```bash
sudo rmmod iot_sensor
```

View kernel messages:

```bash
dmesg | tail -30
```

## Notes

- This is a simulated device; it does not communicate with physical sensors.
- The driver creates device nodes through the Linux device model/udev.
- If device nodes do not appear, inspect `dmesg` and check whether `udev` is
  running. Do not manually guess major/minor numbers.
- Kernel APIs can differ by Linux version. If compilation fails, save the
  complete compiler output and check the kernel version with `uname -r`.
- The dashboard is intentionally a simple continuous display. Use `Ctrl+C`
  to stop it; the shell will then return to the prompt.
