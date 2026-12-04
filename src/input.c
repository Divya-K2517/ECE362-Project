#include "input.h"
#include "hardware/adc.h"
#include "stdio.h"

#define INPUT_CHANNELS 8

// buttons currently are defined as:
// 40: bits 0-1 are A, B
// 41: bits 2-3 are Select, Start
// 42: bits 4-5 are Up, Down
// 43: bits 6-7 are Left, Right

static const uint8_t input_gpio[INPUT_CHANNELS] = {39, 40, 41, 42, 43, 44, 45, 46};

void input_init(void)
{
    for (int i = 0; i < INPUT_CHANNELS; i++) {
        gpio_init(input_gpio[i]);
        gpio_set_dir(input_gpio[i], false);
    }
}

uint8_t input_read(void)
{
    uint8_t buttons = 0;

    for (int channel = 0; channel < INPUT_CHANNELS; channel++) {
        uint8_t state = gpio_get(input_gpio[channel]);

        if (!state) {
            buttons |= 1u << (channel);
        }
    }

    

    return buttons;
}