#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "hardware/gpio.h"
#include "hardware/dma.h"
#include "tftDisplay.h"


//notes: 
//using SPI1
//on Proton pins are:
    //SPI 1 SCK - gpio30
    //SPI 1 CSn - gpio 29
    //SPI 1 TX - gpio 31
//https://ece362-purdue.github.io/proton-labs/assets/kit-components/ILI9341_Datasheet.pdf


#define TFT_BAUD (10 * 1000 * 1000) 
//baud rate for the SPI peripheral, 10 MHz
//baud rate is the speed at which data is snt over SPI bus


//cs is the chip select pin on the tft (active low)
//defining two inline functions to set the cs pin low and high
static inline void cs_low(void)  { gpio_put(TFT_CS, 0); }
static inline void cs_high(void) { gpio_put(TFT_CS, 1); }

static int dma_chan = -1;               //claimed in tft_init
static dma_channel_config dma_cfg;      //16-bit, read increments, paced by SPI TX

//two scanline buffers, DMA reads one while the CPU fills the other.
static uint16_t linebuf[2][TFT_W];
static int cur_buf = 0; //index of the buffer that is safe to write

//block until the DMA channel has handed every word to the SPI FIFO
static inline void dma_wait(void) {
    if (dma_chan >= 0) { //is dma_chan >= 0, then it is valid
        dma_channel_wait_for_finish_blocking(dma_chan);
    }
}

//block until the DMA is done AND the SPI shift register has finished the last bit
static inline void spi_drain(void) {
    dma_wait(); 
    while (spi_is_busy(TFT_SPI)) {
        //while spi is busy, do nothing (wait for the SPI to finish sending data)
        tight_loop_contents();
    }
}

static void write_cmd(uint8_t cmd) {
    //will write a command to the tft display
    //ex. tell it to set the address window, or fill the screen with a color

    //DC is the data/command pin on the tft, low = command, high = data
    gpio_put(TFT_DC, 0); 
    cs_low(); //chip select is active low, so set it low to select the tft
    spi_write_blocking(TFT_SPI, &cmd, 1); //write the command to the tft over SPI
    cs_high(); //deselect the tft by setting chip select high
}

static void write_data(const uint8_t *data, size_t len) {
    //will write data to the tft display

    //DC is the data/command pin on the tft, low = command, high = data
    gpio_put(TFT_DC, 1); 
    cs_low();
    spi_write_blocking(TFT_SPI, data, len);
    cs_high();
}

static void cmd_with_data(uint8_t cmd, const uint8_t *data, size_t len) {
    //will write a command followed by data to the tft display
    write_cmd(cmd);
    if (len) {
        write_data(data, len);
    }
}

//start a DMA transfer of n 16-bit pixels
//waits first for the previous transfer, so the SPI FIFO is never overrun and
//the stream stays gapless (the FIFO still holds data while we set up the next
//transfer, so there is no pause between lines on the wire)
static void dma_send_pixels(const uint16_t *px, size_t n) {
    dma_wait(); //wait for channel to finish previous transfer
    dma_channel_configure(dma_chan, &dma_cfg,
                          &spi_get_hw(TFT_SPI)->dr, //write address: SPI data register
                          px,                       //read address: the pixels
                          n,                        //number of 16-bit transfers
                          true);                    //start now
}

//switch the SPI between 8-bit (commands) and 16-bit (pixels) frames.
//the SPI must be idle first, otherwise the last byte could be cut off.
static void spi_to_8bit(void)  { 
    spi_set_format(TFT_SPI, 8,  SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST); 
}
static void spi_to_16bit(void) { 
    spi_set_format(TFT_SPI, 16, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST); 
}

void tft_init(void) {
    //initialize the SPI peripheral and the GPIO pins for the TFT display
    spi_init(TFT_SPI, TFT_BAUD);
    spi_set_format(TFT_SPI, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
    gpio_set_function(TFT_SCK, GPIO_FUNC_SPI);
    gpio_set_function(TFT_MOSI, GPIO_FUNC_SPI);
 
    //initialize the GPIO pins for the TFT display
    gpio_init(TFT_CS); 
    gpio_init(TFT_DC);  
    gpio_init(TFT_RST); 
    //set as output for the chip select, data/command, and reset pins
    gpio_set_dir(TFT_CS, GPIO_OUT); 
    gpio_set_dir(TFT_DC, GPIO_OUT); 
    gpio_set_dir(TFT_RST, GPIO_OUT); 
    //set the initial state of the pins to their inactive states (cs high, dc low, rst high)
    gpio_put(TFT_CS, 1);
    gpio_put(TFT_DC, 0);
    gpio_put(TFT_RST, 1);

    //claim a free DMA channel (does not collide with channels other code claims)
    //and set up its fixed configuration. only the addresses/count change per line.
    dma_chan = dma_claim_unused_channel(true);
    dma_cfg = dma_channel_get_default_config(dma_chan);
    channel_config_set_transfer_data_size(&dma_cfg, DMA_SIZE_16); //one pixel per transfer
    channel_config_set_read_increment(&dma_cfg, true);            //walk through the line buffer
    channel_config_set_write_increment(&dma_cfg, false);          //always write to SPI DR
    channel_config_set_dreq(&dma_cfg, spi_get_dreq(TFT_SPI, true)); //paced by SPI TX FIFO

    //reset the tft display by pulling the reset pin low for 20 ms, then high for 150 ms
    //reset pin is active low
    gpio_put(TFT_RST, 0); 
    sleep_ms(20);
    gpio_put(TFT_RST, 1); 
    sleep_ms(150);
    
    //send the software reset command (0x01) to the tft display, then wait 150 ms
    write_cmd(0x01);
    sleep_ms(150);  
    write_cmd(0x11);
    sleep_ms(120);
    
    //section 8.2.33
    //pixfmt = pixel format, 0x55 = 16 bits per pixel (RGB565)
    //0x55 is the COLMOD value from the datasheet: 0101_0101, which means 16 bits per pixel (RGB565)
    uint8_t pixfmt = 0x55;
    //0x3A is the COLMOD command, which sets the pixel format for the display. The second argument is a pointer to the data to send (in this case, the pixfmt variable), and the third argument is the number of bytes to send (1 byte)
    cmd_with_data(0x3A, &pixfmt, 1); 
    
    //section 8.2.29
    //0x36 is the MADCTL command, which sets the memory access control for the display (allows you to change the orientation of the display)
    //0x28 is the MADCTL value from the datasheet: 0010_1000, which means landscape orientation and BGR color order
    uint8_t madctl = 0x28;
    cmd_with_data(0x36, &madctl, 1);
 
    //0x29 is the command to turn on the display (section 8.2.19)
    write_cmd(0x29); 
    sleep_ms(20);

    tft_fill(0x0000); //fill screen with black
}


//sets the address window for the tft display, which is the area of the screen that will be updated when writing pixel data
//ex. if you want to fill the entire screen with a color, you would set the window to (0, 0, TFT_W-1, TFT_H-1)
static void begin_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
    uint8_t col[4] = { x0 >> 8, x0 & 0xFF, x1 >> 8, x1 & 0xFF };
    uint8_t row[4] = { y0 >> 8, y0 & 0xFF, y1 >> 8, y1 & 0xFF };

    cmd_with_data(0x2A, col, 4); //column address set
    cmd_with_data(0x2B, row, 4); //row (page) address set
    write_cmd(0x2C);             //memory write: pixel data follows

    //pixel data from here on: DC high, CS held low for the whole frame
    gpio_put(TFT_DC, 1);
    spi_to_16bit();
    cs_low();
}

//finishes a pixel stream: wait for the last bit to leave, release CS, go back to 8-bit
static void end_window(void) {
    spi_drain();
    cs_high();
    spi_to_8bit();
}

void tft_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
    //will set the address window for the tft display, which is the area of the screen that will be updated when writing pixel data
    //ex. if you want to fill the entire screen with a color, you would set the window to (0, 0, TFT_W-1, TFT_H-1)
    //or if you want to decrease the area of the screen that will be updated, you would set the window to a smaller rectangle within the screen
    
    //x0 and x1 are the starting and ending x coordinates of the window, y0 and y1 are the starting and ending y coordinates of the window
    uint8_t col[4] = { x0 >> 8, x0 & 0xFF, x1 >> 8, x1 & 0xFF }; //fill the col array with the high and low bytes of x0 and x1
    uint8_t row[4] = { y0 >> 8, y0 & 0xFF, y1 >> 8, y1 & 0xFF };

    //0x2A is the command to set the column addr
    //0x2B is the command to set the row addr
    cmd_with_data(0x2A, col, 4); //send col data to tft display, 4 bytes (2 bytes for x0, 2 bytes for x1)
    cmd_with_data(0x2B, row, 4);
    write_cmd(0x2C);  //0x2C is the command to write to RAM (start writing pixel data to the display)
}

void tft_begin_frame(void) {
    //set the window ONCE per frame: 256x240, centered 
    //panel auto-wraps to the next row, so we just stream 240 lines back to back.
    cur_buf = 0; //the buffer that is safe to write to is the first buffer (index 0)
    begin_window(TFT_FRAME_X0, 0, TFT_FRAME_X0 + TFT_FRAME_W - 1, TFT_FRAME_H - 1);
}

uint16_t *tft_acquire_line(void) {
    //the buffer not being read by the DMA. tft_push_line flips cur_buf, and it
    //always waits for the previous transfer first, so the other buffer's
    //transfer has already completed by the time it comes back here
    return linebuf[cur_buf];
}

void tft_push_line(const uint16_t *px) {
    //queue one 256 pixel line
    //the DMA sends it in the background while the caller renders the next line
    //if px is one of our buffers (from tft_acquire_line), flip to the other one
    dma_send_pixels(px, TFT_FRAME_W);
    if (px == linebuf[cur_buf]) {
        cur_buf ^= 1;
    }
}

void tft_end_frame(void) {
    //wait for the last line to be fully shifted out, then deselect the panel
    end_window();
}

void tft_show_frame(const uint16_t fb[TFT_FRAME_H][TFT_FRAME_W]) {
    //set the window once, then stream each row of the framebuffer via DMA
    tft_begin_frame();
    for (int y = 0; y < TFT_FRAME_H; y++) {
        uint16_t *line = tft_acquire_line();
        for (int x = 0; x < TFT_FRAME_W; x++) {
            line[x] = fb[y][x];
        }
        tft_push_line(line);
    }
    tft_end_frame();
}

static void send_lines(const uint8_t *line, size_t line_bytes, int lines) {
    //will send a number of lines of pixel data to the tft display
    gpio_put(TFT_DC, 1); //set the data/command pin high to indicate that we are sending data (pixel data)
    cs_low(); //set the chip select pin low to select the tft display
    for (int i = 0; i < lines; i++) { 
        //send a line of pixel data to the tft display over SPI
        spi_write_blocking(TFT_SPI, line, line_bytes);
    }
    cs_high(); //set chip select back to inactive
}

void tft_fill(uint16_t color) {
    //fill the entire tft display with a single color  
    uint16_t *line = linebuf[0]; 

    //for each pixel in the line buffer, set it to the color we want to fill the screen with
    for (int x = 0; x < TFT_W; x++) {
        line[x] = color;
    }
    begin_window(0, 0, TFT_W - 1, TFT_H - 1);
    for (int y = 0; y < TFT_H; y++) {
        dma_send_pixels(line, TFT_W);
    }
    end_window();
}

void tft_color_bars(void) {
    //fill the entire tft display with 8 vertical color bars
    static const uint16_t colors[8] = {
        0xFFFF, 0xFFE0, 0x07FF, 0x07E0, 0xF81F, 0xF800, 0x001F, 0x0000
    };  // white, yellow, cyan, green, magenta, red, blue, black
    uint16_t *line = linebuf[0];
    for (int x = 0; x < TFT_W; x++) {
        line[x] = colors[x / (TFT_W / 8)];
    }
    begin_window(0, 0, TFT_W - 1, TFT_H - 1);
    for (int y = 0; y < TFT_H; y++) {
        dma_send_pixels(line, TFT_W);
    }
    end_window();
}

void test_tftDisplay() {
    
    tft_init();
    uint32_t t0 = time_us_32(); int n = 0;

    //draw a gradient with a 1 pixel white outline and red stripes that move across the screen
    for (uint32_t f = 0; ; f++) { //for each frame
        tft_begin_frame();

        //for each horizontal line of the fram
        for (int y = 0; y < TFT_FRAME_H; y++) {
            //accquire a buffer(which is a pointer to a 320 pixel line) to fill with pixel data
            uint16_t *l = tft_acquire_line(); 
            //for each pixel in the line
            for (int x = 0; x < TFT_FRAME_W; x++) {
                //if we are on the edge of the frame, make it white
                if (x == 0 || x == TFT_FRAME_W-1 || y == 0 || y == TFT_FRAME_H-1) {
                    l[x] = 0xFFFF;                         // 1 px white outline
                } else if (((x - f*2) & 0x3F) < 4) { //if the pixel is within 4 pixels of the moving red stripe, make it red
                    l[x] = 0xF800;                         // moving red stripes
                } else { //otherwise, make it a gradient based on the x and y coordinates
                    //tft_rgb565 converts 8bit to 16 bit RGB565 format
                    l[x] = tft_rgb565(x, y, 128);          // gradient
                }
            }
            tft_push_line(l); //queue the line for DMA transfer
        }
        tft_end_frame();
    }
}