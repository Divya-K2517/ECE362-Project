#include "pico/stdlib.h"
#include <stdio.h>
#include "tftDisplay.h"
#include "infones_api.h"
#include "input.h"
#include "eeprom.h"
#include "ff.h"
#include "audio.h"

void init_uart(void);
void init_uart_irq(void);
void init_sdcard_io(void);
void command_shell(void);

extern void infones_run(void);
extern FATFS fs_storage;



int main() {
    init_uart();
    init_uart_irq();
    init_sdcard_io();
    input_init();    
    init_i2c();

    set_volume(5);
    save_volume();

    //set_volume(12);
    printf("Current volume: %u\r\n", (unsigned)get_volume());

    restore_volume();

    tft_init();
    printf("Starting Emulator...\r\n");
    printf("Mounting sd Card...\r\n");
    FRESULT res = f_mount(&fs_storage, "0", 1);

    if(res != FR_OK){
        printf("sd card mount failed\r\n");
    }
    printf("SD card mounted successfully\r\n");
    printf("Starting GAME!\r\n");
    if (infones_load_rom("0:/FROM_B~5.NES") != 0) {
        printf("Failed to load ROM\r\n");
    } else {
        infones_run(); // maybe try InfoNES_Cycle(); if not working, directly starts up emu cycle
    }

    //command_shell(); //needed for command usage

    // eeprom_write(0x20, "Hello, EEPROM!", 14);
    // char data[32];
    // eeprom_read(0x20, data, 32);
    // printf("Data read from EEPROM: %s\n", data);

    while (true) { //keep the program running to maintain the display
        tight_loop_contents();
    }
}