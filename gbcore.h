#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "board.h"

#if HAS_SD

bool gbCoreBegin();
void gbCoreEnd();
void gbCoreRunFrame();
void gbCoreRunFrames(int n);
void gbCoreSetKeys(uint8_t pressedMask);
uint8_t gbCoreTouchKeys(int16_t x, int16_t y);
const uint16_t *gbCoreFramebuffer();
int gbCoreFbWidth();
int gbCoreFbHeight();
int gbCoreFbX();
int gbCoreFbY();

#endif