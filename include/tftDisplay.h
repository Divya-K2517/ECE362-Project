#pragma once
#include <stdint.h>
#include <stddef.h>
#include "hardware/spi.h"
 
// ---- TODO: change these to match how you actually wired the TFT ----
// All five must be pins the Proton board exposes. SCK and MOSI must be
// valid pins for the SPI instance chosen below (check the RP2350B pin table).
#define TFT_SPI   spi1  // SPI instance to use
#define TFT_SCK   30   // module pin "SCK"
#define TFT_MOSI  31   // spi TX pin, module pin "MOSI" (named as tx in the Proton pinout), tx is the data line for SPI
#define TFT_CS    29   // module pin "CS" (named as CSn in the Proton pinout)
//dc and rst pins chosen to be 28 and 27, but can be any GPIO pins on the Proton board
#define TFT_DC    28   // module pin "DC/RS"
#define TFT_RST   27   // module pin "RESET"
// Backlight (module pin "LED"): tie to 3.3V for now.

//pin connections between the TFT display and the Proton board:
    //VCC - 3.3V
    //GND - GND
    //CS - GPIO29
    //RESET - GPIO27
    //DC/RS - GPIO28
    //SDI(MOSI) - GPIO31
    //SCK - GPIO30
    //LED - 3.3V
    //all others left unconnected

//height and width of the tft display in pixels
#define TFT_W 320
#define TFT_H 240
 
//the NES picture is 256x240, centered horizontally on the 320 px wide
//panel, leaving 32 px black borders on the left and right.
#define TFT_FRAME_W  256
#define TFT_FRAME_H  240
#define TFT_FRAME_X0 ((TFT_W - TFT_FRAME_W) / 2)   // 32

//SPI clock. the RP2350 can do up to clk_peri/2 (75 MHz at the default 150 MHz).
//the ILI9341 datasheet only guarantees ~10 MHz for writes, but ~40 MHz works
//with short wires on most modules. if you see garbage/sparkles, lower this
//(try 25 MHz, then 10 MHz). the real rate is rounded down to clk_peri/(even n).
#ifndef TFT_BAUD
#define TFT_BAUD (40 * 1000 * 1000)
#endif

//MADCTL value: 0x28 = landscape + BGR color order. if the image is mirrored,
//flip the MX (0x40) / MY (0x80) bits. if red and blue are swapped, toggle 0x08.
#ifndef TFT_MADCTL
#define TFT_MADCTL 0x28
#endif

//convert 8-bit RGB values to 16-bit RGB565 format
static inline uint16_t tft_rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

void tft_init(void);

//to send a frame:
//call tft_begin_frame() to set the window and pull CS low
//call tft_acquire_line() to get a pointer to a TFT_W-pixel buffer
//fill the buffer with pixel data (in RGB565 format) 
//call tft_push_line() to queue the line for DMA transfer
//repeat steps 2-4 for each line of the frame (TFT_FRAME_H lines total)
//call tft_end_frame() to wait for the DMA transfer to complete and pull CS high
void      tft_begin_frame(void);             //window = 256x240 centered, CS low
uint16_t *tft_acquire_line(void);            //returns a free TFT_W-pixel buffer
void      tft_push_line(const uint16_t *px); //queue TFT_FRAME_W pixels via DMA
void      tft_end_frame(void);               //wait for DMA + SPI, CS high

//blit a full TFT_FRAME_H x TFT_FRAME_W RGB565 framebuffer to the panel
//(sets the window once, then streams each row via DMA)
void tft_show_frame(const uint16_t fb[TFT_FRAME_H][TFT_FRAME_W]);

//to send a single pixel to the TFT display, call tft_set_window() to set the address window, then call write_data() to send the pixel data
void tft_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
void tft_fill(uint16_t color);
void tft_color_bars(void);
 

//testing functions
void test_tftDisplay();