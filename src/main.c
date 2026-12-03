#include "pico/stdlib.h"
#include <stdio.h>
#include "tftDisplay.h"
#include "infones_api.h"
#include "input.h"

void init_uart(void);
void init_uart_irq(void);
void init_sdcard_io(void);
void command_shell(void);

extern void infones_run(void);



int main() {
    init_uart();
    init_uart_irq();
    init_sdcard_io();
    input_init();
    tft_init();

    if (infones_load_rom("0:/game.nes") != 0) {
        printf("Failed to load ROM\n");
    } else {
        infones_run(); // maybe try InfoNES_Cycle(); if not working, directly starts up emu cycle
    }

    command_shell(); //needed for command usage

    while (true) { //keep the program running to maintain the display
        tight_loop_contents();
    }
}