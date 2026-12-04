#ifndef EEPROM_H
#define EEPROM_H

#include <stdio.h>
#include <stdlib.h>
#include "pico/stdlib.h"
#include <math.h>
#include <string.h>
#include "hardware/i2c.h"

void init_i2c(void);
void eeprom_write(uint16_t loc, const char* data, uint8_t len);
void eeprom_read(uint16_t loc, char data[], uint8_t len);
void write(int argc, char* argv[]);
void read(int argc, char* argv[]);
void save_volume(void);
void restore_volume(void);

#endif 
