#pragma once

// Waveshare ESP32-S3-Touch-AMOLED-2.06 (watch). Numbers confirmed on the bench are
// in docs/BOARD-2.06.md; pins come from Waveshare's pin_config.h.
// Window mode: the game keeps drawing a 466x466 canvas (LCD_WIDTH/HEIGHT) and the
// flush shows its central 410 columns on the 410x502 glass (PANEL_W/H).

#define XPOWERS_CHIP_AXP2101

#define LCD_SDIO0 4
#define LCD_SDIO1 5
#define LCD_SDIO2 6
#define LCD_SDIO3 7
#define LCD_SCLK 11
#define LCD_CS 12
#define LCD_RESET 8
#define LCD_WIDTH 466          // the canvas the game draws in (design coordinates)
#define LCD_HEIGHT 466
#define PANEL_W 410            // the real glass
#define PANEL_H 502
#define PANEL_COL_OFFSET 22

// FT3168 touch over I2C (address 0x38; needs a reset pulse before first use)
#define IIC_SDA 15
#define IIC_SCL 14
#define TP_INT 38
#define TP_RESET 9

// ES8311 audio (pin order from the vendor sketch, still to be checked by ear)
#define I2S_MCK_IO 16
#define I2S_BCK_IO 41
#define I2S_DI_IO 42
#define I2S_WS_IO 45
#define I2S_DO_IO 40
#define PA 46

// TF slot: SDMMC 1-bit, same pins as the 1.75
#define SDMMC_CLK 2
#define SDMMC_CMD 1
#define SDMMC_DATA 3
#define SDMMC_CS 17
