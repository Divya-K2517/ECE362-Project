#ifndef SDCARD_IO_H
#define SDCARD_IO_H

void init_spi_sdcard(void);
void init_sdcard_io(void);
void enable_sdcard(void);
void disable_sdcard(void);
void sdcard_io_high_speed(void);

#endif