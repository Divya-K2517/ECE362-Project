#include "eeprom.h"
#include "audio.h"

//////////////////////////////////////////////////////////////////////////////

#define I2C_SDA 4
#define I2C_SCL 5
#define EEPROM_INADDR 0x000
#define DEFAULT_V 50;

#if (I2C_SDA == 0) || (I2C_SCL == 0)
#error "Error: Set your I2C_SDA and I2C_SCL pins at the top of main.c."
#endif

// If you use different A2-A0 pin values, change EEPROM_ADDR accordingly.
// 0x50 requires that A2-A0 are all 0.
#define EEPROM_ADDR 0x50

//////////////////////////////////////////////////////////////////////////////

void init_i2c() {
    i2c_init(i2c0, 100000);
    gpio_set_function(I2C_SDA, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(I2C_SDA);
    gpio_pull_up(I2C_SCL);
}


void eeprom_write(uint16_t loc, const char* data, uint8_t len) {
    // Validate memory address and data length
    if (loc >= 4096 || len > 32 || loc + len > 4096) {
        printf("Invalid EEPROM address or length\n");
        return;
    }

    // Prevent crossing a 32-byte page boundary
    if ((loc % 32) + len > 32) {
        printf("EEPROM page boundary exceeded\n");
        return;
    }

    // Two address bytes + up to 32 data bytes
    uint8_t buffer[34];

    // High byte of memory address
    buffer[0] = (loc >> 8) & 0xFF;

    // Low byte of memory address
    buffer[1] = loc & 0xFF;

    // Copy data into transmission buffer
    memcpy(&buffer[2], data, len);

    // Transmit address and data
    int result = i2c_write_timeout_us(i2c0, EEPROM_ADDR, buffer, len + 2, false, 10000);

    if (result != len + 2) {
        printf("EEPROM write failed: %d\n", result);
        return;
    }

    // Wait for the internal EEPROM write cycle
    if (len > 0) {
        sleep_ms(5);
    }

    printf("EEPROM write successful\n");
}

void eeprom_read(uint16_t loc, char data[], uint8_t len) {
    if (loc >= 4096 || len == 0 || len > 32 || loc + len > 4096) {
        printf("Invalid EEPROM address or length\n");
        return;
    }

    // Prepare memory address
    uint8_t buffer[2];

    buffer[0] = (loc >> 8) & 0xFF;
    buffer[1] = loc & 0xFF;

    // Set the EEPROM internal address pointer
    int result = i2c_write_timeout_us(i2c0, EEPROM_ADDR, buffer, 2, true, 10000);

    if (result != 2) {
        printf("EEPROM address write failed: %d\n", result);
        return;
    }

    // Read data from the specified address
    result = i2c_read_timeout_us(i2c0, EEPROM_ADDR, (uint8_t *)data, len, false, 10000);

    if (result != len) {
        printf("EEPROM read failed: %d\n", result);
        return;
    }

    printf("EEPROM read successful\n");
}

void save_volume(void){
    uint8_t volume = get_volume();
    eeprom_write(EEPROM_INADDR, (const char *)&volume, 1);
    printf("Save volume: %u\r\n", (unsigned)volume);
}

void restore_volume(void){
    uint8_t volume = 0xFF;
    eeprom_read(EEPROM_INADDR, (char *)&volume, 1);
    if(volume > AUDIO_MAX_VOLUME){
        printf("Invlaid stored value; Using Default\r\n");
        volume = DEFAULT_V;
    }
    set_volume(volume);

    printf("Stored volume: %u\r\n", (unsigned)volume);
}

//////////////////////////////////////////////////////////////////////////////

// Provided for you.

void write(int argc, char* argv[]) {
    if (argc < 3) {
        printf("Usage: write <addr> <data>\n");
        printf("Ensure the address is a hexadecimal number.  No need to include 0x.\n");
        return;
    }
    uint32_t addr = strtol(argv[1], NULL, 16); 
    // concatenate all args from argv[2], until empty string is found, to a string
    char data[32] = "";
    int i = 0;
    int j = 2;
    // Concatenate all args from argv[2] onwards into data, separated by spaces
    for (j = 2; j < argc && i < 32; j++) {
        int arg_len = strlen(argv[j]);
        int copy_len = (i + arg_len < 32) ? arg_len : (32 - i);
        strncpy(&data[i], argv[j], copy_len);
        i += copy_len;
        if (j < argc - 1 && i < 32) {
            data[i++] = ' ';
        }
    }
    data[i] = '\0';
    // ensure addr is a multiple of 32
    if ((addr % 32) != 0) {
        printf("Address 0x%lx is not evenly divisible by 32 (0x20).  Your address must be a hexadecimal value.\n", addr);
        return;
    }
    int msglen = strlen(data);
    if (msglen > 32) {
        printf("Data is too long. Max length is 32.\n");
        return;
    }
    else {
        // pad with spaces so it overwrites the entire 32 bytes
        for (int k = msglen; k < 31; k++) {
            data[k] = ' ';
        }
        data[31] = '\0';
    }
    printf("Writing to address 0x%lx: %s\n", addr, data);
    eeprom_write(addr, data, 32);
}

void read(int argc, char* argv[]) {
    if (argc != 2) {
        printf("Usage: read <addr>\n");
        printf("Ensure the address is a hexadecimal number.  No need to include 0x.\n");
        return;
    }
    uint32_t addr = strtol(argv[1], NULL, 16); 
    char data[32];
    // ensure addr is a multiple of 32
    if ((addr % 32) != 0) {
        printf("Address 0x%lx is not evenly divisible by 32 (0x20).  Your address must be a hexadecimal value.\n", addr);
        return;
    }
    eeprom_read(addr, data, 32);
    printf("String at address 0x%lx: %s\r\n", addr, data);
}

// //////////////////////////////////////////////////////////////////////////////

// // Copy in your UART functions from STEP4/5 of the UART lab into uart.c, 
// // NOT main.c (this file)!
// // These function signatures must not be replaced unless you want warnings!

// void init_uart();
// void init_uart_irq();

// //////////////////////////////////////////////////////////////////////////////
