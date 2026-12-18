#include "battle_screen.h"
#include "pokeball_sprites.h"  // ekte Pokeball-sprites (48x48 RGB565 + alfa)
#include "battle.h"
#include "battle_link.h"
#include "dex.h"
#include "moves_data.h"
#include "pin_config.h"
#include "Arduino_GFX_Library.h"
#include <stdio.h>
#include <string.h>

// Yellow's battle screen, fitted to TamaPoke's round 466 panel.
// Foe: name, level, HP bar (no numbers). You: name, level, bar, current/max.
// No item pocket — Fight and Run. Food outside battle is the heal.

static const uint16_t COL_SKY = 0xCF5B;
static const uint16_t COL_GRASS = 0x9666;
static const uint16_t COL_BOX = 0xFFFF;
static const uint16_t COL_CREAM = 0xFFFA;   // FireRed-inspirert lys kremfarge
static const uint16_t COL_INK = 0x0000;
static const uint16_t COL_TRACK = 0xD69A;
static const uint16_t COL_HP_G = 0x2604;
static const uint16_t COL_HP_Y = 0xFE60;
static const uint16_t COL_HP_R = 0xF800;
#define CX_SCREEN (LCD_WIDTH / 2)
#define B565(r, g, b) ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))

extern uint8_t wildBiome;

static uint16_t bLerp(uint16_t a, uint16_t b, int i, int n) {
  if (n <= 0) return a;
  int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31;
  int br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
  return (uint16_t)((((ar + (br - ar) * i / n) << 11)) |
                    (((ag + (bg - ag) * i / n) << 5)) | (ab + (bb - ab) * i / n));
}

static uint16_t hpCol(uint16_t hp, uint16_t mx) {
  if (mx == 0 || hp * 5 <= mx) return COL_HP_R;
  if (hp * 2 <= mx) return COL_HP_Y;
  return COL_HP_G;
}

static void box(Arduino_GFX *gfx, int x, int y, int w, int h) {
  gfx->fillRoundRect(x, y, w, h, 10, COL_CREAM);
  gfx->drawRoundRect(x, y, w, h, 10, COL_INK);
  gfx->drawRoundRect(x + 1, y + 1, w - 2, h - 2, 9, COL_INK);
}

static void drawStatusPill(Arduino_GFX *gfx, int x, int y, uint8_t st) {
  if (st == ST_NONE) return;
  const char *lbl = st == ST_BURN ? "BRN" : st == ST_PARA ? "PAR" :
                    st == ST_SLEEP ? "SLP" : st == ST_PSN ? "PSN" :
                    st == ST_FRZ ? "FRZ" : "";
  uint16_t bg = st == ST_BURN ? B565(0xf0, 0x70, 0x48) :
                st == ST_PARA ? B565(0xf5, 0xc8, 0x30) :
                st == ST_SLEEP ? B565(0xa8, 0xb4, 0xc4) :
                st == ST_PSN ? B565(0xc0, 0x68, 0xd8) :
                B565(0x88, 0xd8, 0xf5);
  gfx->fillRoundRect(x, y, 26, 12, 4, bg);
  gfx->drawRoundRect(x, y, 26, 12, 4, COL_INK);
  gfx->setTextSize(1);
  gfx->setTextColor(COL_INK);
  gfx->setCursor(x + 4, y + 2);
  gfx->print(lbl);
}

static void hpBar(Arduino_GFX *gfx, int x, int y, int w, uint16_t hp, uint16_t mx, uint8_t st) {
  if (st != ST_NONE) {
    drawStatusPill(gfx, x, y - 1, st);
    x += 30;
    w -= 30;
  } else {
    gfx->fillRoundRect(x, y, 18, 10, 3, B565(0x30, 0x34, 0x3c));
    gfx->setTextSize(1);
    gfx->setTextColor(B565(0xf8, 0xd0, 0x40));
    gfx->setCursor(x + 3, y + 1);
    gfx->print("HP");
    x += 21;
    w -= 21;
  }
  if (w < 20) w = 20;
  gfx->fillRoundRect(x, y, w, 10, 4, COL_TRACK);
  gfx->drawRoundRect(x, y, w, 10, 4, COL_INK);
  if (mx == 0) return;
  int fw = (int)((w - 2) * (uint32_t)hp / mx);
  if (fw < 0) fw = 0;
  if (fw > w - 2) fw = w - 2;
  if (fw > 0) gfx->fillRoundRect(x + 1, y + 1, fw, 8, 3, hpCol(hp, mx));
}

static void drawNameLv(Arduino_GFX *gfx, int x, int y, int w, const char *nick, uint16_t lv) {
  gfx->setTextSize(2);
  gfx->setTextColor(COL_INK);
  char lvbuf[10];
  snprintf(lvbuf, sizeof(lvbuf), "Lv.%u", (unsigned)lv);
  int lw = (int)strlen(lvbuf) * 12;
  int maxCh = (w - lw - 4) / 12;
  if (maxCh < 1) maxCh = 1;
  if (maxCh > 9) maxCh = 9;
  char name[12];
  snprintf(name, sizeof(name), "%.*s", maxCh, nick && nick[0] ? nick : "?");
  gfx->setCursor(x, y);
  gfx->print(name);
  gfx->setCursor(x + w - lw, y);
  gfx->print(lvbuf);
}

static uint16_t moveTypeTint(uint8_t t) {
  static const uint16_t T[TYPE_COUNT] = {
    B565(0xea, 0xe8, 0xe0),  // NORMAL
    B565(0xff, 0xc8, 0xaa),  // FIRE
    B565(0xb8, 0xdc, 0xff),  // WATER
    B565(0xc2, 0xec, 0xb6),  // GRASS
    B565(0xff, 0xec, 0x9c),  // ELECTRIC
    B565(0xc8, 0xf0, 0xf8),  // ICE
    B565(0xf0, 0xbe, 0xb4),  // FIGHTING
    B565(0xe0, 0xc0, 0xf0),  // POISON
    B565(0xec, 0xd8, 0xaa),  // GROUND
    B565(0xff, 0xc2, 0xd8),  // PSYCHIC
    B565(0xdc, 0xe8, 0xa8),  // BUG
    B565(0xe0, 0xd4, 0xbe),  // ROCK
    B565(0xc8, 0xc0, 0xe8),  // GHOST
    B565(0xc4, 0xcc, 0xf8),  // DRAGON
    B565(0xd2, 0xe0, 0xff),  // FLYING
  };
  return t < TYPE_COUNT ? T[t] : COL_BOX;
}

static const char *typeTag(uint8_t t) {
  static const char *const N[TYPE_COUNT] = {
    "NRM", "FIR", "WTR", "GRS", "ELC", "ICE", "FGT", "PSN",
    "GRD", "PSY", "BUG", "RCK", "GHO", "DRG", "FLY"
  };
  return t < TYPE_COUNT ? N[t] : "NRM";
}

// Bottom command panel. All corners fit cleanly inside the 466x466 round glass.
static const int PAN_X = 78;
static const int PAN_Y = 274;
static const int PAN_W = 310;
static const int PAN_H = 126;
static const int CMD_LX = 92;
static const int CMD_RX = 238;
static const int CMD_Y1 = 286;
static const int CMD_Y2 = 342;
static const int HIT_LX = 86;
static const int HIT_RX = 237;
static const int HIT_Y1 = 282;
static const int HIT_W = 143;
static const int HIT_H = 52;
static const int HIT_Y2 = 340;
static const int PKMN_ROW_Y = 282;
static const int PKMN_ROW_H = 26;
static const int BACK_X = PAN_X + 20;
static const int BACK_Y = 366;
static const int BACK_W = PAN_W - 40;
static const int BACK_H = 28;

static void drawMsgBox(Arduino_GFX *gfx, const char *msg) {
  box(gfx, PAN_X, PAN_Y, PAN_W, PAN_H);
  gfx->setTextSize(2);
  gfx->setTextColor(COL_INK);
  if (!msg || !msg[0]) return;
  char buf[64];
  snprintf(buf, sizeof(buf), "%s", msg);
  int line = 0;
  char *p = buf;
  while (*p && line < 3) {
    int n = (int)strlen(p);
    if (n > 20) {
      int cut = 20;
      while (cut > 8 && p[cut] != ' ') cut--;
      if (p[cut] != ' ') cut = 20;
      char save = p[cut];
      p[cut] = 0;
      gfx->setCursor(CMD_LX, CMD_Y1 + line * 26);
      gfx->print(p);
      p[cut] = save;
      p += cut;
      while (*p == ' ') p++;
    } else {
      gfx->setCursor(CMD_LX, CMD_Y1 + line * 26);
      gfx->print(p);
      break;
    }
    line++;
  }
}

// One large FIGHT control. Same rectangle is used for the tap target.
static void pvpFightRect(int &x, int &y, int &w, int &h) {
  w = 230;
  h = 60;
  x = (LCD_WIDTH - w) / 2;
  y = PAN_Y + 14;  // leaves room for the LEAVE button (BACK_Y) below
}

// PvP: LEAVE (forfeit) button in the BACK slot, so nobody is stuck in a battle
static bool pvpLeaveShown() {
  return gBattle.pvp && (gBattle.phase == BP_CMD || gBattle.phase == BP_WAIT_PEER ||
                         gBattle.phase == BP_MUST_SWITCH);
}

static void drawLeave(Arduino_GFX *gfx) {
  gfx->fillRoundRect(BACK_X, BACK_Y, BACK_W, BACK_H, 8, COL_INK);
  gfx->setTextSize(2);
  gfx->setTextColor(COL_BOX);
  const char *t = "LEAVE";
  gfx->setCursor(BACK_X + (BACK_W - (int)strlen(t) * 12) / 2, BACK_Y + 6);
  gfx->print(t);
}

static void drawCmdCard(Arduino_GFX *gfx, int x, int y, const char *label, uint16_t bg) {
  gfx->fillRoundRect(x, y, HIT_W, HIT_H, 10, bg);
  gfx->drawRoundRect(x, y, HIT_W, HIT_H, 10, COL_INK);
  gfx->setTextSize(2);
  gfx->setTextColor(COL_INK);
  int tw = (int)strlen(label) * 12;
  gfx->setCursor(x + (HIT_W - tw) / 2, y + (HIT_H - 16) / 2);
  gfx->print(label);
}

static void drawCmd(Arduino_GFX *gfx, const Pet &pet) {
  box(gfx, PAN_X, PAN_Y, PAN_W, PAN_H);
  if (gBattle.pvp) {
    int x, y, w, h;
    pvpFightRect(x, y, w, h);
    gfx->fillRoundRect(x, y, w, h, 16, COL_INK);
    gfx->drawRoundRect(x, y, w, h, 16, COL_BOX);
    gfx->setTextSize(3);
    gfx->setTextColor(COL_BOX);
    const char *label = "FIGHT";
    int tw = (int)strlen(label) * 18;
    gfx->setCursor(x + (w - tw) / 2, y + (h - 24) / 2);
    gfx->print(label);
    drawLeave(gfx);
    return;
  }
  drawCmdCard(gfx, HIT_LX, HIT_Y1, "FIGHT", B565(0xff, 0xc8, 0xb8));
  if (gBattle.wild) {
    char ball[14];
    snprintf(ball, sizeof(ball), "BALL %u", (unsigned)pet.totalBalls());
    drawCmdCard(gfx, HIT_RX, HIT_Y1, ball, B565(0xc2, 0xe0, 0xff));
    drawCmdCard(gfx, HIT_RX, HIT_Y2, "RUN", B565(0xff, 0xec, 0xb4));
  } else {
    drawCmdCard(gfx, HIT_RX, HIT_Y1, "RUN", B565(0xff, 0xec, 0xb4));
  }
  if (gBattle.nA > 1) {
    drawCmdCard(gfx, HIT_LX, HIT_Y2, "PARTY", B565(0xc4, 0xec, 0xc0));
  }
  if (pet.speciesId >= 1 && pet.party[pet.active].curHp == 0) {
    gfx->setTextSize(1);
    gfx->setTextColor(COL_INK);
    gfx->setCursor(HIT_LX, PAN_Y + PAN_H - 12);
    gfx->print("HP is 0. Feed to recover.");
  }
}

static void drawMoves(Arduino_GFX *gfx) {
  box(gfx, PAN_X, PAN_Y, PAN_W, PAN_H);
  for (int i = 0; i < 4; i++) {
    uint8_t id = gBattle.a.moves[i];
    if (i >= movesInUse(gBattle.a.moves)) continue;  // Tackle (id 0) paa plass 0 er et ekte angrep
    int col = i % 2;
    int row = i / 2;
    int x = col == 0 ? HIT_LX : HIT_RX;
    int y = row == 0 ? HIT_Y1 : HIT_Y2;
    const MoveDef &m = moveDef(id);
    uint16_t bg = moveTypeTint(m.type);
    gfx->fillRoundRect(x, y, HIT_W, HIT_H, 10, bg);
    gfx->drawRoundRect(x, y, HIT_W, HIT_H, 10, COL_INK);
    gfx->setTextColor(COL_INK);
    char nm[12];
    snprintf(nm, sizeof(nm), "%.10s", m.name);
    int nsz = (int)strlen(nm) * 12 > HIT_W - 10 ? 1 : 2;
    gfx->setTextSize(nsz);
    gfx->setCursor(x + 7, y + (nsz == 2 ? 8 : 11));
    gfx->print(nm);
    // type-badge + PP
    const char *tg = typeTag(m.type);
    gfx->fillRoundRect(x + 7, y + 32, 26, 13, 4, COL_BOX);
    gfx->drawRoundRect(x + 7, y + 32, 26, 13, 4, COL_INK);
    gfx->setTextSize(1);
    gfx->setCursor(x + 11, y + 35);
    gfx->print(tg);
    char pp[14];
    snprintf(pp, sizeof(pp), "PP %u/%u", gBattle.a.pp[i], m.pp);
    gfx->setCursor(x + HIT_W - (int)strlen(pp) * 6 - 6, y + 35);
    gfx->print(pp);
  }
}

static void drawPlatform(Arduino_GFX *gfx, int cx, int cy, int rx, int ry, uint16_t topCol, uint16_t rimCol) {
  gfx->fillRoundRect(cx - rx - 2, cy - ry + 3, (rx + 2) * 2, ry * 2, ry, rimCol);
  gfx->fillRoundRect(cx - rx, cy - ry, rx * 2, ry * 2 - 2, ry, topCol);
  gfx->drawRoundRect(cx - rx, cy - ry, rx * 2, ry * 2 - 2, ry, rimCol);
}

static void drawBattleArena(Arduino_GFX *gfx, uint8_t b) {
  if (b > 5) b = 0;
  static const uint16_t SKY_T[6] = {
    B565(0x78, 0xc2, 0xf2),  // 0 MEADOW
    B565(0x52, 0xb8, 0xf0),  // 1 BEACH
    B565(0x64, 0xa8, 0x9c),  // 2 FOREST
    B565(0x8a, 0x26, 0x1e),  // 3 VOLCANO
    B565(0x68, 0x92, 0xc0),  // 4 PEAK
    B565(0x9c, 0xc4, 0xe8),  // 5 SNOW
  };
  static const uint16_t SKY_B[6] = {
    B565(0xd6, 0xf0, 0xf8),  // 0 MEADOW
    B565(0xc4, 0xee, 0xf8),  // 1 BEACH
    B565(0xb6, 0xdc, 0xb8),  // 2 FOREST
    B565(0xf0, 0x7a, 0x36),  // 3 VOLCANO
    B565(0xc8, 0xd8, 0xe8),  // 4 PEAK
    B565(0xe8, 0xf4, 0xfc),  // 5 SNOW
  };
  static const uint16_t GND[6] = {
    B565(0x8c, 0xd4, 0x6c),  // 0 MEADOW
    B565(0xe6, 0xd4, 0x9c),  // 1 BEACH
    B565(0x4c, 0x8a, 0x4c),  // 2 FOREST
    B565(0x5c, 0x36, 0x30),  // 3 VOLCANO
    B565(0x90, 0x8c, 0x84),  // 4 PEAK
    B565(0xe8, 0xf4, 0xfc),  // 5 SNOW
  };
  static const uint16_t PLAT[6] = {
    B565(0xb6, 0xe8, 0x90),  // 0 MEADOW
    B565(0xf2, 0xe4, 0xb4),  // 1 BEACH
    B565(0x70, 0xb0, 0x68),  // 2 FOREST
    B565(0x7c, 0x4a, 0x40),  // 3 VOLCANO
    B565(0xb2, 0xae, 0xa6),  // 4 PEAK
    B565(0xc8, 0xe4, 0xf6),  // 5 SNOW
  };
  static const uint16_t RIM[6] = {
    B565(0x58, 0x9c, 0x44),  // 0 MEADOW
    B565(0xb8, 0xa0, 0x68),  // 1 BEACH
    B565(0x30, 0x5c, 0x30),  // 2 FOREST
    B565(0xd8, 0x52, 0x24),  // 3 VOLCANO
    B565(0x60, 0x5c, 0x56),  // 4 PEAK
    B565(0x88, 0xb4, 0xd4),  // 5 SNOW
  };
  for (int y = 0; y < 164; y += 8)
    gfx->fillRect(0, y, LCD_WIDTH, 8, bLerp(SKY_T[b], SKY_B[b], y, 164));
  gfx->fillRect(0, 164, LCD_WIDTH, LCD_HEIGHT - 164, GND[b]);
  // horisont-detalj for stedet
  if (b == 1) {  // BEACH: turkist hav ved horisonten
    gfx->fillRect(0, 148, LCD_WIDTH, 22, B565(0x38, 0xb6, 0xd4));
    gfx->fillRect(0, 168, LCD_WIDTH, 4, B565(0xf4, 0xf8, 0xfc));
  } else if (b == 3) {  // VOLCANO: lavaglød langs horisonten
    gfx->fillRect(0, 158, LCD_WIDTH, 8, B565(0xf2, 0x5c, 0x1e));
    gfx->fillRect(0, 164, LCD_WIDTH, 3, B565(0xff, 0xc8, 0x40));
  } else if (b == 2) {  // FOREST: skogsilhuett
    uint16_t tf = B565(0x28, 0x56, 0x30);
    for (int tx = 20; tx < LCD_WIDTH; tx += 44)
      gfx->fillTriangle(tx, 164, tx + 22, 128, tx + 44, 164, tf);
  } else if (b == 4) {  // PEAK: fjelltopper
    uint16_t mt = B565(0x6e, 0x6c, 0x68);
    gfx->fillTriangle(10, 164, 95, 114, 180, 164, mt);
    gfx->fillTriangle(260, 164, 355, 110, 450, 164, mt);
  } else if (b == 5) {  // SNOW: hvite snødyner
    gfx->fillRoundRect(-30, 150, 260, 28, 14, B565(0xf6, 0xfc, 0xff));
    gfx->fillRoundRect(220, 152, 270, 26, 14, B565(0xf6, 0xfc, 0xff));
  } else {  // MEADOW: myk gressbakke
    gfx->fillRoundRect(-40, 152, 546, 28, 14, B565(0x74, 0xc4, 0x5c));
  }
  // ovale kampplattformer under fiende (oppe høyre) og spiller (nede venstre)
  drawPlatform(gfx, 324, 156, 56, 14, PLAT[b], RIM[b]);
  drawPlatform(gfx, 134, 258, 60, 15, PLAT[b], RIM[b]);
}

static void drawHud(Arduino_GFX *gfx) {
  uint32_t now = millis();
  drawBattleArena(gfx, wildBiome);
  drawBattleSprites();

  uint16_t hpB = battleDispHp(1, now);
  uint8_t stB = battleDispStatus(1, now);
  box(gfx, 68, 70, 180, 62);
  drawNameLv(gfx, 78, 79, 160, gBattle.b.nick, gBattle.b.level);
  hpBar(gfx, 78, 108, 160, hpB, gBattle.b.hpMax, stB);

  uint16_t hpA = battleDispHp(0, now);
  uint8_t stA = battleDispStatus(0, now);
  box(gfx, 208, 178, 192, 84);
  drawNameLv(gfx, 218, 187, 172, gBattle.a.nick, gBattle.a.level);
  hpBar(gfx, 218, 216, 172, hpA, gBattle.a.hpMax, stA);
  gfx->setTextSize(2);
  gfx->setTextColor(COL_INK);
  char hp[20];
  snprintf(hp, sizeof(hp), "%u/%u", (unsigned)hpA, (unsigned)gBattle.a.hpMax);
  int hw = (int)strlen(hp) * 12;
  gfx->setCursor(218 + 172 - hw, 236);
  gfx->print(hp);
}

static void menuButton(Arduino_GFX *gfx, int y, const char *label) {
  const int x = 103;
  const int w = 260;
  const int h = 52;
  gfx->fillRoundRect(x, y, w, h, 12, COL_BOX);
  gfx->drawRoundRect(x, y, w, h, 12, COL_INK);
  gfx->setTextSize(2);
  gfx->setTextColor(COL_INK);
  int tw = (int)strlen(label) * 12;
  gfx->setCursor(x + (w - tw) / 2, y + 18);
  gfx->print(label);
}

static void drawMenu(Arduino_GFX *gfx, const Pet &pet) {
  gfx->fillScreen(COL_SKY);
  // Region pill at top
  char regLbl[24];
  snprintf(regLbl, sizeof(regLbl), "REGION: %s", battleRegionName(pet.region));
  gfx->fillRoundRect(113, 44, 240, 34, 10, COL_BOX);
  gfx->drawRoundRect(113, 44, 240, 34, 10, COL_INK);
  gfx->setTextSize(2);
  gfx->setTextColor(COL_INK);
  gfx->setCursor((LCD_WIDTH - (int)strlen(regLbl) * 12) / 2, 53);
  gfx->print(regLbl);
  if (pet.speciesId >= 1 && pet.party[pet.active].curHp == 0) {
    gfx->setTextSize(1);
    gfx->setTextColor(COL_INK);
    const char *warn = "HP is 0. Visit POKECENTER.";
    gfx->setCursor((LCD_WIDTH - (int)strlen(warn) * 6) / 2, 81);
    gfx->print(warn);
  }
  menuButton(gfx, 92, "find other player");
  menuButton(gfx, 148, "trade");
  char wildLbl[24];
  snprintf(wildLbl, sizeof(wildLbl), "WILD (%s)", battleBiomeName(wildBiome));
  menuButton(gfx, 204, wildLbl);
  menuButton(gfx, 260, "gym");
  menuButton(gfx, 316, "CANCEL");
}


// ---------------------------------------------------------------- Link Trade UI
// Miniatyr fra SD-kortets thumbs.bin (samme som galleriet). Definert i TamaPoke.ino;
// denne svake reserven tegner ingenting (f.eks. uten SD-kort).
__attribute__((weak)) void drawMonThumb(int16_t, bool, int, int, int, int) {}

static void centerText(Arduino_GFX *gfx, const char *t, int y, int size, uint16_t col) {
  gfx->setTextSize(size);
  gfx->setTextColor(col);
  gfx->setCursor((LCD_WIDTH - (int)strlen(t) * 6 * size) / 2, y);
  gfx->print(t);
}

static void monLabel(char *out, size_t n, const TradeMonWire &w) {
  const char *nm = w.nick[0] ? w.nick : dexName(w.species);
  Mon m = tradeMonFromWire(w);
  snprintf(out, n, "%s%.10s", w.shiny ? "*" : "", nm);
  (void)m;
}

static uint16_t wireLevel(const TradeMonWire &w) { return Pet::monLevel(tradeMonFromWire(w)); }

static void tradeCard(Arduino_GFX *gfx, int cx, const char *title, const TradeMonWire &w) {
  gfx->fillRoundRect(cx - 74, 92, 148, 178, 12, COL_BOX);
  gfx->drawRoundRect(cx - 74, 92, 148, 178, 12, COL_INK);
  gfx->setTextSize(1);
  gfx->setTextColor(COL_INK);
  gfx->setCursor(cx - (int)strlen(title) * 3, 100);
  gfx->print(title);
  drawMonThumb(w.species, w.shiny != 0, cx, 214, 120, 100);
  char nm[16];
  monLabel(nm, sizeof(nm), w);
  gfx->setTextSize(2);
  gfx->setCursor(cx - (int)strlen(nm) * 6, 222);
  gfx->print(nm);
  char lv[24];
  snprintf(lv, sizeof(lv), "Lv%u %.10s", (unsigned)wireLevel(w), dexName(w.species));
  gfx->setTextSize(1);
  gfx->setCursor(cx - (int)strlen(lv) * 3, 248);
  gfx->print(lv);
}

static void pillButton(Arduino_GFX *gfx, int y, int h, const char *label, uint16_t fill, uint16_t ink) {
  gfx->fillRoundRect(103, y, 260, h, 12, fill);
  gfx->drawRoundRect(103, y, 260, h, 12, COL_INK);
  gfx->setTextSize(2);
  gfx->setTextColor(ink);
  gfx->setCursor(103 + (260 - (int)strlen(label) * 12) / 2, y + (h - 16) / 2);
  gfx->print(label);
}

#define TR_BTN1_Y 288
#define TR_BTN2_Y 344
#define TR_BTN_H 46

static void drawTradePick(Arduino_GFX *gfx, Pet &pet) {
  gfx->fillScreen(COL_SKY);
  centerText(gfx, "TRADE", 52, 2, COL_INK);
  centerText(gfx, "Pick a Pokemon to offer", 76, 1, COL_INK);
  pet.pushActive();
  for (uint8_t i = 0; i < PARTY_SIZE; i++) {
    int col = i % 2, row = i / 2;
    int x = 86 + col * 150, y = 96 + row * 62;
    const Mon &m = pet.party[i];
    bool ok = m.speciesId >= 1;
    gfx->fillRoundRect(x, y, 144, 56, 10, ok ? COL_BOX : COL_SKY);
    gfx->drawRoundRect(x, y, 144, 56, 10, COL_INK);
    if (!ok) continue;
    char nm[14];
    snprintf(nm, sizeof(nm), "%s%.9s", m.shiny ? "*" : "", m.nick[0] ? m.nick : dexName(m.speciesId));
    gfx->setTextSize(2);
    gfx->setTextColor(COL_INK);
    gfx->setCursor(x + 8, y + 10);
    gfx->print(nm);
    char lv[12];
    snprintf(lv, sizeof(lv), "Lv%u", (unsigned)Pet::monLevel(m));
    gfx->setTextSize(1);
    gfx->setCursor(x + 8, y + 36);
    gfx->print(lv);
    if (DEX_TBL[m.speciesId].evoMethod == EVO_TRADE) {
      gfx->setCursor(x + 50, y + 36);
      gfx->print("evolves!");
    }
  }
  pillButton(gfx, 296, 48, "CANCEL", COL_BOX, COL_INK);
}

static void drawTradeWait(Arduino_GFX *gfx, Pet &pet) {
  gfx->fillScreen(COL_SKY);
  const TradeSession *s = tradeSession();
  if (!s) { centerText(gfx, "Trade closed", 200, 2, COL_INK); return; }
  char line[40];
  switch (s->state()) {
    case TS_OFFER:
      centerText(gfx, "TRADE", 52, 2, COL_INK);
      tradeCard(gfx, CX_SCREEN, "YOU OFFER", s->myMon());
      centerText(gfx, "Looking for the other watch...", 276, 1, COL_INK);
      pillButton(gfx, TR_BTN2_Y, TR_BTN_H, "CANCEL", COL_BOX, COL_INK);
      break;
    case TS_REVIEW:
      centerText(gfx, "TRADE?", 52, 2, COL_INK);
      tradeCard(gfx, 156, "YOU GIVE", s->myMon());
      tradeCard(gfx, 310, "YOU GET", s->peerMon());
      if (s->peerConfirmed()) centerText(gfx, "Partner is ready!", 276, 1, COL_HP_G);
      pillButton(gfx, TR_BTN1_Y, TR_BTN_H, "CONFIRM", COL_HP_G, COL_BOX);
      pillButton(gfx, TR_BTN2_Y, TR_BTN_H, "CANCEL", COL_BOX, COL_INK);
      break;
    case TS_CONFIRM:
      centerText(gfx, "TRADE", 52, 2, COL_INK);
      tradeCard(gfx, 156, "YOU GIVE", s->myMon());
      tradeCard(gfx, 310, "YOU GET", s->peerMon());
      centerText(gfx, "Waiting for partner...", 296, 2, COL_INK);
      centerText(gfx, "Keep the watches close", 324, 1, COL_INK);
      break;
    case TS_DONE: {
      centerText(gfx, "Trade complete!", 70, 2, COL_INK);
      drawMonThumb(s->peerMon().species, s->peerMon().shiny != 0, CX_SCREEN, 250, 180, 150);
      char nm[16];
      monLabel(nm, sizeof(nm), s->peerMon());
      snprintf(line, sizeof(line), "Take good care of %s!", nm);
      centerText(gfx, line, 280, 1, COL_INK);
      if (DEX_TBL[s->peerMon().species >= 1 && s->peerMon().species <= DEX_COUNT ? s->peerMon().species : 0].evoMethod == EVO_TRADE)
        centerText(gfx, "Something is happening...!", 304, 2, COL_HP_R);
      break;
    }
    case TS_ABORTED: {
      const char *why = "Trade cancelled";
      if (s->reason() == TR_PEER_CANCEL) why = "Partner cancelled";
      else if (s->reason() == TR_PEER_LOST) why = "Partner not found";
      else if (s->reason() == TR_OLD_CANCELLED) why = "Old trade undone";
      centerText(gfx, why, 150, 2, COL_INK);
      centerText(gfx, "Nobody lost a Pokemon.", 186, 1, COL_INK);
      pillButton(gfx, TR_BTN1_Y, TR_BTN_H, "PICK AGAIN", COL_BOX, COL_INK);
      pillButton(gfx, TR_BTN2_Y, TR_BTN_H, "EXIT", COL_BOX, COL_INK);
      break;
    }
    case TS_DOUBT:
      centerText(gfx, "Finishing trade...", 96, 2, COL_INK);
      tradeCard(gfx, 156, "YOU GIVE", s->myMon());
      tradeCard(gfx, 310, "YOU GET", s->peerMon());
      centerText(gfx, "Open TRADE on the other watch", 282, 1, COL_INK);
      centerText(gfx, "too, and keep them close.", 298, 1, COL_INK);
      pillButton(gfx, TR_BTN2_Y, TR_BTN_H, "LATER", COL_BOX, COL_INK);
      break;
    default:
      centerText(gfx, "TRADE", 200, 2, COL_INK);
      break;
  }
  (void)pet;
}

static bool tradeTap(int16_t x, int16_t y, Pet &pet) {
  auto in = [&](int ry, int rh) { return x >= 103 && x < 363 && y >= ry && y < ry + rh; };
  if (gBattle.phase == BP_TRADE_PICK) {
    if (in(296, 48)) { tradeClose(); battleOpenMenu(); return true; }
    for (uint8_t i = 0; i < PARTY_SIZE; i++) {
      int col = i % 2, row = i / 2;
      int bx = 86 + col * 150, by = 96 + row * 62;
      if (x >= bx && x < bx + 144 && y >= by && y < by + 56) {
        tradeOffer(pet, i);
        return true;
      }
    }
    return true;
  }
  const TradeSession *s = tradeSession();
  if (!s) { gBattle.phase = BP_IDLE; return true; }
  switch (s->state()) {
    case TS_OFFER:
      if (in(TR_BTN2_Y, TR_BTN_H)) tradeCancel();
      break;
    case TS_REVIEW:
      if (in(TR_BTN1_Y, TR_BTN_H)) tradeConfirm();
      else if (in(TR_BTN2_Y, TR_BTN_H)) tradeCancel();
      break;
    case TS_ABORTED:
      if (in(TR_BTN1_Y, TR_BTN_H)) tradeCancel();  // = velg på nytt
      else if (in(TR_BTN2_Y, TR_BTN_H)) { tradeClose(); battleOpenMenu(); }
      break;
    case TS_DOUBT:
      if (in(TR_BTN2_Y, TR_BTN_H)) tradeClose();  // journalen blir liggende til neste gang
      break;
    case TS_DONE:
      break;  // lukkes av seg selv etter feiringen
    default:
      break;
  }
  return true;
}


void battleScreenDraw(Arduino_GFX *gfx, Pet &pet) {
  if (gBattle.phase == BP_SEARCH) {
    gfx->fillScreen(COL_SKY);
    gfx->setTextSize(2);
    gfx->setTextColor(COL_INK);
    const char *look = "Looking...";
    gfx->setCursor((LCD_WIDTH - (int)strlen(look) * 12) / 2, 168);
    gfx->print(look);
    menuButton(gfx, 220, "CANCEL");
    return;
  }
  if (gBattle.phase == BP_MENU) {
    drawMenu(gfx, pet);
    return;
  }
  if (gBattle.phase == BP_REGION_PICK) {
    gfx->fillScreen(COL_SKY);
    centerText(gfx, "SELECT REGION", 54, 2, COL_INK);
    const char *names[3] = { "KANTO (1-151)", "JOHTO (152-251)", "HOENN (252-386)" };
    const char *hints[3] = { "Unlocked", "Beat 8 Kanto Gyms", "Beat 8 Johto Gyms" };
    bool unl[3] = { true, pet.johtoUnlocked(), pet.hoennUnlocked() };
    for (uint8_t r = 0; r < 3; r++) {
      int y = 96 + r * 72;
      gfx->fillRoundRect(73, y, 320, 60, 12, unl[r] ? COL_BOX : 0xCE79);
      gfx->drawRoundRect(73, y, 320, 60, 12, COL_INK);
      char ln[24];
      snprintf(ln, sizeof(ln), "%s%s", names[r], pet.region == r ? " *" : "");
      centerText(gfx, ln, y + 12, 2, COL_INK);
      centerText(gfx, unl[r] ? (pet.region == r ? "Active region" : "Tap to travel") : hints[r], y + 38, 1, COL_INK);
    }
    menuButton(gfx, 324, "BACK");
    return;
  }
  if (gBattle.phase == BP_GYM_PICK) {
    gfx->fillScreen(COL_SKY);
    gfx->setTextSize(2);
    gfx->setTextColor(COL_INK);
    char title[20];
    snprintf(title, sizeof(title), "%s GYM", battleRegionName(pet.region));
    gfx->setCursor((LCD_WIDTH - (int)strlen(title) * 12) / 2, 68);
    gfx->print(title);
    uint8_t bits = pet.regionGymBits(pet.region);
    for (uint8_t i = 0; i < 8; i++) {
      int col = i % 2;
      int row = i / 2;
      int x = 96 + col * 150;
      int y = 104 + row * 52;
      gfx->fillRoundRect(x, y, 136, 44, 10, COL_BOX);
      gfx->drawRoundRect(x, y, 136, 44, 10, COL_INK);
      char line[18];
      snprintf(line, sizeof(line), "%s%s", battleGymLeader(i, pet.region),
               (bits & (1u << i)) ? " *" : "");
      gfx->setTextSize(strlen(line) > 9 ? 1 : 2);
      gfx->setCursor(x + 8, y + (strlen(line) > 9 ? 18 : 14));
      gfx->print(line);
    }
    menuButton(gfx, 324, "CANCEL");
    return;
  }
  if (gBattle.phase == BP_TRADE_PICK) { drawTradePick(gfx, pet); return; }
  if (gBattle.phase == BP_TRADE_WAIT || gBattle.phase == BP_TRADE_SEARCH) { drawTradeWait(gfx, pet); return; }
  if (gBattle.phase == BP_IDLE) return;

  drawHud(gfx);
  if (gBattle.phase == BP_CMD) drawCmd(gfx, pet);
  else if (gBattle.phase == BP_FIGHT || gBattle.phase == BP_CHOOSE) drawMoves(gfx);
  else if (gBattle.phase == BP_BAG) {
    box(gfx, PAN_X, PAN_Y, PAN_W, PAN_H);
    uint8_t owned[BALL_TYPE_COUNT], n = 0;
    for (uint8_t i = 0; i < BALL_TYPE_COUNT; i++)
      if (pet.ballCount(i) > 0) owned[n++] = i;
    uint8_t pages = n ? (uint8_t)((n + 3) / 4) : 1;
    if (gBattle.ballPage >= pages) gBattle.ballPage = 0;
    for (uint8_t k = 0; k < 4; k++) {
      uint8_t idx = (uint8_t)(gBattle.ballPage * 4 + k);
      if (idx >= n) break;
      uint8_t bt = owned[idx];
      const BallDef &bd = BALL_TBL[bt];
      int col = k % 2, row = k / 2;
      int bx = col == 0 ? HIT_LX : HIT_RX;
      int by = row == 0 ? HIT_Y1 : HIT_Y2;
      gfx->fillRoundRect(bx, by, HIT_W, HIT_H, 10, B565(0xf2, 0xf6, 0xff));
      gfx->drawRoundRect(bx, by, HIT_W, HIT_H, 10, COL_INK);
      // ekte Pokeball-sprite (24 px), tekst starter pa bx + 30
      int icx = bx + 16, icy = by + HIT_H / 2;
      // gfx er alltid det globale Arduino_Canvas-et; spriten blandes rett i framebufferet
      drawBallSprite(static_cast<Arduino_Canvas *>(gfx), bt, icx, icy, 24);
      char l1[16], l2[16];
      snprintf(l1, sizeof(l1), "%.9s", bd.name);
      snprintf(l2, sizeof(l2), "x%u %s", (unsigned)pet.ballCount(bt), bd.tag);
      gfx->setTextSize(1);
      gfx->setTextColor(COL_INK);
      gfx->setCursor(bx + 30, by + 8);
      gfx->print(l1);
      gfx->setCursor(bx + 30, by + 22);
      gfx->print(l2);
    }
    if (pages > 1) {
      gfx->setTextSize(1);
      gfx->setTextColor(COL_INK);
      char pg[16];
      snprintf(pg, sizeof(pg), "< %u/%u >", (unsigned)(gBattle.ballPage + 1), (unsigned)pages);
      gfx->setCursor(PAN_X + (PAN_W - (int)strlen(pg) * 6) / 2, PAN_Y + PAN_H - 10);
      gfx->print(pg);
    }
  }
  else if (gBattle.phase == BP_PKMN || gBattle.phase == BP_MUST_SWITCH) {
    box(gfx, PAN_X, PAN_Y, PAN_W, PAN_H);
    gfx->setTextSize(1);
    gfx->setTextColor(COL_INK);
    for (uint8_t i = 0; i < gBattle.nA && i < 6; i++) {
      int col = i < 3 ? 0 : 1;
      int row = i % 3;
      gfx->setCursor(CMD_LX + col * (CMD_RX - CMD_LX), PKMN_ROW_Y + 6 + row * PKMN_ROW_H);
      char line[24];
      snprintf(line, sizeof(line), "%.8s %u", gBattle.partyA[i].nick, (unsigned)gBattle.partyA[i].hp);
      gfx->print(line);
    }
    if (gBattle.phase == BP_PKMN) {
      gfx->fillRoundRect(BACK_X, BACK_Y, BACK_W, BACK_H, 8, COL_INK);
      gfx->setTextSize(2);
      gfx->setTextColor(COL_BOX);
      const char *back = "BACK";
      gfx->setCursor(BACK_X + (BACK_W - (int)strlen(back) * 12) / 2, BACK_Y + 6);
      gfx->print(back);
    } else if (pvpLeaveShown()) {
      drawLeave(gfx);
    }
  } else if (gBattle.phase == BP_WAIT_PEER) {
    drawMsgBox(gfx, "Waiting...");
    if (pvpLeaveShown()) drawLeave(gfx);
  } else {
    drawMsgBox(gfx, gBattle.msg);
  }
}

static bool inRect(int16_t x, int16_t y, int rx, int ry, int rw, int rh) {
  return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}

bool battleScreenTap(int16_t x, int16_t y, Pet &pet) {
  linkTick(millis(), pet);
  if (gBattle.phase == BP_MENU) {
    bool fainted = pet.speciesId >= 1 && pet.party[pet.active].curHp == 0;
    bool blocked = fainted || pet.isEgg();
    if (inRect(x, y, 113, 44, 240, 34)) {
      gBattle.phase = BP_REGION_PICK;
      return true;
    }
    if (inRect(x, y, 103, 92, 260, 52)) {
      if (!blocked) linkStartSearch(pet);
      return true;
    }
    if (inRect(x, y, 103, 148, 260, 52)) {
      if (pet.hatchedCount() > 0) tradeOpen(pet);  // besvimte kan også byttes
      return true;
    }
    if (inRect(x, y, 103, 204, 260, 52)) {
      if (!blocked) battleStartWild(pet, wildBiome);
      return true;
    }
    if (inRect(x, y, 103, 260, 260, 52)) {
      if (!blocked) gBattle.phase = BP_GYM_PICK;
      return true;
    }
    if (inRect(x, y, 103, 316, 260, 52)) {
      battleClose();
      return true;
    }
    return true;
  }
  if (gBattle.phase == BP_REGION_PICK) {
    if (inRect(x, y, 103, 324, 260, 52)) {
      gBattle.phase = BP_MENU;
      return true;
    }
    for (uint8_t r = 0; r < 3; r++) {
      int ry = 96 + r * 72;
      if (inRect(x, y, 73, ry, 320, 60)) {
        if (pet.setRegion(r)) {
          pet.flushSave();
          gBattle.phase = BP_MENU;
        }
        return true;
      }
    }
    return true;
  }
  if (gBattle.phase == BP_GYM_PICK) {
    if (inRect(x, y, 103, 324, 260, 52)) {
      gBattle.phase = BP_MENU;
      return true;
    }
    for (uint8_t i = 0; i < 8; i++) {
      int col = i % 2;
      int row = i / 2;
      if (inRect(x, y, 96 + col * 150, 104 + row * 52, 136, 44)) {
        battleStartGym(pet, i);
        return true;
      }
    }
    return true;
  }
  if (gBattle.phase == BP_SEARCH) {
    linkEnd();
    battleClose();
    return true;
  }
  if (gBattle.phase == BP_TRADE_PICK || gBattle.phase == BP_TRADE_WAIT || gBattle.phase == BP_TRADE_SEARCH)
    return tradeTap(x, y, pet);
  if (pvpLeaveShown() && inRect(x, y, BACK_X, BACK_Y, BACK_W, BACK_H)) {
    // forfeit: tell the peer (PK_BYE), keep HP/PP as they are now, back to the pet
    linkLeave();
    battleWriteback(pet);
    battleSyncActive(pet);
    battleClose();
    return true;
  }
  if (gBattle.phase == BP_WAIT_PEER) return true;
  if (gBattle.phase == BP_CMD) {
    if (gBattle.pvp) {
      int bx, by, bw, bh;
      pvpFightRect(bx, by, bw, bh);
      if (inRect(x, y, bx, by, bw, bh)) battleCommand(0, pet);
      return true;
    }
    if (inRect(x, y, HIT_LX, HIT_Y1, HIT_W, HIT_H)) {
      battleCommand(0, pet);
      return true;
    }
    if (inRect(x, y, HIT_RX, HIT_Y1, HIT_W, HIT_H)) {
      battleCommand(gBattle.wild ? 1 : 3, pet);
      return true;
    }
    if (gBattle.nA > 1 && inRect(x, y, HIT_LX, HIT_Y2, HIT_W, HIT_H)) {
      battleCommand(2, pet);
      return true;
    }
    if (gBattle.wild && inRect(x, y, HIT_RX, HIT_Y2, HIT_W, HIT_H)) {
      battleCommand(3, pet);
      return true;
    }
    return true;
  }
  if (gBattle.phase == BP_BAG) {
    if (y < PAN_Y) {
      gBattle.phase = BP_CMD;
      return true;
    }
    uint8_t owned[BALL_TYPE_COUNT], n = 0;
    for (uint8_t i = 0; i < BALL_TYPE_COUNT; i++)
      if (pet.ballCount(i) > 0) owned[n++] = i;
    uint8_t pages = n ? (uint8_t)((n + 3) / 4) : 1;
    if (pages > 1 && y >= PAN_Y + PAN_H - 18) {
      if (x < LCD_WIDTH / 2) gBattle.ballPage = (uint8_t)((gBattle.ballPage + pages - 1) % pages);
      else gBattle.ballPage = (uint8_t)((gBattle.ballPage + 1) % pages);
      return true;
    }
    for (uint8_t k = 0; k < 4; k++) {
      uint8_t idx = (uint8_t)(gBattle.ballPage * 4 + k);
      if (idx >= n) break;
      int col = k % 2, row = k / 2;
      int bx = col == 0 ? HIT_LX : HIT_RX;
      int by = row == 0 ? HIT_Y1 : HIT_Y2;
      if (inRect(x, y, bx, by, HIT_W, HIT_H)) {
        battleThrowBall(owned[idx], pet);
        return true;
      }
    }
    return true;
  }
  if (gBattle.phase == BP_FIGHT || gBattle.phase == BP_CHOOSE) {
    if (y < PAN_Y) {
      gBattle.phase = BP_CMD;
      return true;
    }
    for (int i = 0; i < 4; i++) {
      if (i >= movesInUse(gBattle.a.moves)) continue;
      int col = i % 2, row = i / 2;
      int bx = HIT_LX + col * (HIT_RX - HIT_LX);
      int by = HIT_Y1 + row * (HIT_Y2 - HIT_Y1);
      if (inRect(x, y, bx, by, HIT_W, HIT_H)) {
        // send what battlePick chose (Struggle turns any slot into 0)
        if (battlePick((uint8_t)i, pet) && gBattle.pvp) linkSendMove(gBattle.moveSel);
        return true;
      }
    }
    return true;
  }
  if (gBattle.phase == BP_PKMN || gBattle.phase == BP_MUST_SWITCH) {
    if (gBattle.phase == BP_PKMN && inRect(x, y, BACK_X, BACK_Y, BACK_W, BACK_H)) {
      gBattle.phase = BP_CMD;
      return true;
    }
    for (uint8_t i = 0; i < gBattle.nA && i < 6; i++) {
      int col = i < 3 ? 0 : 1;
      int row = i % 3;
      if (inRect(x, y, HIT_LX + col * (HIT_RX - HIT_LX), PKMN_ROW_Y + row * PKMN_ROW_H, HIT_W, PKMN_ROW_H)) {
        bool forced = gBattle.phase == BP_MUST_SWITCH;
        if (battlePick(i, pet) && gBattle.pvp) {
          if (forced) linkSendSwitch(gBattle.iA);     // replacement after a KO
          else linkSendMove(gBattle.moveSel);         // voluntary switch = turn action 6..8
        }
        return true;
      }
    }
    if (gBattle.phase == BP_PKMN && y < PAN_Y) gBattle.phase = BP_CMD;
    return true;
  }
  if (gBattle.phase == BP_WIN || gBattle.phase == BP_LOSE || gBattle.phase == BP_DRAW) {
    battleWriteback(pet);
    battleSyncActive(pet);  // same as the timed close in battleTick
    battleClose();
  }
  return true;
}
