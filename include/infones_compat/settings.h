#pragma once

struct InfonesSettings {
    struct {
        int autoSwapFDS;
        int autoInsertDiskA;
        int removeSpriteLimit;
    } flags;
};

extern InfonesSettings settings;