#include "gbcore.h"
#include "sdmon.h"
#include "pin_config.h"
#include <Arduino.h>
#include <string.h>

#if HAS_SD

// peanut_gb.h redefines LCD_WIDTH/LCD_HEIGHT as the Game Boy panel (160x144).
static const int GB_PANEL_W = LCD_WIDTH;
static const int GB_PANEL_H = LCD_HEIGHT;

#define PEANUT_GB_H_INTERNAL
#define ENABLE_LCD 1
#define ENABLE_SOUND 0
#include "third_party/peanut_gb.h"

static const uint16_t GB_PAL[4] = {0xFFFF, 0xAD75, 0x528A, 0x0000};
static const char *ROM_PATHS[] = {"/yellow.gb", "/yellow.gbc", "/pokemon.gb"};

static const int GB_FB_W = 320;
static const int GB_FB_H = 288;
static const int GB_FB_X = (GB_PANEL_W - GB_FB_W) / 2;
static const int GB_FB_Y = 64;

static struct gb_s gb;
static uint8_t *rom = nullptr;
static uint32_t romSize = 0;
static uint8_t *cartRam = nullptr;
static size_t cartRamSize = 0;
static uint16_t *framebuffer = nullptr;
static char savPath[20] = "/yellow.sav";
static uint32_t lastSavMs = 0;
static bool active = false;

static uint8_t gbRomRead(struct gb_s *g, const uint_fast32_t addr) {
  (void)g;
  if (!rom || addr >= romSize) return 0xFF;
  return rom[addr];
}

static uint8_t gbCartRamRead(struct gb_s *g, const uint_fast32_t addr) {
  (void)g;
  if (!cartRam || addr >= cartRamSize) return 0xFF;
  return cartRam[addr];
}

static void gbCartRamWrite(struct gb_s *g, const uint_fast32_t addr, const uint8_t val) {
  (void)g;
  if (!cartRam || addr >= cartRamSize) return;
  cartRam[addr] = val;
}

static void gbOnError(struct gb_s *g, const enum gb_error_e err, const uint16_t addr) {
  (void)g;
  Serial.printf("GB err %d @ 0x%04X\n", (int)err, addr);
}

static void gbDrawLine(struct gb_s *g, const uint8_t *pixels, const uint_fast8_t line) {
  (void)g;
  if (line >= 144 || !framebuffer) return;
  const int y0 = line * 2;
  uint16_t *row0 = framebuffer + y0 * GB_FB_W;
  uint16_t *row1 = row0 + GB_FB_W;
  for (int x = 0; x < 160; x++) {
    uint16_t c = GB_PAL[pixels[x] & 3];
    int x2 = x * 2;
    row0[x2] = row0[x2 + 1] = row1[x2] = row1[x2 + 1] = c;
  }
}

static bool gbLoadRomFromSd() {
  for (unsigned i = 0; i < sizeof(ROM_PATHS) / sizeof(ROM_PATHS[0]); i++) {
    if (sdReadFile(ROM_PATHS[i], &rom, &romSize, 4 * 1024 * 1024)) {
      snprintf(savPath, sizeof(savPath), "%s", i < 2 ? "/yellow.sav" : "/pokemon.sav");
      Serial.printf("GB: ROM %s (%u KB)\n", ROM_PATHS[i], romSize / 1024);
      return true;
    }
  }
  return false;
}

static bool gbAllocCartRam() {
  size_t need = 0x8000;
  if (gb_get_save_size_s(&gb, &need) == 0 && need > 0) {
    if (need > 0x8000) need = 0x8000;
  } else {
    need = 0x8000;
  }
  if (cartRam && cartRamSize != need) {
    free(cartRam);
    cartRam = nullptr;
  }
  if (!cartRam) {
    cartRam = (uint8_t *)ps_malloc(need);
    if (!cartRam) return false;
    cartRamSize = need;
  }
  memset(cartRam, 0, need);
  return true;
}

static void gbLoadSav() {
  if (!cartRam) return;
  uint8_t *sav = nullptr;
  uint32_t n = 0;
  if (sdReadFile(savPath, &sav, &n, cartRamSize) && n > 0) {
    memcpy(cartRam, sav, n < cartRamSize ? n : cartRamSize);
    Serial.printf("GB: sav cargado (%u bytes)\n", (unsigned)n);
  }
  if (sav) free(sav);
}

static void gbSaveSav() {
  if (!cartRam || !cartRamSize) return;
  if (sdWriteFile(savPath, cartRam, (uint32_t)cartRamSize))
    Serial.printf("GB: sav guardado en %s\n", savPath);
  else
    Serial.println("GB: no se pudo escribir sav");
}

void gbCoreEnd() {
  if (active) gbSaveSav();
  active = false;
  if (rom) {
    free(rom);
    rom = nullptr;
  }
  romSize = 0;
  if (cartRam) {
    free(cartRam);
    cartRam = nullptr;
  }
  cartRamSize = 0;
  // the 320x288 RGB565 framebuffer (~184 KB PSRAM) used to stay allocated after
  // leaving GB PLAY; gbCoreBegin allocates it again when needed
  if (framebuffer) {
    free(framebuffer);
    framebuffer = nullptr;
  }
}

bool gbCoreBegin() {
  if (!sdReady) return false;
  if (!gbLoadRomFromSd()) return false;

  enum gb_init_error_e err = gb_init(&gb, gbRomRead, gbCartRamRead, gbCartRamWrite, gbOnError, nullptr);
  if (err != GB_INIT_NO_ERROR) {
    Serial.printf("GB: gb_init fallo (%d)\n", (int)err);
    if (rom) {
      free(rom);
      rom = nullptr;
    }
    return false;
  }
  gb_init_lcd(&gb, gbDrawLine);
  if (!framebuffer)
    framebuffer = (uint16_t *)ps_malloc(GB_FB_W * GB_FB_H * sizeof(uint16_t));
  if (!framebuffer || !gbAllocCartRam()) {
    gbCoreEnd();
    return false;
  }
  gbLoadSav();
  gb.direct.joypad = 0xFF;
  lastSavMs = millis();
  active = true;
  char title[20];
  gb_get_rom_name(&gb, title);
  Serial.printf("GB PLAY: «%s». Espera ROM en /yellow.gb (raiz SD); sav en %s\n", title, savPath);
  Serial.println("GB: sube la ROM con «PUT /yellow.gb <bytes>» por USB o copiala a la raiz de la SD");
  return true;
}

static void gbRunOne(bool draw) {
  void (*saved)(struct gb_s *, const uint8_t *, const uint_fast8_t) = nullptr;
  if (!draw) {
    saved = gb.display.lcd_draw_line;
    gb.display.lcd_draw_line = nullptr;
  }
  gb_run_frame(&gb);
  if (!draw) gb.display.lcd_draw_line = saved;
}

void gbCoreRunFrames(int n) {
  if (!active) return;
  if (n < 1) n = 1;
  for (int i = 1; i < n; i++) gbRunOne(false);
  gbRunOne(true);
  uint32_t now = millis();
  if (now - lastSavMs >= 30000) {
    gbSaveSav();
    lastSavMs = now;
  }
}

void gbCoreRunFrame() { gbCoreRunFrames(1); }

void gbCoreSetKeys(uint8_t pressedMask) {
  if (!active) return;
  gb.direct.joypad = (uint8_t)~pressedMask;
}

static bool gbInRect(int16_t x, int16_t y, int16_t rx, int16_t ry, int16_t rw, int16_t rh) {
  return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

uint8_t gbCoreTouchKeys(int16_t x, int16_t y) {
  uint8_t k = 0;
  if (gbInRect(x, y, 112, 360, 44, 36)) k |= JOYPAD_UP;
  if (gbInRect(x, y, 112, 398, 44, 36)) k |= JOYPAD_DOWN;
  if (gbInRect(x, y, 64, 398, 44, 36)) k |= JOYPAD_LEFT;
  if (gbInRect(x, y, 160, 398, 44, 36)) k |= JOYPAD_RIGHT;
  if (gbInRect(x, y, 310, 398, 48, 40)) k |= JOYPAD_B;
  if (gbInRect(x, y, 370, 360, 48, 44)) k |= JOYPAD_A;
  if (gbInRect(x, y, 210, 400, 80, 32)) k |= JOYPAD_START;
  if (gbInRect(x, y, 210, 360, 80, 32)) k |= JOYPAD_SELECT;
  return k;
}

const uint16_t *gbCoreFramebuffer() { return framebuffer; }
int gbCoreFbWidth() { return GB_FB_W; }
int gbCoreFbHeight() { return GB_FB_H; }
int gbCoreFbX() { return GB_FB_X; }
int gbCoreFbY() { return GB_FB_Y; }

#endif
