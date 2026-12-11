# CS375 Lab 11
# Virtual IoT Device and Driver

## Project Overview

This project implements an advanced virtual IoT device
using C programming and Linux kernel modules.

The device simulates three sensors:

- Temperature
- Humidity
- Pressure

A Linux character device driver handles sensor
operations, configuration, logging, and synchronization.

A user-space dashboard displays sensor readings
and monitors performance.

## Project Files

- iot_sensor.c - Linux kernel device driver
- dashboard.c - User-space sensor dashboard
- Makefile - Compilation instructions
- README.md - Project documentation

## Features

1. Multiple virtual sensors
2. Temperature in Celsius and Fahrenheit
3. Sensor range configuration
4. Read and write operations
5. IOCTL configuration
6. Semaphore synchronization
7. Random sensor failure simulation
8. Sensor reading logs
9. Dashboard display
10. Read latency monitoring

## Device Files

/dev/iot_sensor

Primary device for sensor data and configuration.

/dev/iot_log

Secondary device for accessing logged data.

## Requirements

- Ubuntu Linux
- GCC compiler
- Make
- Linux kernel headers
- Root access for kernel module installation

## Installation

Update Ubuntu:

sudo apt update

Install required packages:

sudo apt install build-essential linux-headers-$(uname -r)

## Compilation

Compile the kernel driver:

make

Compile the dashboard:

make dashboard

## Install Driver

Load the kernel module:

sudo insmod iot_sensor.ko

Verify device files:

ls -l /dev/iot_sensor /dev/iot_log

Set permissions:

sudo chmod 666 /dev/iot_sensor /dev/iot_log

## Run Dashboard

./dashboard

Press Ctrl+C to stop.

## View Kernel Messages

dmesg | tail -30

## Remove Driver

sudo rmmod iot_sensor

## Conclusion

The project demonstrates Linux character device
drivers, kernel programming, IOCTL operations,
concurrency, sensor simulation, and user-space
interaction.
