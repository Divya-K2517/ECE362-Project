#include "pico/stdlib.h"
#include "tftDisplay.h"

void init_uart(void);
void init_uart_irq(void);
void init_sdcard_io(void);
void command_shell(void);

void test_tftDisplay() {
    tft_init();
    tft_fill(0xFFFF); // Fill the screen with white
    sleep_ms(1000);
    tft_color_bars(); // Display color bars
}

int main() {
    init_uart();
    init_uart_irq();
    init_sdcard_io();

    test_tftDisplay();
    command_shell();

    while (true) { //keep the program running to maintain the display
        tight_loop_contents();
    }
}