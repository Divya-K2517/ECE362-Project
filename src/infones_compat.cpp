#include "FrensHelpers.h"
#include "settings.h"

#include <cstdlib>
#include <cstring>

InfonesSettings settings{};

// this is all compatability functions to translate stuff 
// from our code to communicate with infoNES

void *Frens::f_malloc(size_t size)
{
    return std::malloc(size);
}

void Frens::f_free(void *ptr)
{
    std::free(ptr);
}

bool Frens::isPsramEnabled()
{
    return false;
}

unsigned int Frens::GetAvailableMemory()
{
    return 0;
}

bool Frens::isFrameBufferUsed()
{
    return false;
}

void Frens::getextensionfromfilename(
    const char *filename,
    char *extension,
    size_t size)
{
    if (extension == nullptr || size == 0) {
        return;
    }

    extension[0] = '\0';
    if (filename == nullptr) {
        return;
    }

    const char *base = filename;
    const char *slash = std::strrchr(filename, '/');
    const char *backslash = std::strrchr(filename, '\\');

    if (slash != nullptr && slash + 1 > base) {
        base = slash + 1;
    }
    if (backslash != nullptr && backslash + 1 > base) {
        base = backslash + 1;
    }

    const char *dot = std::strrchr(base, '.');
    if (dot == nullptr) {
        return;
    }

    ++dot;
    const size_t length = std::strlen(dot);
    const size_t copied = (length < size - 1) ? length : size - 1;

    std::memcpy(extension, dot, copied);
    extension[copied] = '\0';
}