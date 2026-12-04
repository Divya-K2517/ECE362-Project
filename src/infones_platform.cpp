#include "InfoNES.h"
#include "InfoNES_System.h"
#include "InfoNES_NSF.h"
#include "FrensHelpers.h"
#include "infones_api.h"
#include "ff.h"

extern "C" {
#include "tftDisplay.h"
#include "input.h"
#include "audio.h"
#include "eeprom.h"
}

#include <cstdio>
#include <cstring>
#include <cstdarg>

// using api for loading the rom into the emulator from buffer
extern "C" int infones_load_rom(const char *path)
{
    static bool initialized = false;

    if (path == nullptr || path[0] == '\0') {
        return -1;
    }

    if (!initialized) {
        InfoNES_SetRegion(INFONES_REGION_NTSC);
        InfoNES_Init();
        initialized = true;
    }

    return InfoNES_Load(path);
}

// Default NES NTSC palette in RGB565 (approximate, index 0 = black)
WORD NesPalette[64] = {
    0x0000, 0x0204, 0x0C14, 0x2424, 0x3A24, 0x4802, 0x4000, 0x3000,
    0x1800, 0x0008, 0x0014, 0x002C, 0x0038, 0x0030, 0x0000, 0x0000,
    0x6428, 0x044C, 0x145C, 0x2C6C, 0x446C, 0x5440, 0x4C18, 0x3808,
    0x2008, 0x0018, 0x0048, 0x0074, 0x007C, 0x0068, 0x0000, 0x0000,
    0xBC58, 0x2898, 0x4CA8, 0x64B8, 0x7C98, 0x8868, 0x7C38, 0x6410,
    0x4410, 0x0038, 0x0098, 0x00E8, 0x00D8, 0x00B8, 0x0000, 0x0000,
    0xFEB0, 0x68D0, 0x8CE0, 0xA4F0, 0xBCD0, 0xC890, 0xBC68, 0xA438,
    0x8438, 0x0078, 0x00D8, 0x00F8, 0x00E8, 0x00D8, 0x0000, 0x0000
};

// Framebuffer: one row per NES scanline (240 lines x 256 pixels, RGB565)
static uint16_t framebuf[TFT_FRAME_H][TFT_FRAME_W];

// Called before each scanline is rendered: redirect WorkLine to this row of the framebuffer
void InfoNES_PreDrawLine(int line)
{
    if (line >= 0 && line < TFT_FRAME_H) {
        InfoNES_SetLineBuffer(framebuf[line], TFT_FRAME_W);
    }
}

// Called after each scanline: nothing needed (we push the whole frame in LoadFrame)
void InfoNES_PostDrawLine(int /*line*/) {}

// Called once per frame after rendering: push the framebuffer to the TFT via DMA
int InfoNES_LoadFrame() {
    //using our tftDisplay function to send the framebuffer to the tft display
    tft_show_frame(framebuf);
    return 0;
}

// C-callable entry point for main.c: runs the emulator main loop (blocking)
extern "C" void infones_run(void)
{
    InfoNES_Main(INFONES_REGION_NTSC);
}

// Stub: no menu system on this platform
int InfoNES_Menu()
{
    return 0;
}

static uint8_t handle_volume_combo(uint8_t buttons)
{
    //will handle the volume up/down combo when select is held down
    //hold down select then press up or down then release select
    uint8_t btn_select = 1u << 2; //100
    uint8_t btn_up = 1u << 4; //10000
    uint8_t btn_down = 1u << 5; // 100000

    static uint8_t prev = 0;
    static bool dirty = false; // volume changed but not saved yet
    uint8_t pressed = buttons & ~prev; //buttons that are newly pressed, not pressed before
    prev = buttons; //update prev

    if (buttons & btn_select) {
        uint8_t v = get_volume(); //get the current volume
        if ((pressed & btn_up) && v < AUDIO_MAX_VOLUME) {
            set_volume(v + 1);
            dirty = true;
        }
        if ((pressed & btn_down) && v > 0) {
            set_volume(v - 1);
            dirty = true;
        }
        buttons &= ~(btn_up | btn_down); // hide from the game
    } else if (dirty) { //we have a new volume setting and select is released, so save it to eeprom
        save_volume();  //saves to eeprom                
        dirty = false;
    }
    return buttons;
}

// Stub: no gamepads connected; return empty state
void InfoNES_PadState(DWORD *pdwPad1, DWORD *pdwPad2, DWORD *pdwSystem)
{
    if (pdwPad1 != nullptr) {
        //handle volume up/down combo when select is held down, and return the rest of the buttons to the game
        *pdwPad1 = static_cast<DWORD>(handle_volume_combo(input_read()));
    }
    if (pdwPad2 != nullptr) {
        *pdwPad2 = 0;
    }
    if (pdwSystem != nullptr) {
        *pdwSystem = 0;
    }
}

static bool read_exact(FIL *file, void *buffer, UINT length)
{
    UINT bytes_read = 0;
    return f_read(file, buffer, length, &bytes_read) == 0 && bytes_read == length;
}

// clear mem on fail
static int fail_read(FIL *file, BYTE *prg, BYTE *chr, const char *filename) {
    f_close(file);
    Frens::f_free(prg);
    Frens::f_free(chr);
    std::printf("Could not read ROM: %s\n", filename);
    return -1;
}

// free memory after ending emulator
void InfoNES_ReleaseRom()
{
    Frens::f_free(ROM);
    Frens::f_free(VROM);
    ROM = nullptr;
    VROM = nullptr;
}

// how infones sends info
void InfoNES_MessageBox(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    std::vprintf(format, args);
    va_end(args);
}

// if infones encounters an error
void InfoNES_Error(const char *format, ...)
{
    std::printf("InfoNES error: ");
    va_list args;
    va_start(args, format);
    std::vprintf(format, args);
    va_end(args);
    std::printf("\n");
}

// reads the rom and sets all the things that infones needs
int InfoNES_ReadRom(const char *filename)
{
    if (filename == nullptr || filename[0] == '\0') {
        return -1;
    }

    FIL file{};
    FRESULT result = f_open(&file, filename, FA_READ);
    if (result != FR_OK) {
        std::printf("Cannot open ROM: %s\n", filename);
        return -1;
    }

    BYTE *prg = nullptr;
    BYTE *chr = nullptr;

    if (!read_exact(&file, &NesHeader, sizeof(NesHeader))) {
        return fail_read(&file, prg, chr, filename);
    }

    if (SRAM == nullptr || NesHeader.byRomSize == 0) {
        return fail_read(&file, prg, chr, filename);
    }

    std::memset(SRAM, 0, SRAM_SIZE);

    const size_t prg_size =
        static_cast<size_t>(NesHeader.byRomSize) * 0x4000u;
    const size_t chr_size =
        static_cast<size_t>(NesHeader.byVRomSize) * 0x2000u;

    prg = static_cast<BYTE *>(Frens::f_malloc(prg_size));
    if (prg == nullptr || !read_exact(&file, prg, static_cast<UINT>(prg_size))) {
        return fail_read(&file, prg, chr, filename);
    }

    if (chr_size != 0) {
        chr = static_cast<BYTE *>(Frens::f_malloc(chr_size));
        if (chr == nullptr ||
            !read_exact(&file, chr, static_cast<UINT>(chr_size))) {
            return fail_read(&file, prg, chr, filename);
        }
    }

    result = f_close(&file);
    if (result != FR_OK) {
        Frens::f_free(prg);
        Frens::f_free(chr);
        std::printf("Could not finish reading ROM: %s\n", filename);
        return -1;
    }

    ROM = prg;
    VROM = chr;
    IsFDS = false;
    IsNSF = false;
    return 0;
}