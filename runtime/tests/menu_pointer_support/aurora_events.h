#pragma once

#include "menu_pointer.h"

float MkwPictureAspect();
struct MkwCanvas {
    float halfWidth;
    float halfHeight;
};
MkwCanvas MkwShownCanvas(bool inRace);
