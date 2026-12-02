#pragma once

#include <stddef.h>
#include "InfoNES_Types.h"

#define SCREENWIDTH  320
#define SCREENHEIGHT 240
#define FRAMEBUFFERISPOSSIBLE 0
#define HSTX 0

namespace Frens {
void *f_malloc(size_t size);
void f_free(void *ptr);
bool isPsramEnabled();
unsigned int GetAvailableMemory();
bool isFrameBufferUsed();
void getextensionfromfilename(const char *filename, char *extension, size_t size);
}