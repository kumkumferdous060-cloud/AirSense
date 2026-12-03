# AirSense

**Humidity-Aware Indoor Environmental Monitoring and Research Using ESP32**

## Overview

AirSense is a low-cost indoor environmental monitoring research prototype developed using an ESP32 microcontroller.

The system integrates a Sharp GP2Y1010AU0F dust sensor, MQ-135 gas sensor, and DHT22 temperature and relative humidity sensor.

It provides real-time sensor monitoring through a locally hosted web dashboard and compares three experimental alert detection methods.

## Hardware Components

- ESP32 development board
- Sharp GP2Y1010AU0F dust sensor
- MQ-135 gas sensor
- DHT22 temperature and humidity sensor

## Detection Methods

**Method A — Fixed Threshold:** Uses predefined experimental sensor-voltage thresholds.

**Method B — Baseline + Persistence:** Uses baseline-relative thresholds and three consecutive qualifying readings.

**Method C — Humidity-Aware:** Adds an exploratory humidity-context adjustment to the baseline-relative detection method.

## Dashboard Features

- Live temperature and humidity readings
- Dust and MQ-135 sensor signals
- Real-time alert status
- Sensor trend visualization
- Experimental alert comparison
- Browser-based CSV export

## Firmware

The complete ESP32 firmware and embedded dashboard implementation are available in the `firmware` directory.

## Experimental Disclaimer

Sensor outputs are reported as voltages and are not calibrated pollutant concentrations. The alert thresholds are experimental parameters, not certified air-quality or safety limits. The humidity adjustment is exploratory and has not been independently validated.

## Research Project

Developed as an indoor environmental monitoring and research prototype at Independent University, Bangladesh.
