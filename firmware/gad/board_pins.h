// board_pins.h
// Pins of the Waveshare ESP32-S3-Touch-AMOLED-2.06, taken from pin_config.h of the examples
// ufficiali (github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.06, examples/arduino).
#pragma once

// AMOLED screen, CO5300 controller on a QSPI bus
#define LCD_SDIO0   4
#define LCD_SDIO1   5
#define LCD_SDIO2   6
#define LCD_SDIO3   7
#define LCD_SCLK    11
#define LCD_CS      12
#define LCD_RESET   8
#define LCD_WIDTH   410
#define LCD_HEIGHT  502
#define LCD_COL_OFFSET 22   // the panel starts 22 columns further (as in the examples)

// Shared I2C bus: FT3168 touch, QMI8658 motion sensor, PCF85063 clock,
// AXP2101 battery chip
#define IIC_SDA     15
#define IIC_SCL     14
#define TP_INT      38
#define TP_RESET    9

// Buttons: BOOT is on a pin; PWR goes through the battery chip
#define KEY_BOOT    0
