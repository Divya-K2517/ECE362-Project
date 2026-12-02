#include "InfoNES.h"
#include "InfoNES_System.h"
#include "InfoNES_NSF.h"
#include "FrensHelpers.h"
#include "infones_api.h"
#include "ff.h"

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

WORD NesPalette[64] = {}; // placeholder until palette work.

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