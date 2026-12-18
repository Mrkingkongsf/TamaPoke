#pragma once
#include <stdint.h>
class Arduino_GFX;
class Pet;

void battleScreenDraw(Arduino_GFX *gfx, Pet &pet);
bool battleScreenTap(int16_t x, int16_t y, Pet &pet);
void drawBattleSprites();
float deviceTilt();
void imuTiltReset();
void saveWildBiome();
extern uint8_t wildBiome;
extern int16_t walkFingerX;
extern bool imuOk;