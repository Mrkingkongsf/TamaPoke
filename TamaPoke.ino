// TamaPoke - tamagotchi pixel art inspirado en la gen 1
// para Waveshare ESP32-S3-Touch-AMOLED-1.75 (por defecto)
// y, como soporte experimental, la ESP32-S3-Touch-AMOLED-1.75C (-DBOARD_AMOLED_175C=1)
//
// Librerias (Library Manager o repo de Waveshare):
//   - "GFX Library for Arduino" (moononournation), con soporte CO5300 QSPI
//   - "SensorLib" (Lewis He), driver tactil CST9217
//
// Original 1.75: ESP32S3 Dev Module | Flash 16MB | PSRAM OPI | CDC On Boot
//                Partition 16M Flash (3MB APP/9MB FATFS)
// 1.75C:         ESP32S3 Dev Module | Flash 32MB | PSRAM OPI | CDC On Boot
//                -DBOARD_AMOLED_175C=1 + boards/175c/partitions.csv
//                (tools/build_175c.sh). See PORTING.md and board.h.
// SpotPear 1.28 AI Ball: same as the original 1.75 + -DBOARD_SPOTPEAR_BALL128
//                (experimental; 480 canvas shrunk 2:1 to the 240 panel). See board.h.
//
// Los sprites y la tabla de especies se generan con tools/sprites.py (emit).

#include <Arduino.h>
#include <Wire.h>
#include "Arduino_GFX_Library.h"
#include "pin_config.h"  // pines + capacidades de placa (pin_config.h / board.h); antes que el driver de tactil
#if TOUCH_POLLING
#include "TouchDrvGT911.hpp"
#else
#include "TouchDrvCSTXXX.hpp"
#endif
// I2C bus and pins of the touch chip: the shared Wire bus unless the board
// gives the touch its own (SpotPear 1.28 AI Ball: Wire1 on 11/7)
#ifndef TOUCH_WIRE
#define TOUCH_WIRE Wire
#endif
#ifndef TP_SDA
#define TP_SDA IIC_SDA
#define TP_SCL IIC_SCL
#endif
#include <U8g2lib.h>  // fuentes CJK (japones); ver applyLangFont()
#include <esp_sleep.h>
#include <driver/gpio.h>
#include "species.h"
#include "dex.h"
#include "pet.h"
#include "pokeball_sprites.h"  // ekte Pokeball-sprites (48x48 RGB565 + alfa)
#include "sdmon.h"
#include "gbcore.h"
#include "rtcbat.h"
#include "batcurve.h"
#include "nettime.h"
#include "bttime.h"
#include "clockzone.h"
#include "i18n.h"
#include "audio.h"
#include "battle.h"
#include "battle_link.h"
#include "battle_screen.h"
#include "blit.h"
#include "power.h"
#include "bootbutton.h"
#include "screenlock.h"
#include "trainingcapture.h"
#include <Preferences.h>

// Version del firmware. Subir este numero en cada release (y manifest.json para
// el instalador web). Se muestra en la pantalla de ajustes y por serie al arrancar.
#define FW_VERSION "1.25"

#if defined(BOARD_GUITION_4848S040)
// ST7701S: la secuencia de init viaja por SPI de 3 hilos y los pixels por el
// bus paralelo RGB (DMA). Cableado y porches copiados literalmente de la
// propia config de Arduino_GFX para este modulo (ESP32_4848S040_86BOX_GUITION
// en examples/PDQgraphicstest/Arduino_GFX_dev_device.h); init st7701_type9,
// la probada en el 4848S040.
Arduino_DataBus *bus = new Arduino_SWSPI(
    GFX_NOT_DEFINED /* DC */, LCD_CS, LCD_SCLK, LCD_MOSI, GFX_NOT_DEFINED /* MISO */);
Arduino_ESP32RGBPanel *rgbpanel = new Arduino_ESP32RGBPanel(
    RGB_DE, RGB_VSYNC, RGB_HSYNC, RGB_PCLK,
    RGB_R0, RGB_R1, RGB_R2, RGB_R3, RGB_R4,
    RGB_G0, RGB_G1, RGB_G2, RGB_G3, RGB_G4, RGB_G5,
    RGB_B0, RGB_B1, RGB_B2, RGB_B3, RGB_B4,
    1 /*hsync pol*/, 10 /*front*/, 8 /*pulso*/, 50 /*back*/,
    1 /*vsync pol*/, 10 /*front*/, 8 /*pulso*/, 20 /*back*/,
    0 /*pclk activo flanco pos*/, RGB_PCLK_HZ /*prefer_speed*/, false /*big endian*/);
// rotation 0 = orientacion nativa del modulo (cuadrada, tactil alineado); si
// el montaje fisico gira la pantalla, ajustar aqui y el swapXY del GT911
Arduino_RGB_Display *panel = new Arduino_RGB_Display(
    LCD_WIDTH, LCD_HEIGHT, rgbpanel, 0 /*rotation*/, true /*auto flush*/,
    bus, GFX_NOT_DEFINED /*RST*/, st7701_type9_init_operations, sizeof(st7701_type9_init_operations));
// retroiluminacion del IPS: pin 38, PWM (el CO5300 la lleva interna)
void displaySetBrightness(uint8_t v) {
  static bool attached = false;
  if (!attached) {
    ledcAttach(LCD_BL, 5000, 8);
    attached = true;
  }
  ledcWrite(LCD_BL, v);
}
#elif defined(BOARD_SPOTPEAR_BALL128)
// SpotPear 1.28 AI Ball: GC9A01A 240x240 over SPI. The UI still draws into the
// 480x480 canvas below; Arduino_Canvas_Half::flush() averages every 2x2 block
// into one panel pixel (halfscale.h) and streams the 240x240 frame.
#include "halfscale.h"
Arduino_DataBus *bus = new Arduino_ESP32SPI(LCD_DC, LCD_CS, LCD_SCLK, LCD_MOSI, GFX_NOT_DEFINED /* MISO */);
Arduino_GC9A01 *panel = new Arduino_GC9A01(bus, LCD_RESET, 0 /*rotation*/, true /*ips*/, PANEL_WIDTH, PANEL_HEIGHT);
// backlight is active LOW: duty 255 = off
void displaySetBrightness(uint8_t v) {
  static bool attached = false;
  if (!attached) {
    ledcAttach(LCD_BL, 5000, 8);
    attached = true;
  }
  ledcWrite(LCD_BL, 255 - v);
}
#define HALF_BAND 8  // panel rows per SPI burst (240 % 8 == 0); buffer stays in internal RAM
class Arduino_Canvas_Half : public Arduino_Canvas {
public:
  using Arduino_Canvas::Arduino_Canvas;
  void flush(bool force_flush = false) override {
    if (!_framebuffer) return;
    static uint16_t band[PANEL_WIDTH * HALF_BAND];
    static uint32_t frames = 0, totalUs = 0;
    uint32_t t0 = micros();
    const uint16_t *src = _framebuffer;
    panel->startWrite();  // one SPI transaction for the whole frame
    panel->writeAddrWindow(0, 0, PANEL_WIDTH, PANEL_HEIGHT);
    for (int y = 0; y < PANEL_HEIGHT; y += HALF_BAND) {
      for (int k = 0; k < HALF_BAND; k++, src += 2 * WIDTH)
        halfscaleRows565(src, src + WIDTH, band + k * PANEL_WIDTH, PANEL_WIDTH);
      bus->writePixels(band, PANEL_WIDTH * HALF_BAND);
    }
    panel->endWrite();
    // report the cost once, averaged over the first 30 frames (for the fps note)
    if (frames < 30) {
      totalUs += micros() - t0;
      if (++frames == 30)
        Serial.printf("flush 480->240: %lu us/frame avg over 30 frames (SPI %d MHz)\n",
                      (unsigned long)(totalUs / 30), DISPLAY_BEGIN_HZ / 1000000);
    }
  }
};
#define CANVAS_CLASS Arduino_Canvas_Half
#else
Arduino_DataBus *bus = new Arduino_ESP32QSPI(
  LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
Arduino_CO5300 *panel = new Arduino_CO5300(
  bus, LCD_RESET, 0 /*rotation*/, LCD_WIDTH, LCD_HEIGHT, 6, 0, 0, 0);
void displaySetBrightness(uint8_t v) { panel->setBrightness(v); }
#endif
// Framebuffer completo en PSRAM: dibujamos todo y hacemos flush() (sin parpadeo)
#ifndef CANVAS_CLASS
#define CANVAS_CLASS Arduino_Canvas
#endif
Arduino_Canvas *gfx = new CANVAS_CLASS(LCD_WIDTH, LCD_HEIGHT, panel);

#if TOUCH_POLLING
TouchDrvGT911 touch;
#elif defined(BOARD_SPOTPEAR_BALL128)
TouchDrvCST816 touch;
#else
TouchDrvCST92xx touch;
#endif
// fuente CJK activa: de momento siempre false, la carga llegara con el
// soporte de japones/coreano/chino (ver PR #13)
bool gCjkFont = false;
Pet pet;

// sprite animado de la SD para la especie actual (si existe el archivo)
SdMon mon;          // sprite B/N (respaldo y minijuego si no hay PMD)
PmdMon pmd;         // sprite PMD multi-accion (pantalla principal)
PmdMon evoPmd;      // forma anterior, solo durante el parpadeo de evolucion
int16_t monFor = -2;
bool monShinyFor = false;

// comportamiento del bicho en pantalla
struct {
  uint8_t mode = 0;     // 0 idle, 1 paseo, 2 gesto one-shot
  uint8_t act = PMD_IDLE;
  uint32_t t0 = 0;      // inicio de la animacion en curso
  uint32_t until = 0;   // fin del estado actual
  float x = LCD_WIDTH / 2, targetX = LCD_WIDTH / 2;
} beh;
uint32_t walkLast = 0;  // instante del ultimo paso del paseo (0 = ninguno aun)
#define PET_GROUND 304  // linea de suelo de la mascota
PmdMon galleryPmd;  // sprite grande de la vista detalle de la galeria (PMD/TPK2, legal)

// galeria pokedex
bool galleryOpen = false;
bool galleryDirty = false;
int galleryPage = 0;        // 10 paginas de 16
int16_t galleryDetail = 0;  // dex en vista detalle, 0 = rejilla

bool screenOff = false;       // original 1.75: single PWR; 1.75C: triple-press lock
uint8_t userDim = 0;          // nivel de brillo de ajustes (power.h): 0 alto, 1 medio, 2 bajo
uint8_t standbyDim = 0;       // lys i dvale: 0 hoy, 1 medio, 2 bajo
uint8_t offChoice = 0;        // 0 = 5 min, 1 = 1, 2 = 3, 3 = 10. Apagado real
static const uint32_t OFF_AFTER_MS[4] = { 300000UL, 60000UL, 180000UL, 600000UL };
bool cardOpen = false;        // ficha del bicho (deslizar vertical)
bool kbOpen = false;          // teclado para renombrar al bicho
char nameBuf[12] = "";
uint8_t nameLen = 0;
uint8_t cardPage = 0;         // 0 perfil, 1 stats+medallas
bool clockOpen = false;       // pantalla de ajuste de hora (deslizar abajo)
bool settingsOpen = false;    // soltar / fabrikkinnstilling
bool powerOpen = false;       // Power Settings sub-page (Bright / Dim / Off)
bool bagFromSettings = false; // Item Bag ble åpnet fra Settings
bool partyOpen = false;
bool partyOnBox = false;
uint8_t boxPage = 0;
bool tiltOpen = false;
bool gbOpen = false;
uint32_t playPickUntil = 0;
// ---- v2 (des. 2026): verksted, søvn-titt, klokke fra innstillinger, toast ----
bool craftOpen = false;           // Pokéball-verksted (minispill)
bool forageOpen = false;          // FORAGE sanke-minispill
bool huntOpen = false;            // ITEM HUNT: daglig item-minispill
bool bagOpen = false;             // Item Bag (steiner, Rare Candy, TM/HM)
void startHunt();
void startTravel();
void startCenter();
void centerTap(int16_t x, int16_t y);
void renderCenter();
void travelTap(int16_t x, int16_t y);
void renderTravel();
static void drawTiltBackdrop(uint8_t b, uint32_t now);
static void drawOneBattle(int side, int16_t species, bool shiny, int cx, int foot, int maxW, int maxH);
void renderHunt();
void huntTap(int16_t x, int16_t y);
void renderBag();
void renderPower();
void powerTap(int16_t x, int16_t y);
static void eggTimeText(uint32_t s, char *b, size_t n);
void bagTap(int16_t x, int16_t y);
uint32_t sleepPeekUntil = 0;      // sovende Pokémon: skjermen lyst opp av et trykk
bool clockFromSettings = false;   // klokkeskjermen ble åpnet fra Settings
char tpToast[40] = "";            // kort beskjed i statusfeltet
uint32_t tpToastUntil = 0;
void tpShowToast(const char *t, uint32_t ms = 2500) {
  snprintf(tpToast, sizeof(tpToast), "%s", t);
  tpToastUntil = millis() + ms;
}
void startCraft();
void renderCraft();
void craftTap(int16_t x, int16_t y);
void startForage();
void renderForage();
void forageTap(int16_t x, int16_t y);
void drawMonThumb(int16_t dex, bool shiny, int cx, int foot, int maxW, int maxH);
int16_t tiltFinger = -1;
float tiltBerry = 0;
float tiltPlank = 0;
uint8_t tiltScore = 0;
BalanceClock tiltClock;
uint32_t tiltExp = 0;
bool tiltLevelUp = false;
uint32_t tiltUntil = 0;
uint32_t tiltOverUntil = 0;
bool imuOk = false;
uint8_t wildBiome = 0;
int16_t walkFingerX = -1;
uint8_t confirmKind = 1;      // 1 = soltar (release), 2 = borrar NVS
int clockH = 12, clockM = 0;  // hora en edicion

// escena de bano: espuma sobre el bicho y limpieza al reventar
uint32_t bathUntil = 0;
bool bathPending = false;
struct { int16_t x, y; uint8_t r, ph; } bubbles[14];
uint32_t feedMenuUntil = 0;   // selector de comida abierto hasta este millis

// minijuego "toques": mantener la pokeball en el aire
bool travelOpen = false;
bool centerOpen = false;  // POKECENTER-minispill  // reise-minispill (Hurdles): tilfeldig nytt sted
uint32_t gameOverUntil = 0;
float ballX, ballY, ballVX, ballVY, gamePetX;
uint32_t lastGameStep = 0;  // ultima llamada a stepGame(): fisica por tiempo real, no por frame
uint16_t gameScore;  // 16 bits: con uint8_t volvia a 0 al pasar de 255 (#48)
uint8_t gameMisses;
float hitX, hitY;             // ultimo golpe (anillo de impacto)
uint32_t hitTime = 0;
bool gameNewHi = false;

// saco de entrenamiento (entrena la fuerza)
bool sackOpen = false;
uint32_t sackUntil = 0, sackOverUntil = 0;
uint16_t sackHits = 0;
float sackShake = 0;
uint8_t sackGain = 0;
bool sackNewHi = false;

// las 9 especies con sprite propio en flash (respaldo sin SD): dex -> indice
int flashIdxForDex(int16_t dex) {
  static const int8_t IDX[10] = { -1, 3, 4, 5, 0, 1, 2, 6, 7, 8 };
  return (dex >= 1 && dex <= 9) ? IDX[dex] : -1;
}

#define CX (LCD_WIDTH / 2)  // centro de la pantalla redonda
#define CY (LCD_HEIGHT / 2)
// desplazamiento horizontal de la UI respecto al diseno original de 466 px (centro 233):
// 0 en Waveshare, 7 en 480x480. Se suma a toda x literal de cajas, botones y zonas tactiles
#define UI_DX (CX - 233)
#define PET_CY 202  // centro vertical del sprite
#define GB_EXIT_X (CX - 60)
#define GB_EXIT_Y 16
#define GB_EXIT_W 120
#define GB_EXIT_H 40

// Yellow "forget a move" card. Draw and hit-testing share these numbers.
#define MV_DLG_X (70 + UI_DX)
#define MV_DLG_Y 72
#define MV_DLG_W 326
#define MV_DLG_H 340
#define MV_BTN_X (88 + UI_DX)
#define MV_BTN_W 290
#define MV_BTN_H 44
#define MV_BTN0_Y 148
#define MV_BTN_STEP 50
#define MV_SKIP_Y (MV_BTN0_Y + 4 * MV_BTN_STEP)

static const uint16_t INK_K = 0x18C4;  // spriteColor('k')

// botones de icono siguiendo el arco inferior de la pantalla redonda
// (los exteriores van mas altos para no salirse del circulo)
struct Btn {
  int16_t cx, cy;
  const char *const *icon;
};
Btn buttons[5] = {
  { 108 + UI_DX, 392, SPR_ICON_FOOD },   // comer
  { 170 + UI_DX, 404, SPR_ICON_PLAY },   // jugar
  { 233 + UI_DX, 408, SPR_ICON_LIGHT },  // luz
  { 295 + UI_DX, 404, SPR_ICON_CLEAN },  // bano
  { 358 + UI_DX, 392, SPR_ICON_VS },    // PvP
};
#define BTN_COUNT 5
#define BTN_HALF 26  // boton de 52x52
#define BTN_HIT 36   // radio tactil (un poco mas generoso)
// Innstillinger: høyre side, under headeren og over stell-raden.
#define SET_ROW_X (CX - 120)
#define SET_ROW_W 240
#define SET_ROW_H 42

// grietas del huevo (pixeles 'k' sobre el sprite)
static const uint8_t CRACK1[][2] = { {15,8},{16,9},{15,10} };
static const uint8_t CRACK2[][2] = { {11,13},{12,14},{11,15},{20,12},{19,13},{20,14} };
// estrellas del modo noche
static const uint16_t STARS[][2] = { {120,140},{330,120},{370,210},{95,230},{280,90},{160,95} };

bool wasPressed = false;
// eleccion de inicial (primera partida): Bulbasaur / Charmander / Squirtle, 3 filas
static const int16_t STARTER_DEX[3] = { 1, 4, 7 };
#define STARTER_ROW_Y 110
#define STARTER_ROW_H 70
#define STARTER_ROW_GAP 8
// boton-CTA de evolucion (centrado, mitad de pantalla)
#define EVO_BTN_W 256
#define EVO_BTN_H 64
#define EVO_BTN_X (CX - EVO_BTN_W / 2)
#define EVO_BTN_Y 172
// boton-CTA de despedida (mas ancho: lleva el nombre + frase)
#define FAR_BTN_W 408
#define FAR_BTN_H 58
#define FAR_BTN_X (CX - FAR_BTN_W / 2)
#define FAR_BTN_Y 176
// el CST9217 avisa por el pin INT cuando hay datos tactiles; lo usamos para no
// leer el bus I2C mientras el chip esta dormido (esa lectura se colgaba ~1s)
volatile bool gTouchIrq = false;
#if BOARD_AMOLED_175C
static portMUX_TYPE touchIrqMux = portMUX_INITIALIZER_UNLOCKED;
void IRAM_ATTR touchIsr() {
  portENTER_CRITICAL_ISR(&touchIrqMux);
  gTouchIrq = true;
  portEXIT_CRITICAL_ISR(&touchIrqMux);
}
static bool takeTouchIrq() {
  portENTER_CRITICAL(&touchIrqMux);
  bool pending = gTouchIrq;
  gTouchIrq = false;
  portEXIT_CRITICAL(&touchIrqMux);
  return pending;
}
static TrainingCapture trainingCapture;
static bool trainingCaptureReady = false;
static bool trainingNeedsRelease = false;
#else
void IRAM_ATTR touchIsr() { gTouchIrq = true; }
#endif
uint32_t lastRender = 0;
uint32_t sdEpoch = 0;  // +1 cada vez que se recarga la SD (las miniaturas cambian)
// proteccion del AMOLED: atenuado por inactividad
uint32_t lastInteract = 0;
uint8_t dimStage = 0;        // 0 despierto, 1 atenuado (90s), 2 casi apagado (5min)
bool swallowGesture = false; // el toque que despierta no acciona nada
bool autoSlept = false;      // sovnet av 15 min uten berøring, ikke av lysknappen
#define PET_IDLE_SLEEP_MS (15UL * 60UL * 1000UL)
uint32_t holdStart = 0;     // pulsacion larga sobre el bicho
uint32_t confirmUntil = 0;  // dialogo "soltar?" activo hasta este millis
uint8_t choiceKind = 0;     // dialogo de decision: 0 ninguno, 1 evolucion, 2 despedida
uint32_t choiceUntil = 0;   // se cierra solo a este millis
int16_t tX0, tY0, tXl, tYl; // gesto en curso (inicio y ultima posicion)
uint32_t tStart = 0;
bool holdFired = false;

// BOOT controls and small overlay; all UI/pet changes stay on the loop task.
#if BOARD_AMOLED_175C
BootButton bootButton;
PwrButton pwrButton;
ScreenLock screenLock;
static bool panelSleeping = false;
static bool touchNeedsRelease = false;
#endif
static uint8_t panelBrightness = 255;  // ultimo brillo enviado al panel (255 = forzar el primero)
#if BOARD_AMOLED_175C
static char controlToast[48] = "";
static uint32_t controlToastUntil = 0;
static bool controlToastVisible = false;
#endif

bool screenIsLocked() {
#if BOARD_AMOLED_175C
  return screenLock.locked();
#else
  return false;
#endif
}

#if BOARD_AMOLED_175C
void showControlToast(const char *text, uint32_t duration = 1200) {
  if (screenIsLocked()) return;  // sync/pet/serial feedback cannot wake a pocketed device
  snprintf(controlToast, sizeof(controlToast), "%s", text);
  controlToastUntil = millis() + duration;
  controlToastVisible = true;
  galleryDirty = true;
  screenOff = false;
  wakeUI();
}

// Every renderer flushes through this so hints work on settings/gallery too.
void flushUI() {
#if BOARD_AMOLED_175C
  if (screenLock.blank(millis())) return;  // no QSPI frames after the lock hint
#endif
  bool lockHint = screenIsLocked();
  const char *hint = lockHint ? "Locked" : controlToast;
  if (lockHint || (controlToastVisible && (int32_t)(controlToastUntil - millis()) > 0)) {
    gfx->fillRoundRect(43, 272, 380, 56, 10, RGB565_BLACK);
    gfx->drawRoundRect(43, 272, 380, 56, 10, RGB565_WHITE);
    gfx->setTextColor(RGB565_WHITE);
    setSize(2);
    setCur(centerX(hint, 2), 284);
    printT(hint);
  }
  gfx->flush();
#if BOARD_AMOLED_175C
  screenLock.frameShown(millis());
#endif
}
#else
// Original board: no overlays, the flush is exactly the old one.
inline void flushUI() { gfx->flush(); }
#endif

void startTimePairing();  // 1.75C BOOT long press uses this; defined with the time-sync helpers

#if BOARD_AMOLED_175C
// BOOT double / long press. Double is still free (a resync hook can go here later).
// Long press is the physical equivalent of serial BTPAIR.
void bootDoublePress() { Serial.println("BOOT double: no action in this build"); }
void bootLongPress() { startTimePairing(); }
#endif

void pollBootButton() {
#if BOARD_AMOLED_175C
  if (screenLock.locked()) return;
  BootButton::Action action = bootButton.update(digitalRead(BOOT_BUTTON_PIN) == LOW, millis());
  if (bootButton.active()) { screenOff = false; wakeUI(); }
  if (action == BootButton::SINGLE) {
    audioSetEnabled(!audioEnabled());  // existing NVS tamapoke/snd setting
    Serial.printf("BOOT single: sound %s (saved)\n", audioEnabled() ? "on" : "muted");
    showControlToast(audioEnabled() ? "Sound on" : "Muted");
    if (audioEnabled()) sfxPlay(SFX_TAP);
  } else if (action == BootButton::DOUBLE) {
    bootDoublePress();
  } else if (action == BootButton::LONG) {
    bootLongPress();
  }
#endif
}

// Poll every loop (not the old 250 ms PMU poll, which misses quick presses).
void pollPwrButton() {
#if BOARD_AMOLED_175C
  if (!pwrButton.update(digitalRead(PWR_SENSE_PIN) == PWR_SENSE_PRESSED, millis())) return;
  bool locked = screenLock.toggle();
  // Discard both a partly-entered BOOT gesture and a finger already on the glass.
  bootButton.begin(digitalRead(BOOT_BUTTON_PIN) == LOW, millis());
  wasPressed = false;
  trainingCapture.reset(true);  // discard hits/exit holds across a lock transition
  trainingNeedsRelease = false;
  holdStart = 0;
  holdFired = false;
  swallowGesture = true;
  gTouchIrq = false;
  controlToastVisible = false;
  if (locked) {
    detachInterrupt(digitalPinToInterrupt(TP_INT));
    screenOff = false;  // render only the 600 ms hint, then blank via powerCtx()
    galleryDirty = true;
    lastInteract = millis();
    Serial.println("PWR triple: Locked");
  } else {
    if (panelSleeping) {
      panel->displayOn();  // CO5300 DISPON + SLPOUT, library's 120 ms delays
      panelSleeping = false;
    }
    screenOff = false;
    pinMode(TP_INT, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(TP_INT), touchIsr, FALLING);
    touchNeedsRelease = true;
    gTouchIrq = true;  // one initial sample: swallow any finger held through unlock
    showControlToast("Unlocked");
    Serial.println("PWR triple: Unlocked");
  }
#else
  // Original board: AXP2101 PEK short/long press latch (rtcbat.cpp). Poll every
  // 50 ms; after a toggle ignore presses for 350 ms so one press is one toggle.
  static uint32_t lastPwr = 0, lastToggle = 0;
  uint32_t now = millis();
  if (now - lastPwr >= 50) {
    lastPwr = now;
    if (pwrShortPressed() && now - lastToggle >= 350) {
      lastToggle = now;
      screenOff = !screenOff;
      if (!screenOff) wakeUI();
    }
  }
#endif
}

#if !BOARD_AMOLED_175C
extern bool screenKeyValid;
// Original 1.75: screenOff (PWR or the Off timeout) used to leave the CO5300
// running at brightness 0. Put the panel in DISPOFF + SLPIN like the 1.75C lock,
// and wake it again on the next PWR press. CPU stays in light sleep between
// polls, so pet ticks, EXP and the AXP2101 PWR polling keep running.
static bool panelOffAsleep = false;
void updatePanelOff(uint32_t now) {
  if (screenOff) {
    if (!panelOffAsleep && now - lastRender >= 100) {  // let the last QSPI DMA finish
      panel->setBrightness(0);
      panelBrightness = 0;
      panel->displayOff();  // CO5300 DISPOFF (0x28), SLPIN (0x10)
      panelOffAsleep = true;
    }
  } else if (panelOffAsleep) {
    panel->displayOn();  // CO5300 DISPON + SLPOUT
    panelOffAsleep = false;
    panelBrightness = 255;  // resend the brightness
    lastRender = 0;         // redraw right away
    screenKeyValid = false;
  }
}
#endif

void updateScreenLock(uint32_t now) {
#if BOARD_AMOLED_175C
  // Leave time for the preceding canvas QSPI DMA to finish before sending commands.
  if (screenLock.blank(now) && !panelSleeping && now - lastRender >= 100) {
    panel->setBrightness(0);
    panelBrightness = 0;
    panel->displayOff();  // CO5300 DISPOFF (0x28), SLPIN (0x10); NOT shared DCDC1
    panelSleeping = true;
    Serial.println("Screen lock: CO5300 off/asleep; touch and BOOT ignored");
  }
#endif
}

// ---------- hora por red: Wi-Fi NTP y Bluetooth (nettime.h, bttime.h) ----------
// Todo es opcional: sin credenciales Wi-Fi ni movil emparejado no se enciende
// ninguna radio y el reloj funciona como siempre.
enum ManualSyncState { SYNC_IDLE, SYNC_WAIT_BT_STOP, SYNC_NTP, SYNC_BLE };
static ManualSyncState manualSyncState = SYNC_IDLE;
static uint32_t manualSyncStarted = 0, manualSyncBleCount = 0;
// After a failed Wi-Fi attempt: a manual sync always falls back to BLE, boot only
// when a phone is already paired.
static bool syncBleFallback = true;
static bool pairingFeedback = false;
static uint32_t pairingBleCount = 0;

// Progress of a manual sync (WIFISYNC / BTPAIR / 1.75C BOOT long press): a
// short status plus detail. On the 1.75C the status is also shown as a toast
// for `ms` milliseconds.
void timeSyncNotice(const char *status, const char *detail, uint32_t ms) {
  Serial.printf("Time sync: %s (%s)\n", status, detail);
#if BOARD_AMOLED_175C
  showControlToast(status, ms);  // "Pairing: phone Bluetooth", busy, Time OK, ...
#endif
}

void requestTimeResync() {
  if (manualSyncState != SYNC_IDLE) {
    timeSyncNotice("Already syncing time", "already running", 1200);
    return;
  }
  pairingFeedback = false;
  syncBleFallback = true;
  manualSyncBleCount = btTimeAppliedCount();
  manualSyncStarted = millis();
  manualSyncState = SYNC_WAIT_BT_STOP;
  btTimeStop();  // never run Wi-Fi concurrently with an existing BLE session
  timeSyncNotice("Syncing time...", "queued Wi-Fi NTP, then BLE CTS if needed", 30000);
}

// BTPAIR: 120 s pairing window, existing bonds kept.
void startTimePairing() {
  if (netTimeBusy()) {  // Wi-Fi and BLE never run together
    timeSyncNotice("Busy", "Wi-Fi time sync running, try again in a moment", 1500);
    return;
  }
  manualSyncState = SYNC_IDLE;
  pairingFeedback = true;
  pairingBleCount = btTimeAppliedCount();
  timeSyncNotice("Pairing: phone Bluetooth", "open Settings > Bluetooth on the phone", 5000);
  btSerialCommand("BTPAIR");  // exactly the serial pairing path; preserves bonds
}

// Wi-Fi did not give a time (or there are no credentials): optionally try BLE.
static void startSyncBleFallback() {
  if (syncBleFallback || btTimeHasBond()) {
    manualSyncBleCount = btTimeAppliedCount();
    btTimeStart(45000, false);
    manualSyncState = SYNC_BLE;
    if (syncBleFallback) {
      timeSyncNotice("Syncing time: Bluetooth", "Wi-Fi unavailable; BLE CTS fallback 45s", 60000);
    } else {
      Serial.println("BLE time: advertising 45s for the paired phone (BTSYNC to retry)");
    }
  } else {
    manualSyncState = SYNC_IDLE;
  }
}

// Boot: never waits for the network. The pet starts from the stored clock; a
// Wi-Fi time (if credentials exist) or a paired phone corrects it a moment later,
// and Pet::syncClock() counts only the real gap, never the same minutes twice.
static void startBootTimeSync() {
  syncBleFallback = false;
  manualSyncStarted = millis();
  manualSyncBleCount = btTimeAppliedCount();
  if (netTimeStartAsync()) {
    manualSyncState = SYNC_NTP;
  } else {
    startSyncBleFallback();
  }
}

void pollManualTimeSync() {
  if (manualSyncState == SYNC_WAIT_BT_STOP) {
    // Let at least one UI frame (including DMA) complete before bounded NTP.
    if (millis() - manualSyncStarted < 200) return;
    if (btTimeBusy()) {
      if (millis() - manualSyncStarted > 15000) {
        manualSyncState = SYNC_IDLE;
        timeSyncNotice("Sync failed", "BLE did not stop", 1500);
      }
      return;
    }
    bool started = netTimeStartAsync();  // returns at once; the attempt runs on its own task
    if (started) {
      manualSyncState = SYNC_NTP;
    } else {
      startSyncBleFallback();
    }
  } else if (manualSyncState == SYNC_NTP) {
    uint32_t e = 0;
    NetTimeAsync r = netTimeAsyncTake(&e);
    if (r == NT_OK) {
      rtcSetEpoch(e);  // on this task: the RTC shares the I2C bus with touch and the PMU
      pet.syncClock(rtcEpoch());
      manualSyncState = SYNC_IDLE;
      timeSyncNotice("Time OK", "Wi-Fi NTP", 1500);
    } else if (r == NT_FAIL || r == NT_IDLE) {
      startSyncBleFallback();
    }
  } else if (manualSyncState == SYNC_BLE) {
    if (btTimeAppliedCount() != manualSyncBleCount) {
      manualSyncState = SYNC_IDLE;
      timeSyncNotice("Time OK", "BLE", 1500);
    } else if (!btTimeBusy()) {
      manualSyncState = SYNC_IDLE;
      timeSyncNotice("Sync failed", "Wi-Fi and BLE", 1500);
    }
  }
  if (pairingFeedback) {
    if (btTimeAppliedCount() != pairingBleCount) {
      pairingFeedback = false;
      timeSyncNotice("Bluetooth time OK", "paired phone", 1500);
    } else if (!btTimeBusy()) {
      pairingFeedback = false;
      timeSyncNotice("Pairing window ended", "no time received", 1500);
    }
  }
}

void setup() {
#if defined(BOARD_SPOTPEAR_BALL128)
  // Hold the power latch first: on battery the board switches off without it.
  pinMode(POWER_LATCH_PIN, OUTPUT);
  digitalWrite(POWER_LATCH_PIN, HIGH);
  // Backlight off (active LOW) until the first frame and displaySetBrightness()
  pinMode(LCD_BL, OUTPUT);
  digitalWrite(LCD_BL, HIGH);
#endif
  clockZoneBegin();  // before RTC, NTP, BLE, pet dates, or any civil-time use
  Serial.setRxBufferSize(8192);  // la transferencia a SD llega en bloques de 2 KB
  Serial.begin(115200);
  Serial.setTimeout(20);  // unngå 1 s blokkering i handleSerial() ved USB-støy
  // CRITICO: sin esto, Serial.print BLOQUEA el juego cuando no hay un
  // monitor serie abierto en el host (el bufer TX del USB CDC se llena
  // y nadie lo vacia) -> con timeout 0 los mensajes se descartan
  Serial.setTxTimeoutMs(0);
  Serial.printf("TamaPoke fw v%s (%s)\n", FW_VERSION, BOARD_NAME);
  Serial.printf("Timezone %s, selftest=%s\n",
                clockZoneName()[0] ? clockZoneName() : "(none, UTC pass-through)",
                clockZoneSelfTest() ? "PASS" : "FAIL");
  loadLang();  // idioma guardado (ES por defecto)
  Wire.begin(IIC_SDA, IIC_SCL);
  imuBegin();
  // CST9217 (tactil), AXP2101 (PMU) y PCF85063 (RTC) comparten este bus I2C.
  // Red de seguridad para PMU/RTC (SensorLib NO respeta este timeout en el
  // tactil; el cuelgue del tactil dormido se resuelve gateando por INT, ver
  // handleTouch).
  Wire.setTimeOut(50);
  // Ese es el timeout del bus. SensorLib lee con requestFrom() + readBytes(), y
  // readBytes() usa el de Stream (setTimeout, con "o" minuscula), 1000 ms por
  // defecto: si el chip dormido devuelve menos bytes, el bucle se congelaba 1 s
  // (#46). requestFrom() es sincrono, asi que los bytes ya estan o no llegaran.
  Wire.setTimeout(20);
  TOUCH_WIRE.setTimeout(20);  // la SpotPear lleva el tactil en Wire1

#if HAS_PMU
  // CRITICO: encender la alimentacion del panel (BLDO1=OLED VDD 3.3V) ANTES de
  // inicializar el display. Si el PMU se reseteo (drenaje total), este rail
  // queda OFF y la pantalla se ve negra aunque el resto de la placa funcione.
  pmuEnablePanel();
#endif

  // QSPI a 80MHz en la Waveshare (por defecto 40): el flush del framebuffer es
  // el cuello de botella del fps (~56ms a 40MHz). El panel RGB usa el
  // prefer_speed del rgbpanel (RGB_PCLK_HZ). Si mostrara basura, bajarlo.
  if (!gfx->begin(DISPLAY_BEGIN_HZ)) Serial.println("gfx->begin() fallo");
  {  // nivel de brillo guardado (ajustes)
    Preferences p;
    p.begin("tamapoke", true);
    userDim = p.getUChar("bri", 0) % BRIGHT_LEVELS;
    standbyDim = p.getUChar("sbri", 0) % BRIGHT_LEVELS;
    offChoice = p.getUChar("soff", 0) % 4;
    wildBiome = p.getUChar("wbio", 0) % 6;
    pet.wildBiome = wildBiome;
    p.end();
  }
  displaySetBrightness(180);
  applyLangFont();  // fuente del idioma guardado (clasica salvo CJK)

#if TOUCH_POLLING
  // GT911: el modulo no saca INT ni RESET (piernas a nivel fijo), se sondea por
  // I2C desde handleTouch. begin() solo comprueba presencia y lee la resolucion.
  bool touchOk = false;
  for (int i = 0; i < 3 && !touchOk; i++) {  // a veces falla al primer intento
    touchOk = touch.begin(TOUCH_WIRE, TOUCH_ADDR, TP_SDA, TP_SCL);
    if (!touchOk) delay(150);
  }
  if (!touchOk) Serial.println("GT911 no detectado");
  touch.setMaxCoordinates(LCD_WIDTH, LCD_HEIGHT);
  // orientacion nativa del modulo; si el montaje gira el tactil, ajustar
  // (setMirrorXY / setSwapXY) tras probar en la placa
  touch.setMirrorXY(false, false);
#else
  touch.setPins(TP_RESET, TP_INT);
  bool touchOk = false;
  for (int i = 0; i < 3 && !touchOk; i++) {  // a veces falla al primer intento
    touchOk = touch.begin(TOUCH_WIRE, TOUCH_ADDR, TP_SDA, TP_SCL);
    if (!touchOk) delay(150);
  }
#if defined(BOARD_SPOTPEAR_BALL128)
  if (!touchOk) Serial.println("CST816 no detectado");
  // CST816 reports panel pixels (0..239); handleTouch() scales them to the 480 canvas
  touch.setMaxCoordinates(PANEL_WIDTH, PANEL_HEIGHT);
  touch.setMirrorXY(false, false);
  touch.setSwapXY(false);
#else
  if (!touchOk) Serial.println("CST9217 no detectado");
  // begin() deja el chip en modo comando (lee la identidad y no sale);
  // hace falta un reset por hardware para que vuelva a reportar toques
  touch.reset();
  touch.setMaxCoordinates(LCD_WIDTH, LCD_HEIGHT);
  touch.setMirrorXY(true, true);  // panel montado 180 deg; same on official 1.75C widgets demo
#endif
  // INT activo-bajo: salta cuando hay datos. Gatea las lecturas I2C (ver loop)
  pinMode(TP_INT, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(TP_INT), touchIsr, FALLING);
#endif

  pet.begin();
  sdBegin();  // debe ir despues de gfx->begin(): en Guition el SD comparte SCK/MOSI con la pantalla
  thumbs.load();

  // reloj real: aplica el tiempo que estuvo apagado
  rtcBegin();
  batBegin();
  pwrSetup();
  uint32_t e = rtcEpoch();
  // Des. 2026: ny klokke / nyflashet firmware får automatisk norsk tid fra
  // byggetidspunktet. En gyldig RTC som er NYERE enn bygget røres aldri.
  {
    uint32_t built = rtcBuildEpoch();
    uint32_t seen0 = pet.savedEpoch();
    if (built && (e == 0 || e < built)) {
      uint32_t seed = built > seen0 ? built : seen0;  // tiden går aldri bakover
      rtcSetEpoch(seed);
      uint32_t got = rtcEpoch();
      Serial.printf("RTC %s: satt fra byggetid til %u\n", e ? "eldre enn bygget" : "uten tid", seed);
      if (got || e == 0) {
        // korrigering, ikke ekte tid som har gått: ingen 2-ukers forfall
        pet.setClock(got ? got : seed);
        e = got ? got : seed;
      }
#if !HAS_RTC
      if (!got) e = seed;
#endif
    }
  }
  if (e == 0) {
    // Sin pila de respaldo, el PCF85063 pierde la hora al cortar la
    // alimentacion. Sembrar siempre la fecha fija haria RETROCEDER el tiempo de
    // juego respecto a lo ya guardado, y eso rompe la racha, la edad y la hora
    // de la escena. Se siembra con la ultima hora vista, si es posterior, para
    // que el tiempo no vaya nunca hacia atras. Los minutos apagado se pierden
    // igual (sin RTC no hay forma de saberlos), pero nada se descuadra.
    uint32_t seed = 1767225600UL;             // RTC virgen de verdad
    uint32_t seen = pet.savedEpoch();         // usa la NVS que pet ya tiene abierta
    if (seen > seed) seed = seen;
    rtcSetEpoch(seed);
    e = rtcEpoch();
    Serial.printf("RTC sin hora: sembrado en %u%s\n", seed,
                  seen > 1767225600UL ? " (desde la ultima hora guardada)" : "");
  }
  // Hora por red, solo si se ha configurado: el arranque ya no espera. La mascota
  // arranca con el reloj guardado; con credenciales Wi-Fi en NVS se intenta NTP en
  // segundo plano, y si falla y ya hay un movil emparejado por Bluetooth (BTPAIR)
  // se anuncia 45 s para que ponga la hora. Sin nada de eso no se enciende ninguna radio.
  pet.syncClock(e);
  startBootTimeSync();  // background: Wi-Fi NTP, else the paired phone over BLE

  audioBegin();  // ES8311 + I2S + amplificador (suena un jingle de arranque)

#if BOARD_AMOLED_175C
  pinMode(BOOT_BUTTON_PIN, INPUT_PULLUP);
  bootButton.begin(digitalRead(BOOT_BUTTON_PIN) == LOW, millis());
  pwrButton.begin(digitalRead(PWR_SENSE_PIN) == PWR_SENSE_PRESSED, millis());
  Serial.println("PWR GPIO3 active high: triple=lock/unlock gap=350ms tap<600ms debounce=25ms; hold 4s=hardware off");
  Serial.println("BOOT GPIO0 ready: debounce=25ms single=mute");
  trainingCaptureReady = touchOk && trainingCapture.begin(readTrainingTouch);
  if (!trainingCaptureReady) Serial.println("Strength training: touch capture unavailable");
#endif
  lastInteract = millis();
}

// carga/descarga el sprite de SD cuando cambia la especie
void ensureMon() {
  if (pet.speciesId == monFor && monShinyFor == pet.shiny && !sdDirty) return;
  // los ficheros recien recibidos pueden incluir un thumbs.bin nuevo, que se
  // cargaba solo en setup(): sin esto no se veia en la galeria hasta reiniciar
  if (sdDirty) { thumbs.unload(); thumbs.load(); sdEpoch++; }
  sdDirty = false;
  monFor = pet.speciesId;
  monShinyFor = pet.shiny;
  mon.unload();
  pmd.unload();
  beh.x = beh.targetX = LCD_WIDTH / 2;
  beh.mode = 0;
  beh.until = 0;
  if (pet.speciesId >= 1 && pet.speciesId <= DEX_COUNT) {
    pmd.load(pet.speciesId, pet.shiny);          // principal: PMD
    if (!pmd.loaded) mon.load(pet.speciesId, pet.shiny);  // respaldo: B/N
  }
}

void loop() {
  uint32_t now = millis();
  pet.update(now);
  {
    int16_t hs;
    if (pet.takeMysteryHatch(hs)) {  // Mystery Egg klekket (live eller etter RTC-innhenting)
      char t[40];
      snprintf(t, sizeof(t), "Hatched %s%s!", pet.shiny ? "shiny " : "", dexName(hs));
      tpShowToast(t, 5000);
      wakeUI();
    }
  }
  battleTick(now, pet);
  { uint8_t ru = pet.takeRegionUnlock();
    if (ru == 1) { tpShowToast("Johto unlocked! (251)", 5000); wakeUI(); }
    else if (ru == 2) { tpShowToast("Hoenn unlocked! (386)", 5000); wakeUI(); } }
  linkTick(now, pet);
  if (!battleBusy()) releaseBattleSprites();

  // el amplificador sigue al estado de sueno (la llamada sale sola si no cambia).
  // Aqui cubre todas las vias: el boton de luz, el sueno nocturno y el que llega
  // aplicado desde la progresion offline.
  audioSetSleeping(pet.sleeping);

  // avisa con un sonido cuando el bicho pasa a estar listo para evolucionar
  // (incluye el caso de cumplir al despertar). canEvolveNow es false durmiendo.
  static bool wasEvoReady = false;
  bool evoReady = pet.wantEvolveButton();
  if (evoReady && !wasEvoReady) sfxPlay(SFX_MEDAL);
  wasEvoReady = evoReady;
  // aviso sombrio cuando el bicho esta a punto de escaparse por abandono
  static bool wasRunReady = false;
  bool runReady = pet.canRunawayNow();
  if (runReady && !wasRunReady) sfxPlay(SFX_DENY);
  wasRunReady = runReady;

#if BOARD_AMOLED_175C
  pollPwrButton();  // lock input before handling touch/BOOT in this pass
#endif
  handleTouch();
  handleSerial();
#if BOARD_AMOLED_175C
  pollBootButton();
#endif
  btTimePoll();
  pollManualTimeSync();
  now = millis();  // un NTP manual puede haber esperado (con timeouts acotados)
  ensureMon();
#if BOARD_AMOLED_175C
  updateScreenLock(now);
  now = millis();  // panel sleep/wake commands include controller settling delays
#else
  pollPwrButton();  // original board: same PEK short press as before
  updatePanelOff(now);
#endif

  idleSleepPet(now);
  updateBrightness(now);

  // bateria al limite seguro (sin USB): se guarda la partida y se apaga el PMU antes de que la
  // celda baje mas; el RTC conserva la hora
  if (batShouldShutdown() && !usbPresent()) {
    pet.flushSave();
    displaySetBrightness(0);
    batPowerOff();
  }

  // vuelca el autoguardado periodico SOLO con la pantalla atenuada/apagada o
  // durmiendo: la escritura a NVS congela ~1s ambos cores (caché de flash off),
  // y aqui no hay animacion que se corte ni dedo esperando respuesta. Con 90s
  // de inactividad la pantalla ya atenua, asi que se vuelca enseguida; el uso
  // activo persiste igual por los guardados de cada accion (comer/jugar/...).
  bool lockBlank = false;
#if BOARD_AMOLED_175C
  lockBlank = screenLock.blank(millis());
#endif
  if (pet.savePending() && (screenOff || lockBlank || dimStage >= 1 || pet.sleeping)) {
    pet.flushSave();
  }

  // anota la hora real cada 30 s (se persiste en cada save del juego)
  static uint32_t lastClock = 0;
  if (now - lastClock > 30000) {
    lastClock = now;
    uint32_t e = rtcEpoch();
    if (e) pet.lastSeenEpoch = e;
  }

  // latido de salud cada 5 min (para el soak test; se descarta si no hay monitor)
  static uint32_t lastHealth = 0;
  if (now - lastHealth > 300000) {
    lastHealth = now;
#if BOARD_AMOLED_175C
    Serial.printf("HEALTH up=%lus heap=%u min=%u bat=%d%% mv=%d chg=%d usb=%d dim=%u off=%d locked=%d\n",
                  (unsigned long)(now / 1000), ESP.getFreeHeap(), ESP.getMinFreeHeap(),
                  batPercent(), batMillivolts(), batCharging() ? 1 : 0,
                  usbPresent() ? 1 : 0, dimStage, screenOff ? 1 : 0, screenIsLocked() ? 1 : 0);
#else
    Serial.printf("HEALTH up=%lus heap=%u min=%u bat=%d%% mv=%d chg=%d usb=%d dim=%u off=%d\n",
                  (unsigned long)(now / 1000), ESP.getFreeHeap(), ESP.getMinFreeHeap(),
                  batPercent(), batMillivolts(), batCharging() ? 1 : 0,
                  usbPresent() ? 1 : 0, dimStage, screenOff ? 1 : 0);
#endif
  }

  // Ritmo de dibujo (power.h): 10 fps con el bicho en uso, menos cuanto mas rato sin tocar,
  // 85 ms en juego/saco (margen seguro para que el redibujado no pise el envio DMA del frame
  // anterior: a 40-65 ms solapaba y causaba flashes negros).
  // Con la pantalla apagada no se dibuja: a brillo 0 no se ve nada, pero el redibujado y el
  // flush DMA del framebuffer del lienzo seguian corriendo a 10 fps, y medido son 70 ms de
  // trabajo por cada 100 (46 de ellos solo el volcado). Cada render repinta la escena
  // entera, asi que no queda nada a medias; y al quedarse lastRender congelado, el primer
  // frame tras despertar sale en el acto.
  PowerCtx pc = powerCtx(millis());
  audioSetIdle(!amplifierWanted(pc));  // el amplificador consume en reposo
  batSetPollMs(powerCacheMs(pc));
  uint32_t interval = frameIntervalMs(pc);
  bool drewFrame = false;
  if (interval && now - lastRender >= interval) {
    lastRender = now;
    drewFrame = render();
#if BOARD_AMOLED_175C
    // renderSack's capture worker has joined: only the loop changes hits/UI.
    if (sackOpen && !screenIsLocked()) drainTrainingTouch();
#endif
  }
  // cede la CPU en los pases que no dibujan: sin esto el loop gira a pleno rendimiento
  // entre frames; 1 ms no se nota en el tactil (se lee cada 20 ms) y el frame no se retrasa
  if (!drewFrame) idleWait(pc);
}

// estado de consumo actual (ver power.h)
PowerCtx powerCtx(uint32_t now) {
  PowerCtx c;
  c.idleMs = idleSince(now, lastInteract);
  c.screenOff = screenOff;
#if BOARD_AMOLED_175C
  c.screenOff = c.screenOff || screenLock.blank(now);
#endif
  // sovende Pokémon: dempet skjerm, men et trykk lyser den opp en stund (sleepPeekUntil)
  c.sleeping = pet.sleeping && !timeLeft(sleepPeekUntil);
  c.gameOpen = centerOpen || travelOpen || craftOpen || forageOpen || huntOpen || sackOpen || tiltOpen || battleBusy()
#if HAS_SD
      || gbOpen
#endif
      ;
  c.usb = usbPresent();
  c.charging = batCharging();
  c.batPct = batPercent();
  c.userDim = userDim;
  c.standbyDim = standbyDim;
  c.offAfterMs = OFF_AFTER_MS[offChoice % 4];
  return c;
}

// el usuario ha interactuado: vuelve el ritmo normal de dibujo (sin esperar al proximo
// frame de un ritmo lento) y el amplificador se enciende antes de que suene nada
// Etter 15 min uten berøring legger Pokémonen seg. Skjermen er allerede dempet
// (90 s) og helt av (5 min, samme som PWR). Lysknappen er fortsatt manuell søvn.
// Des. 2026: Pokémon-en sover KUN automatisk om natta (23:00-07:59 norsk tid) og
// våkner av seg selv kl. 08. Ingen automatisk søvn på dagtid lenger (Sleep-knappen
// virker fortsatt). Den legger seg først når ingen meny/kamp er åpen og klokka har
// vært urørt i minst ett minutt.
void idleSleepPet(uint32_t now) {
  if (!pet.sleeping) autoSlept = false;
  bool uiIdle = !(centerOpen || travelOpen || craftOpen || forageOpen || huntOpen || bagOpen || sackOpen || tiltOpen || battleBusy() || galleryOpen || kbOpen ||
                  clockOpen || cardOpen || settingsOpen || powerOpen || partyOpen
#if HAS_SD
                  || gbOpen
#endif
                  );
  if (feedMenuUntil || confirmUntil || choiceKind || pet.movePrompt() || playPickUntil) uiIdle = false;
  if (idleSince(now, lastInteract) < 60000UL) uiIdle = false;
  static uint32_t lastCheck = 0;
  if (now - lastCheck < 1000) return;
  lastCheck = now;
  pet.nightCheck(uiIdle);
}

void wakeUI() {
  if (screenIsLocked()) return;
  uint32_t now = millis();
  uint32_t iv = frameIntervalMs(powerCtx(now));
  bool slow = !iv || iv > 100;  // pantalla apagada o ritmo lento: se dibuja ya, sin esperar al frame
  lastInteract = now;
  // el frame forzado respeta los 85 ms entre redibujados (si no, solapa el DMA del anterior)
  if (slow) lastRender = (now - lastRender >= 85) ? 0 : lastRender - 15;
  audioSetIdle(false);
}

// brillo segun sueno + inactividad (proteccion del AMOLED) y bateria
void updateBrightness(uint32_t now) {
#if BOARD_AMOLED_175C
  if (panelSleeping) return;  // brightness/auto-dim must never wake a sleeping panel
#endif
  // los eventos visibles despiertan la pantalla solos
  if (!screenOff && (pet.evolving() || pet.ceremony || pet.eating() || pet.showHeart())) {
    if (dimStageFor(idleSince(now, lastInteract), pet.sleeping) != DIM_AWAKE) wakeUI();
    else lastInteract = now;
  }
#if !BOARD_AMOLED_175C
  // 5 min uten berøring: samme av-tilstand som PWR (screenOff). Dvale etter
  // 1 min mens den sover blir på lysstyrke 8, så et trykk fortsatt vekker den.
  if (!screenOff && idleSince(now, lastInteract) > OFF_AFTER_MS[offChoice % 4])
    screenOff = true;
#endif
  PowerCtx c = powerCtx(now);
  dimStage = dimStageFor(c.idleMs, c.sleeping);
  uint8_t target = brightnessFor(c);
  if (target != panelBrightness) {
    panelBrightness = target;
    displaySetBrightness(target);
  }
}

// Pausa de un pase del bucle que no ha dibujado. Con la pantalla apagada, o encendida pero casi
// apagada (5 min sin tocar), y sin USB se duerme la CPU (light sleep) hasta el proximo frame o
// 200 ms: despierta por el temporizador o por un toque (el INT del tactil baja). Con USB no, para
// no perder el puerto serie de la tarjeta SD: se mira sin cache, por si se acaba de enchufar.
void idleWait(PowerCtx c) {
#if !TOUCH_POLLING
  // no sleep during a gesture/radio operation or while QSPI DMA is in flight
  bool locked = screenIsLocked();
  // con la pantalla apagada por PWR el tactil no despierta la CPU (#43)
  bool touchWake = !locked && !screenOff;
  bool controlsBusy = false;
#if BOARD_AMOLED_175C
  // PWR must wake at its FIRST edge, then stay awake through
  // debounce/releases/the next-click window.
  controlsBusy = pwrButton.active() || (!locked && bootButton.active());
#endif
  bool syncBusy = manualSyncState != SYNC_IDLE || btTimeBusy();
  if (!controlsBusy && !syncBusy && lightSleepAllowed(c) && millis() - lastRender >= 100 && !audioBusy()) {
    c.usb = usbPresentNow();
    if (!lightSleepAllowed(c)) { delay(idleDelayMs(c)); return; }
    if (touchWake && digitalRead(TP_INT) == LOW) { gTouchIrq = true; delay(1); return; }
#if BOARD_AMOLED_175C
    if (digitalRead(PWR_SENSE_PIN) == PWR_SENSE_PRESSED ||
        (!locked && digitalRead(BOOT_BUTTON_PIN) == LOW)) { delay(1); return; }
#endif
    uint32_t ms = POWER_SLEEP_MS;
    uint32_t iv = frameIntervalMs(c);
    if (iv) {
      uint32_t due = lastRender + iv - millis();
      if ((int32_t)due < (int32_t)ms) ms = (int32_t)due > 1 ? due : 1;
    }
    esp_sleep_enable_timer_wakeup((uint64_t)ms * 1000);
    if (touchWake) gpio_wakeup_enable((gpio_num_t)TP_INT, GPIO_INTR_LOW_LEVEL);
#if BOARD_AMOLED_175C
    gpio_wakeup_enable((gpio_num_t)PWR_SENSE_PIN, GPIO_INTR_HIGH_LEVEL);
    if (!locked) gpio_wakeup_enable((gpio_num_t)BOOT_BUTTON_PIN, GPIO_INTR_LOW_LEVEL);
#endif
    esp_sleep_enable_gpio_wakeup();
    esp_light_sleep_start();
#if BOARD_AMOLED_175C
    gpio_wakeup_disable((gpio_num_t)PWR_SENSE_PIN);
    if (!locked) gpio_wakeup_disable((gpio_num_t)BOOT_BUTTON_PIN);
#endif
    if (touchWake) {
      gpio_wakeup_disable((gpio_num_t)TP_INT);
      gpio_set_intr_type((gpio_num_t)TP_INT, GPIO_INTR_NEGEDGE);
      if (digitalRead(TP_INT) == LOW) gTouchIrq = true;
    }
    return;
  }
#endif
  delay(idleDelayMs(c));
}

// ---------- consola serie (provision de SD + depuracion) ----------

void handleSerial() {
  if (!Serial.available()) return;
  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.length() == 0) return;
#if BOARD_AMOLED_175C
  if (line == "LOCK?") {
    Serial.printf("LOCK locked=%d panel_sleep=%d pwr=%d\n", screenLock.locked() ? 1 : 0,
                  panelSleeping ? 1 : 0,
                  digitalRead(PWR_SENSE_PIN) == PWR_SENSE_PRESSED ? 1 : 0);
    return;
  }
#endif
  if (sdSerialCommand(line)) return;
  if (clockZoneSerialCommand(line)) return;
  if (netSerialCommand(line)) return;
  if ((line == "BTPAIR" || line == "BTSYNC" || line == "BTCLR" || line.startsWith("BTHEAP")) &&
      manualSyncState == SYNC_NTP) {
    Serial.println("ERR Wi-Fi time sync running, try again in a moment");  // Wi-Fi and BLE never overlap
    return;
  }
  if (line == "BTPAIR") { startTimePairing(); return; }
  if (line == "BTSYNC" || line == "BTCLR") {
    manualSyncState = SYNC_IDLE;
    pairingFeedback = false;
  }
  if (btSerialCommand(line)) return;

  if (line == "HATCH") {
    pet.eggTap(); pet.eggTap(); pet.eggTap();
    Serial.println("DONE");
  } else if (line.startsWith("SPEC ")) {
    int n = line.substring(5).toInt();
    if (n >= 1 && n <= DEX_COUNT) {
      pet.prevSpeciesId = pet.speciesId;
      pet.speciesId = n;
      Serial.printf("especie #%d %s\n", n, DEX_TBL[n].name);
    }
    Serial.println("DONE");
  } else if (line.startsWith("LVL ")) {
    uint16_t lv = (uint16_t)line.substring(4).toInt();
    if (lv < 1) lv = 1;
    if (lv > 999) lv = 999;
    uint16_t before = pet.level();
    pet.xp = xpToReachLevel(lv, (pet.speciesId >= 1 && pet.speciesId <= DEX_COUNT) ? DEX_TBL[pet.speciesId].growth : 0);
    if (pet.level() > before) pet.offerLevelMoves(before, pet.level());
    Serial.printf("level=%u\n", (unsigned)pet.level());
    Serial.println("DONE");
  } else if (line == "FIGHT") {
    battleOpenMenu();
    Serial.println("OK");
  } else if (line == "WX" || line.startsWith("WX ")) {
    // WX = vis vaeret; WX n = sett vaer n (0 opphold .. 8 sno) i 2 timer, for testing
    if (line.length() > 3) {
      int w = line.substring(3).toInt();
      if (w >= 0 && w < W_COUNT) {
        pet.weather = (uint8_t)w;
        pet.weatherBiome = pet.wildBiome % 6;
        pet.weatherMins = WEATHER_MIN_MINUTES;
        pet.markSave();
      }
    }
    Serial.printf("weather=%u %s (now %s) biome=%u left=%umin mood=%d\n", pet.weather, weatherName(pet.weather),
                  weatherName(pet.weatherNow()), pet.weatherBiome, pet.weatherMins, pet.weatherMood());
  } else if (line.startsWith("TIME ")) {
    uint32_t e = (uint32_t)line.substring(5).toInt();
    rtcSetEpoch(e);
    pet.setClock(e);
    Serial.printf("rtc=%u\n", rtcEpoch());
    Serial.println("DONE");
  } else if (line.startsWith("RTCSET ")) {  // solo RTC (simular apagados en pruebas)
    rtcSetEpoch((uint32_t)line.substring(7).toInt());
    Serial.printf("rtc=%u\n", rtcEpoch());
    Serial.println("DONE");
  } else if (line == "TIME") {
    uint32_t epoch = rtcEpoch();
    struct tm local = {};
    char stamp[32] = "invalid";
    if (clockLocalTime(epoch, local)) strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S", &local);
    Serial.printf("rtc=%lu local=%s tz=%s scene_hour=%d age_min=%lu clock_selftest=%s fw=%s\n",
                  (unsigned long)epoch, stamp, clockZoneName()[0] ? clockZoneName() : "none", sceneHour(),
                  (unsigned long)pet.ageMinutes, clockZoneSelfTest() ? "PASS" : "FAIL", FW_VERSION);
    Serial.println("DONE");
  } else if (line == "GAL") {
    galleryOpen = !galleryOpen;
    galleryDetail = 0;
    galleryDirty = true;
    if (!galleryOpen) galleryPmd.unload();
    Serial.println("DONE");
  } else if (line == "EGGS") {
    // simula 20 tiradas de huevo (no cambia el estado del juego)
    for (int i = 0; i < 20; i++) {
      int16_t d = pet.pickEggSpecies();
      Serial.printf("%d:%s(r%u) ", d, DEX_TBL[d].name, DEX_TBL[d].rarity);
    }
    Serial.println();
    Serial.println("DONE");
  } else if (line == "SHINY") {  // alterna shiny del actual (pruebas)
    pet.shiny = !pet.shiny;
    Serial.printf("shiny=%d\n", pet.shiny);
    Serial.println("DONE");
  } else if (line.startsWith("NICK ")) {
    pet.rename(line.substring(5).c_str());
    Serial.printf("nick=%s\n", pet.nick);
    Serial.println("DONE");
  } else if (line == "CAREDAY") {  // simula un dia nuevo cuidado (pruebas)
    pet.setClock(pet.lastSeenEpoch + 86400);
    pet.caress();
    Serial.printf("streak=%u bond=%u medals=0x%X\n", pet.streak, pet.bond, pet.medals);
    Serial.println("DONE");
  } else if (line == "BYE" || line == "RUN") {
    Serial.println("DISABLED: Pokemon never leave");  // des. 2026: ingen farvel/rømning
  } else if (line == "BEEP") {
    sfxPlay(SFX_HATCH);  // prueba de audio
    Serial.println("DONE");
  } else if (line == "ABANDON") {
    pet.dbgRunawayReady();  // fuerza el estado "lista para escaparse" (test del boton)
    Serial.println("DONE");
  } else if (line == "WIPE") {
    pet.factoryReset();     // borra NVS y reinicia -> partida nueva (eleccion de inicial)
    Serial.println("DONE");
    delay(100);
    ESP.restart();
  } else if (line == "REG") {
    int16_t cap = pet.dexCap();
    Serial.printf("pokedex %u/%d:", pet.registeredCount(), (int)cap);
    for (int i = 1; i <= cap; i++)
      if (pet.isRegistered(i)) Serial.printf(" %d", i);
    Serial.println();
    Serial.println("DONE");
#if BOARD_AMOLED_175C
  } else if (line == "TRAINTRACE ON" || line == "TRAINTRACE OFF" || line == "TRAINTRACE?") {
    if (line != "TRAINTRACE?") trainingCapture.setTracing(line == "TRAINTRACE ON");
    Serial.printf("TRAINTRACE %s poll=20ms trace_drops=%lu kind=0:error,1:contact,2:release,3:empty,4:cover\n",
                  trainingCapture.tracing() ? "ON" : "OFF", (unsigned long)trainingCapture.traceDropped());
    Serial.println("DONE");
#endif
  } else if (line == "HEALTH") {
    Serial.printf("up=%lus heap=%u min=%u sd=%d mon=%d\n",
                  (unsigned long)(millis() / 1000), ESP.getFreeHeap(),
                  ESP.getMinFreeHeap(), sdReady, pmd.loaded || mon.loaded);
    Serial.println("DONE");
  } else if (line == "GIVEEGG") {
    uint8_t w = pet.addMysteryEgg();
    pet.flushSave();
    Serial.printf("egg=%s party=%u box=%u\n",
                  w == Pet::EGG_PARTY ? "PARTY" : w == Pet::EGG_BOX ? "BOX" : "FULL",
                  pet.partyCount(), pet.boxCount());
    Serial.println("DONE");
  } else if (line == "STATS") {
    Serial.printf("spec=%d nv=%u com=%u fel=%u ene=%u lim=%u desc=%u sd=%d mon=%d bat=%d usb=%d rtc=%u\n",
                  pet.speciesId, pet.level(), pet.fullness, pet.joy, pet.energy,
                  pet.hygiene, pet.careMistakes, sdReady, mon.loaded,
                  batPercent(), usbPresent(), rtcEpoch());
    Serial.printf("peso=%u fue=%u def=%u vel=%u genes=%u/%u/%u tr=%u/%u/%u baya=%d\n",
                  pet.weight, pet.atkStat(), pet.defStat(), pet.speStat(),
                  pet.geneAtk, pet.geneDef, pet.geneSpe,
                  pet.trAtk, pet.trDef, pet.trSpe, pet.berryKnown);
    Serial.printf("shiny=%d streak=%u/%u bond=%u medals=0x%X(%u) nick=%s\n",
                  pet.shiny, pet.streak, pet.bestStreak, pet.bond, pet.medals,
                  pet.totalMedals, pet.nick);
    Serial.printf("party=%u box=%u:", pet.partyCount(), pet.boxCount());
    for (uint8_t i = 0; i < PARTY_SIZE; i++) {
      if (pet.party[i].speciesId == MON_EMPTY) continue;
      if (monIsMysteryEgg(pet.party[i])) Serial.printf(" [%u:EGG(%us)]", i, (unsigned)pet.party[i].xp);
      else if (pet.party[i].speciesId < 0) Serial.printf(" [%u:EGG]", i);
      else Serial.printf(" [%u:#%d Lv%u]", i, pet.party[i].speciesId, (unsigned)Pet::monLevel(pet.party[i]));
    }
    Serial.println();
    Serial.println("DONE");
  }
}

// ---------- entrada tactil ----------

bool inPetZone(int16_t x, int16_t y) {
  return x > 110 + UI_DX && x < 356 + UI_DX && y > 95 && y < 310;
}

#if BOARD_AMOLED_175C
// Retain the legacy getPoint() EMPTY -> no-contact behaviour and 20 ms
// cadence. The 5 ms/strict-release experiment merged taps on real hardware.
// Wire errors are still errors; no I2C or serial printing inside the ISR.
TrainingReport readTrainingTouch() {
  bool irq = takeTouchIrq();
  if (!irq && !trainingCapture.down() && digitalRead(TP_INT) != LOW) return {};
  TrainingReport failed;
  failed.attempted = true; failed.irq = irq;
  Wire.beginTransmission(TOUCH_ADDR);
  if (Wire.endTransmission() != 0) return failed;
  Wire.beginTransmission(TOUCH_ADDR);
  Wire.write(0xD0); Wire.write(0x00);
  if (Wire.endTransmission() != 0) return failed;
  uint8_t b[15] = {};
  size_t n = Wire.requestFrom((uint8_t)TOUCH_ADDR, (size_t)sizeof(b));
  size_t got = Wire.readBytes(b, n > sizeof(b) ? sizeof(b) : n);
  Wire.beginTransmission(TOUCH_ADDR);
  Wire.write(0xD0); Wire.write(0x00); Wire.write(0xAB);
  bool ackOk = Wire.endTransmission() == 0;
  TrainingReport report = decodeTrainingReport(b, got);
  report.irq = irq;
  if (!ackOk || got != sizeof(b)) { report.valid = false; report.kind = TrainingReport::ERROR; }
  return report;
}

// Optional bounded raw trace. Default OFF. Only the loop prints, after the
// worker has joined. Serial TX already has timeout zero; logging cannot block.
void drainTrainingTrace() {
  TrainingTrace trace;
  while (trainingCapture.nextTrace(trace)) {
    const auto &r = trace.report;
    Serial.printf("TRAINRAW ms=%lu irq=%u len=%u kind=%u press=%u xy=%d,%d action=%u raw=",
                  (unsigned long)trace.at, r.irq, r.bytes, (unsigned)r.kind,
                  r.pressed, r.x, r.y, (unsigned)trace.action);
    for (uint8_t byte : r.raw) Serial.printf("%02X", byte);
    Serial.println();
  }
}

void leaveSack() {
  bool held = trainingCapture.down();
  sackOpen = false;
  trainingCapture.reset(held);
  wasPressed = false;
  trainingNeedsRelease = held;
  touchNeedsRelease = held;  // never leak an exit hold into the pet/menus
  gTouchIrq = true;
}

void drainTrainingTouch() {
  drainTrainingTrace();
  TrainingEvent event;
  while (trainingCapture.next(event)) {
    wakeUI();
    if (event.action == TrainingTouch::EXIT && !sackOverUntil &&
        trainingBeforeDeadline(sackUntil, event.at)) { leaveSack(); return; }
    // Use capture time, not render/drain time: don't lose a last-moment tap,
    // or credit a tap that happened after the ten-second deadline.
    if (event.action == TrainingTouch::HIT && !sackOverUntil &&
        trainingBeforeDeadline(sackUntil, event.at)) {
      ++sackHits;
      sackShake = 16;
    }
  }
  wasPressed = trainingCapture.down();
}
#endif

// el toque se resuelve al LEVANTAR el dedo para distinguir tap de deslizar
void handleTouch() {
  if (screenIsLocked()) return;  // no touch I2C transactions or actions while locked
#if BOARD_AMOLED_175C
  if (trainingNeedsRelease && trainingCaptureReady) {
    // Swallow the exit contact until the legacy reader reports no point.
    trainingCapture.poll();
    wasPressed = trainingCapture.down();
    if (!trainingCapture.waitingRelease()) {
      trainingNeedsRelease = false; touchNeedsRelease = false; wasPressed = false;
    }
    return;
  }
  if (sackOpen) {
    trainingCapture.poll();  // legacy 20 ms; also serviced during QSPI rendering
    if (!trainingCapture.waitingRelease()) touchNeedsRelease = false;
    drainTrainingTouch();
    return;
  }
#endif
  static uint32_t lastPoll = 0;
  if (millis() - lastPoll < 20) return;  // 50 Hz le sobra a un dedo
  lastPoll = millis();
  // Pantalla apagada con PWR (1.75 original): solo PWR la enciende. Un roce en
  // el bolsillo la encendia y gastaba la bateria (#43). El atenuado normal por
  // inactividad (dimStage) si se despierta tocando.
  if (screenOff) {
    gTouchIrq = false;
    wasPressed = false;
    return;
  }
#if HAS_SD
  if (gbOpen) {
    int16_t x, y;
    bool pressed = false;
#if TOUCH_POLLING
    gTouchIrq = true;
#endif
#if BOARD_AMOLED_175C
    if (takeTouchIrq() || wasPressed) {
#else
    if (gTouchIrq || wasPressed) {
      gTouchIrq = false;
#endif
      TOUCH_WIRE.beginTransmission(TOUCH_ADDR);
      if (TOUCH_WIRE.endTransmission() == 0)
        pressed = touch.getPoint(&x, &y, 1) > 0;
    }
#if defined(BOARD_SPOTPEAR_BALL128)
    if (pressed) {
      x = constrain(x, 0, PANEL_WIDTH - 1) * 2;
      y = constrain(y, 0, PANEL_HEIGHT - 1) * 2;
    }
#endif
    if (pressed) {
      wakeUI();
      if (x >= GB_EXIT_X && x < GB_EXIT_X + GB_EXIT_W &&
          y >= GB_EXIT_Y && y < GB_EXIT_Y + GB_EXIT_H) {
        gbCoreSetKeys(0);
        wasPressed = false;
        gbStop();
        return;
      }
      gbCoreSetKeys(gbCoreTouchKeys(x, y));
    } else gbCoreSetKeys(0);
    wasPressed = pressed;
    return;
  }
#endif
  // solo tocamos el bus si el chip aviso por INT o si el dedo sigue abajo (hay
  // que detectar el levantamiento). Leer el CST9217 dormido se colgaba ~1s y
  // congelaba el loop entero; SensorLib no respeta el timeout de Wire.
#if TOUCH_POLLING
  // GT911: sin linea INT no hay aviso; se sondea cada pase (arriba ya esta
  // estrangulado a 50 Hz y sin toque la lectura es 1 byte por I2C)
  gTouchIrq = true;
#endif
#if BOARD_AMOLED_175C
  if (!takeTouchIrq() && !wasPressed) return;
#else
  if (!gTouchIrq && !wasPressed) return;
  gTouchIrq = false;
#endif
  // Un ciclo de solo direccion antes de leer. Sin esto, getPoint() se colgaba
  // exactamente 1000 ms (el timeout por defecto del driver I2C, que SensorLib no
  // acota) y congelaba el loop entero: es lo que se percibia como "el minijuego
  // se congela 2-3 segundos al tocar la bola" (issue #16), porque ahi los toques
  // son rapidos y seguidos.
  //
  // Medido en placa, jugando lo mismo (~470 lecturas, marcador ~50):
  //   sin esta linea: 5 parones de 1000 ms en 60 s
  //   con ella:       0
  // El contador de rechazos salio 0 en ambos casos, asi que NO funciona
  // saltandose lecturas cuando el chip no contesta: lo que hace es despertarlo,
  // para que la lectura siguiente no se encuentre el CST9217 dormido.
  TOUCH_WIRE.beginTransmission(TOUCH_ADDR);
  if (TOUCH_WIRE.endTransmission() != 0) return;  // no responde: se reintenta en 20 ms
  int16_t x, y;
  bool pressed = touch.getPoint(&x, &y, 1) > 0;
#if defined(BOARD_SPOTPEAR_BALL128)
  // panel pixel (0..239, edge reads clamped) -> 480 canvas the UI is laid out in
  x = constrain(x, 0, PANEL_WIDTH - 1) * 2;
  y = constrain(y, 0, PANEL_HEIGHT - 1) * 2;
#endif
#if BOARD_AMOLED_175C
  if (touchNeedsRelease) {
    wasPressed = pressed;
    if (!pressed) touchNeedsRelease = false;
    return;
  }
#endif

  walkFingerX = (gBattle.phase == BP_WALK && pressed) ? x : -1;

#if !BOARD_AMOLED_175C
  // Original board: retain its existing touch/exit policy.
  if (sackOpen) {
    if (pressed && !wasPressed) {
      wakeUI();
      if (y < 72) sackOpen = false;  // tocar arriba = abandonar
      else sackTap();
    }
    wasPressed = pressed;
    return;
  }
  if (tiltOpen) {
    if (pressed) {
      wakeUI();
      if (!wasPressed && y < 60) {
        tiltOpen = false;
        tiltOverUntil = 0;
      } else tiltFinger = x;
    } else tiltFinger = -1;
    wasPressed = pressed;
    return;
  }
#endif

  if (pressed && !wasPressed) {  // empieza el gesto
    tX0 = tXl = x;
    // CRAFT BALLS: stopp ballen i det øyeblikket fingeren treffer skjermen
    // (touch-down), ikke når fingeren slippes. Ellers rakk ballen å gå videre
    // mens fingeren lå nede. Kantutløst, så holding ikke gir nytt trykk.
    tY0 = tYl = y;
    tStart = millis();
    holdFired = false;
    // si estaba a oscuras, solo despierta. Sovende Pokémon: skjermen er dempet selv
    // når den er "våken", så første trykk hvor som helst bare lyser opp skjermen i
    // 30 s (vekker verken Pokémon-en eller trykker på en knapp)
    bool sleepDim = pet.sleeping && !timeLeft(sleepPeekUntil);
    swallowGesture = (dimStage > 0) || screenOff || sleepDim;
    screenOff = false;
    if (pet.sleeping) sleepPeekUntil = millis() + 30000UL;
    wakeUI();
    // Minispill (CRAFT BALLS / ITEM HUNT): reager i det fingeren treffer skjermen
    // (touch-down), kantutløst. Slippet blir aldri et trykk på skjermen bak.
    if (craftOpen || forageOpen || huntOpen || travelOpen || centerOpen) {
      if (!swallowGesture) {
        if (craftOpen) craftTap(x, y);
        else if (forageOpen) forageTap(x, y);
        else if (huntOpen) huntTap(x, y);
        else if (travelOpen) travelTap(x, y);
        else centerTap(x, y);
      }
      swallowGesture = true;
      lastRender = 0;  // tegn feedback med en gang
    }
  } else if (pressed) {  // sigue apoyado
    tXl = x;
    tYl = y;
    // pulsacion larga sin moverse sobre el bicho -> dialogo de soltar
    if (!holdFired && !swallowGesture && !galleryOpen && !cardOpen && !kbOpen && !clockOpen &&
        !settingsOpen && !powerOpen &&
        !pet.movePrompt() && millis() - tStart > 3000 &&
        abs(tXl - tX0) < 30 && abs(tYl - tY0) < 30 && inPetZone(tX0, tY0) &&
        !pet.isEgg() && !confirmUntil && !pet.ceremony) {
      confirmKind = 1;
      confirmUntil = millis() + 10000;
      holdFired = true;
    }
  } else if (wasPressed) {  // levanta el dedo: resolver gesto
    wakeUI();
    int dx = tXl - tX0, dy = tYl - tY0;
    uint32_t dt = millis() - tStart;
    if (!holdFired && !swallowGesture) {
      if (abs(dx) > 80 && abs(dy) < 70 && dt < 800) onSwipe(dx > 0 ? 1 : -1);
      else if (abs(dy) > 80 && abs(dx) < 70 && dt < 800) onSwipeV(dy > 0 ? 1 : -1);
      else if (dt < 1500 && abs(dx) < 40 && abs(dy) < 40) onTap(tX0, tY0);
    }
  }
  wasPressed = pressed;
}

// deslizar vertical: abre/cierra la ficha del bicho
void openClock();  // prototipo

void onSwipeV(int dir) {
  if (pet.awaitingStarter() || pet.movePrompt()) return;  // bloqueado durante la eleccion de inicial
  if (centerOpen || travelOpen || galleryOpen || kbOpen || sackOpen || tiltOpen || partyOpen || pet.ceremony
#if HAS_SD
      || gbOpen
#endif
      )
    return;
  if (craftOpen || forageOpen || huntOpen || travelOpen || centerOpen) return;
  if (false) return;
  if (bagOpen) {
    bagOpen = false;
    if (bagFromSettings) { bagFromSettings = false; settingsOpen = true; }
    return;
  }  // dra: lukk Item Bag
  if (powerOpen) { powerOpen = false; settingsOpen = true; return; }
  if (settingsOpen) { settingsOpen = false; return; }
  if (clockOpen) {
    clockOpen = false;
    if (clockFromSettings) settingsOpen = true;  // tilbake til Settings
    clockFromSettings = false;
    return;
  }
  if (cardOpen) {
    if (dir < 0) cardOpen = false;  // arriba cierra la ficha
    return;
  }
  if (dir > 0) {                    // dra ned fra toppen: hele Settings-menyen
    if (!confirmUntil && !feedMenuUntil && !choiceKind) settingsOpen = true;
  } else if (!pet.isEgg() && !confirmUntil && !feedMenuUntil) {
    cardOpen = true;                // deslizar arriba: ficha
    cardPage = 0;
  }
}

// deslizar: dir +1 = hacia la derecha
void onSwipe(int dir) {
  if (pet.awaitingStarter() || pet.movePrompt()) return;  // bloqueado durante la eleccion de inicial
  if (centerOpen || travelOpen || craftOpen || forageOpen || huntOpen || bagOpen || kbOpen || clockOpen || settingsOpen || powerOpen || partyOpen || tiltOpen
#if HAS_SD
      || gbOpen
#endif
      )
    return;
  if (cardOpen) {  // dentro de la ficha: cambiar entre las 4 paginas
    int p = (int)cardPage + (dir > 0 ? -1 : 1);  // izquierda avanza
    cardPage = p < 0 ? 0 : (p > 3 ? 3 : p);
    return;
  }
  if (!galleryOpen) {
    if (pet.ceremony || confirmUntil) return;
    if (dir > 0) {
      settingsOpen = true;  // hoyre: innstillinger
      return;
    }
    galleryOpen = true;     // venstre: pokedex
    galleryPage = 0;
    galleryDetail = 0;
    galleryDirty = true;
    return;
  }
  if (galleryDetail) {  // en detalle: volver a la rejilla
    galleryDetail = 0;
    galleryPmd.unload();
    galleryDirty = true;
    return;
  }
  int np = galleryPage - dir;  // deslizar a la izquierda avanza pagina
  if (np < 0) {                // retroceder desde la primera = salir
    galleryOpen = false;
    galleryPmd.unload();
    return;
  }
  int maxP = (pet.dexCap() - 1) / 16;
  if (np > maxP) np = maxP;
  if (np != galleryPage) {
    galleryPage = np;
    galleryDirty = true;
  }
}

void onTap(int16_t x, int16_t y) {
  // Serial.printf("TOUCH %d %d\n", x, y);  // diagnostico (silenciado: satura el log)
  if (pet.awaitingStarter()) {  // primera partida: elegir inicial
    for (int i = 0; i < 3; i++) {
      int ry = STARTER_ROW_Y + i * (STARTER_ROW_H + STARTER_ROW_GAP);
      if (x >= 70 + UI_DX && x <= 396 + UI_DX && y >= ry && y <= ry + STARTER_ROW_H) {
        pet.chooseStarter(STARTER_DEX[i]);
        sfxPlay(SFX_TAP);
        break;
      }
    }
    return;
  }
  if (galleryOpen) {
    galleryTap(x, y);
    return;
  }
  if (kbOpen) {
    keyboardTap(x, y);
    return;
  }
  if (clockOpen) {
    clockTap(x, y);
    return;
  }
  if (powerOpen) {
    powerTap(x, y);
    return;
  }
  if (settingsOpen) {
    settingsTap(x, y);
    return;
  }
  if (partyOpen) {
    partyTap(x, y);
    return;
  }
  if (playPickUntil) {        // Mini Games: TRAVEL / BALANCE / CRAFT / FORAGE / ITEM HUNT / POKECENTER
    if (timeLeft(playPickUntil)) {
      if (y >= 146 && y < 202) {
        if (x < CX) startTravel();
        else startTilt();
      } else if (y >= 208 && y < 264) {
        if (x < CX) startCraft();
        else startForage();
      } else if (y >= 270 && y < 326) {
        if (x < CX) startHunt();
        else startCenter();
      }
    }
    playPickUntil = 0;
    return;
  }
  if (craftOpen || forageOpen || huntOpen || travelOpen || centerOpen) return;  // behandles allerede ved touch-down (handleTouch)
  if (bagOpen) {
    bagTap(x, y);
    return;
  }
  if (pet.ceremony) return;  // durante la despedida no hay botones
  if (battleBusy()) {
    battleScreenTap(x, y, pet);
    return;
  }
  if (pet.movePrompt()) {
    for (int i = 0; i < 4; i++) {
      int y0 = MV_BTN0_Y + i * MV_BTN_STEP;
      if (x >= MV_BTN_X && x < MV_BTN_X + MV_BTN_W && y >= y0 && y < y0 + MV_BTN_H) {
        pet.replaceOfferedMove((uint8_t)i);
        sfxPlay(SFX_TAP);
        return;
      }
    }
    if (x >= MV_BTN_X && x < MV_BTN_X + MV_BTN_W && y >= MV_SKIP_Y && y < MV_SKIP_Y + MV_BTN_H)
      pet.skipOfferedMove();
    return;
  }
  if (cardOpen) {
    if (cardPage == 0 && y >= 336 && y <= 372 && x >= 93 + UI_DX && x <= 373 + UI_DX) {
      cardOpen = false;
      confirmKind = 1;
      confirmUntil = millis() + 10000;  // soltar y, tras la ceremonia, un huevo nuevo
    } else if (cardPage == 0 && y < 84) openKeyboard();  // tocar el nombre = renombrar
    else if (cardPage == 1 && y >= 288 && y <= 340 && x >= 96 + UI_DX && x <= 370 + UI_DX) {
      cardOpen = false;            // ITEM BAG (Strength-spillet og gratis-TM er fjernet)
      bagOpen = true;
      sfxPlay(SFX_TAP);
    } else {
      cardOpen = false;
    }
    return;
  }

  if (choiceKind) {          // dialogo de decision: boton accion (arriba) / mantener (abajo)
    bool b1 = (x >= 93 + UI_DX && x <= 373 + UI_DX && y >= 206 && y <= 258);  // accion
    bool b2 = (x >= 93 + UI_DX && x <= 373 + UI_DX && y >= 268 && y <= 320);  // mantener / quedaros
    if (choiceKind == 1) {                 // evolucion
      if (b1) { int16_t old = pet.speciesId; pet.evolve(); evoPmd.load(old, pet.shiny); }
      else if (b2) pet.declineEvolve();
    } else if (choiceKind == 2) {          // despedida
      if (b1) pet.startFarewell();
      else if (b2) pet.declineFarewell();
    }
    choiceKind = 0;
    return;
  }
  if (confirmUntil) {        // dialogo SI / NO: soltar, o borrar la partida
    if (timeLeft(confirmUntil) && x >= 118 + UI_DX && x <= 218 + UI_DX && y >= 252 && y <= 304) {
      if (confirmKind == 2) {
        pet.factoryReset();  // solo NVS (tamapoke). La microSD y /mons se quedan.
        delay(100);
        ESP.restart();
      } else {
        pet.release();
      }
    }
    confirmUntil = 0;
    return;
  }
  if (feedMenuUntil) {       // selector de comida
    if (timeLeft(feedMenuUntil) && y >= 288 && y <= 352 && x >= 101 + UI_DX && x < 365 + UI_DX) {
      int item = (x - 101 - UI_DX) / 66;
      if (item == 3) pet.feedCandy();
      else pet.feedBerry(item);
      sfxPlay(SFX_EAT);
    }
    feedMenuUntil = 0;
    return;
  }
  if (pet.isMysteryEgg()) {
    char tl[16], m[40];
    eggTimeText(pet.mysteryEggSecsLeft(), tl, sizeof(tl));
    snprintf(m, sizeof(m), "Warming up: %s left", tl);
    tpShowToast(m, 2500);
    sfxPlay(SFX_TAP);
    return;
  }
  if (pet.isEgg()) {
    pet.eggTap();
    sfxPlay(SFX_TAP);
    return;
  }
  // boton de evolucion: abre el dialogo evolucionar/mantener
  if (pet.wantEvolveButton() && x >= EVO_BTN_X && x <= EVO_BTN_X + EVO_BTN_W &&
      y >= EVO_BTN_Y && y <= EVO_BTN_Y + EVO_BTN_H) {
    choiceKind = 1; choiceUntil = millis() + 12000;
    return;
  }
  // botones de final (mismo recuadro): escapada directa; despedida abre dialogo
  if (x >= FAR_BTN_X && x <= FAR_BTN_X + FAR_BTN_W &&
      y >= FAR_BTN_Y && y <= FAR_BTN_Y + FAR_BTN_H) {
    if (pet.wantFarewellButton()) { choiceKind = 2; choiceUntil = millis() + 12000; return; }
  }
  for (int i = 0; i < BTN_COUNT; i++) {
    int dx = x - buttons[i].cx, dy = y - buttons[i].cy;
    if (dx * dx + dy * dy <= BTN_HIT * BTN_HIT) {
      if (pet.sleeping && i != 2) return;
      Serial.printf("BTN %d\n", i);
      sfxPlay(SFX_TAP);
      if (i == 0) {
        feedMenuUntil = millis() + 6000;
      } else if (i == 1) {
        playPickUntil = millis() + 6000;
      } else if (i == 2) {
        pet.toggleLight();
      } else if (i == 3) {
        startBath();
      } else if (pet.isEgg()) {
        tpShowToast("Egg can't battle!", 2500);
      } else {
        battleOpenMenu();
      }
      return;
    }
  }
  // tocar al bicho = caricia
  if (inPetZone(x, y)) {
    Serial.println("PET");
    pet.caress();
    if (!pet.sleeping) sfxPlay(SFX_HEART);
  }
}

// ---------- render ----------

bool gNight = false;  // noche real (por hora) o durmiendo: lo fija render()
uint16_t inkColor() { return gNight ? UI_INK_NIGHT : UI_INK; }

// ---------- escena de fondo: bioma del tipo + hora real del RTC ----------

#define C565(r, g, b) ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))
#define HORIZON (LCD_HEIGHT / 2 - 1)  // linea donde el cielo se encuentra con el suelo

uint16_t lerp565(uint16_t a, uint16_t b, int i, int n) {
  if (n <= 0) return a;
  int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31;
  int br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
  return (uint16_t)((((ar + (br - ar) * i / n) << 11)) |
                    (((ag + (bg - ag) * i / n) << 5)) | (ab + (bb - ab) * i / n));
}

// hora del dia 0-23 (de la hora real cacheada cada 30s; 13 si no hay reloj)
int sceneHour() {
  uint32_t e = pet.lastSeenEpoch;
  struct tm local = {};
  return clockLocalTime(e, local) ? local.tm_hour : 13;  // hora local (sin zona: la de siempre)
}

// suelo y tinte del horizonte. El lugar al que se ha caminado (wildBiome)
// pinta el cielo y el suelo de la pantalla de inicio.
static const uint16_t BIOME_SOIL[6] = {
  C565(0x7e, 0xc0, 0x7f),  // 0 pradera
  C565(0xdc, 0xca, 0x94),  // 1 playa (arena)
  C565(0x3e, 0x72, 0x44),  // 2 bosque
  C565(0x6a, 0x3a, 0x32),  // 3 volcan
  C565(0x8a, 0x86, 0x80),  // 4 montana
  C565(0xe8, 0xf2, 0xf8),  // 5 nieve
};
static const uint16_t BIOME_SKY[6] = {
  C565(0xb6, 0xe0, 0x8c),  // pradera
  C565(0x6e, 0xc4, 0xea),  // playa
  C565(0x4e, 0x78, 0x4a),  // bosque
  C565(0xe0, 0x68, 0x34),  // volcan
  C565(0x9a, 0xae, 0xc4),  // montana
  C565(0xde, 0xec, 0xf6),  // nieve
};

void drawClouds(uint32_t now, uint16_t col) {
  for (int k = 0; k < 2; k++) {
    int cx = (int)((now / 50 + k * 250) % 560) - 40;
    int cy = 70 + k * 34;
    gfx->fillCircle(cx, cy, 16, col);
    gfx->fillCircle(cx + 18, cy + 3, 13, col);
    gfx->fillCircle(cx - 15, cy + 4, 12, col);
  }
}

// vaer over scenen (weather.h): tegnes etter bakken; skyer og dempet himmel styres i drawScene
static uint16_t weatherGrey(uint8_t wx) {
  switch (wx) {
    case W_CLOUDY: return 7;
    case W_RAIN:   return 9;
    case W_STORM:  return 12;
    case W_FOG:    return 9;
    case W_SNOW:   return 7;
    default:       return 0;
  }
}

static void drawWeatherFx(uint8_t wx, uint32_t now, bool night) {
  if (wx == W_RAIN || wx == W_STORM) {
    uint16_t c = night ? C565(0x7a, 0x8c, 0xaa) : C565(0x5e, 0x82, 0xb4);
    int n = wx == W_STORM ? 52 : 38;
    for (int i = 0; i < n; i++) {
      int x = (int)((i * 53 + now / 6) % (LCD_WIDTH + 40)) - 20;
      int y = (int)((i * 97 + now / 3) % LCD_HEIGHT);
      gfx->drawLine(x, y, x - 5, y + 16, c);
      gfx->drawLine(x + 1, y, x - 4, y + 16, c);
    }
  } else if (wx == W_SNOW) {
    uint16_t flake = night ? C565(0xc8, 0xd8, 0xea) : UI_WHITE;
    uint16_t rim = night ? C565(0x6a, 0x7c, 0x96) : C565(0xa8, 0xc4, 0xe0);  // synlig mot hvit sno
    for (int f = 0; f < 34; f++) {
      int sway = (int)((now / 300 + f * 7) % 9) - 4;
      int fx = (int)((f * 47 + now / 40) % LCD_WIDTH) + sway;
      int fy = (int)((f * 70 + now / 16) % LCD_HEIGHT);
      int sz = (f % 3) ? 4 : 6;
      gfx->fillRect(fx - 1, fy - 1, sz + 2, sz + 2, rim);
      gfx->fillRect(fx, fy, sz, sz, flake);
    }
  } else if (wx == W_FOG) {
    uint16_t c = night ? C565(0x4a, 0x52, 0x66) : C565(0xe4, 0xe8, 0xec);
    for (int b = 0; b < 7; b++) {
      int y = HORIZON - 70 + b * 18;
      int off = (int)((now / (60 + b * 9)) % 120);
      for (int x = -120 + off; x < LCD_WIDTH; x += 120)
        gfx->fillRoundRect(x, y, 84, 5, 2, c);
    }
  } else if (wx == W_WIND) {
    uint16_t c = night ? C565(0x8a, 0x96, 0xae) : UI_WHITE;
    for (int i = 0; i < 9; i++) {
      int y = 50 + (i * 41) % (LCD_HEIGHT - 120);
      int x = (int)((now / 2 + i * 131) % (LCD_WIDTH + 160)) - 80;
      gfx->fillRect(x, y, 46 + (i % 3) * 14, 2, c);
    }
    for (int i = 0; i < 4; i++) {  // blader i vinden
      int x = (int)((now / 3 + i * 157) % (LCD_WIDTH + 40)) - 20;
      int y = HORIZON - 40 + (int)((i * 23 + now / 90) % 60);
      gfx->fillRect(x, y, 6, 4, C565(0x7c, 0xb0, 0x4a));
    }
  }
}

// lyn ved storm: kort hvitt glimt + gren, omtrent hvert 7. sekund
static void drawLightning(uint32_t now) {
  uint32_t ph = now % 7000;
  if (ph > 160) return;
  int bx = 120 + (int)((now / 7000) * 97 % 220);
  int y = 24, x = bx;
  uint16_t c = C565(0xff, 0xf6, 0xb0);
  for (int seg = 0; seg < 5; seg++) {
    int nx = x + ((seg % 2) ? 14 : -12), ny = y + 26;
    gfx->drawLine(x, y, nx, ny, c);
    gfx->drawLine(x + 1, y, nx + 1, ny, c);
    gfx->drawLine(x + 2, y, nx + 2, ny, c);
    x = nx; y = ny;
  }
}

void drawScene(uint8_t biome, uint32_t now, bool night, uint8_t wx) {
  if (biome > 5) biome = 0;
  int h = sceneHour();
  uint16_t top, bot;
  if (night)            { top = C565(0x0c, 0x12, 0x24); bot = C565(0x1e, 0x26, 0x46); }
  else if (h < 8)       { top = C565(0xd1, 0x6a, 0x86); bot = C565(0xf3, 0xb8, 0x7c); }  // amanecer
  else if (h < 18)      { top = C565(0x8f, 0xc8, 0xea); bot = C565(0xdc, 0xee, 0xe6); }  // dia
  else                  { top = C565(0xc7, 0x5a, 0x4a); bot = C565(0xf0, 0xae, 0x64); }  // atardecer
  bot = lerp565(bot, BIOME_SKY[biome], night ? 4 : 9, 16);
  // daarlig vaer demper himmelen mot graatt; storm-glimt lyser den opp et oyeblikk
  uint16_t grey = weatherGrey(wx);
  if (grey) {
    uint16_t g = night ? C565(0x22, 0x26, 0x30) : C565(0x84, 0x8c, 0x98);
    top = lerp565(top, g, grey, 16);
    bot = lerp565(bot, g, grey, 16);
  } else if (wx == W_HARSH_SUN && !night) {
    top = lerp565(top, C565(0xff, 0xb0, 0x50), 6, 16);
    bot = lerp565(bot, C565(0xff, 0xd8, 0x80), 6, 16);
  }
  if (wx == W_STORM && now % 7000 < 90) { top = C565(0xd8, 0xdc, 0xe8); bot = top; }
  bool hideSun = grey > 0;

  // cielo en bandas
  for (int y = 0; y < HORIZON; y += 8)
    gfx->fillRect(0, y, LCD_WIDTH, 8, lerp565(top, bot, y, HORIZON));

  // sol o luna
  if (hideSun) {
    // skydekke: ingen sol, maane eller stjerner; flere og graaere skyer
    uint16_t cc = night ? C565(0x3a, 0x40, 0x4e) : (wx == W_STORM ? C565(0x8a, 0x90, 0x9c) : C565(0xc4, 0xca, 0xd2));
    drawClouds(now, cc);
    drawClouds(now + 9000, lerp565(cc, top, 5, 16));
  } else if (night) {
    gfx->fillCircle(360, 78, 24, C565(0xe8, 0xee, 0xf5));
    gfx->fillCircle(370, 72, 22, lerp565(top, bot, 78, HORIZON));  // creciente
    for (auto &st : STARS) gfx->fillRect(st[0], st[1], 4, 4, UI_WHITE);
  } else if ((wx == W_HARSH_SUN || wx == W_SUNNY) && h < 18) {
    // sol: klar himmel uten skyer; sterk sol er storre og har straaler
    bool harsh = wx == W_HARSH_SUN;
    uint16_t sc = harsh ? C565(0xff, 0xc4, 0x4a) : C565(0xff, 0xe7, 0x9f);
    int r = harsh ? 32 : 28;
    for (int k = 0; k < 8; k++) {
      float a = (float)k * 0.785398f + (float)(now % 12000) * 0.000523f;
      int x0 = 360 + (int)(cosf(a) * (r + 6)), y0 = 84 + (int)(sinf(a) * (r + 6));
      int x1 = 360 + (int)(cosf(a) * (r + (harsh ? 20 : 13))), y1 = 84 + (int)(sinf(a) * (r + (harsh ? 20 : 13)));
      gfx->drawLine(x0, y0, x1, y1, sc);
      gfx->drawLine(x0 + 1, y0, x1 + 1, y1, sc);
    }
    gfx->fillCircle(360, 84, r, sc);
  } else if (h < 18) {
    gfx->fillCircle(360, 84, 26, h < 8 ? C565(0xff, 0xd9, 0x8a) : C565(0xff, 0xe7, 0x9f));
    drawClouds(now, C565(0xff, 0xff, 0xff));
  } else {
    gfx->fillCircle(CX, HORIZON - 6, 34, C565(0xff, 0xf1, 0xc8));  // sol poniente
  }

  uint16_t soil = BIOME_SOIL[biome];
  if (night) soil = lerp565(soil, C565(0x16, 0x1c, 0x30), biome == 5 ? 4 : 9, 16);
  gfx->fillRect(0, HORIZON, LCD_WIDTH, LCD_HEIGHT - HORIZON, soil);
  uint16_t dk = lerp565(soil, C565(0x10, 0x18, 0x20), night ? 8 : 6, 16);

  if (biome == 0) {  // pradera
    uint16_t hill = lerp565(soil, night ? C565(0x0c, 0x12, 0x24) : C565(0xff, 0xff, 0xff), 3, 16);
    gfx->fillRoundRect(-60, HORIZON - 14, 586, 60, 30, hill);
    for (int gx : { 70, 150, 316, 400 })
      for (int b = -1; b <= 1; b++)
        gfx->fillRect(gx + b * 6, HORIZON - 16, 3, 18 + (b == 0 ? 8 : 0), dk);
    if (!night) {
      gfx->fillCircle(108, HORIZON - 8, 5, C565(0xf2, 0xd4, 0x4a));
      gfx->fillCircle(360, HORIZON - 4, 5, C565(0xee, 0x72, 0x8a));
    }
  } else if (biome == 1) {  // playa: agua y arena
    uint16_t sea = night ? C565(0x1c, 0x3c, 0x5c) : C565(0x3a, 0x8e, 0xc8);
    gfx->fillRect(0, HORIZON - 36, LCD_WIDTH, 36, sea);
    gfx->fillRect(0, HORIZON, LCD_WIDTH, 28, soil);
    for (int i = 0; i < 3; i++) {
      int wy = HORIZON - 28 + i * 8;
      uint16_t fc = night ? C565(0x6a, 0x90, 0xb0) : C565(0xd4, 0xf4, 0xff);
      gfx->fillRect(40 + ((now / 50 + i * 40) % 80), wy, 36, 3, fc);
      gfx->fillRect(280 - ((now / 50 + i * 24) % 70), wy, 36, 3, fc);
    }
  } else if (biome == 2) {  // bosque
    for (int tx : { 52, 118, 348, 414 }) {
      gfx->fillRect(tx - 4, HORIZON - 8, 8, 22, C565(0x5a, 0x3a, 0x28));
      gfx->fillTriangle(tx, HORIZON - 78, tx - 26, HORIZON - 8, tx + 26, HORIZON - 8, dk);
      gfx->fillTriangle(tx, HORIZON - 108, tx - 18, HORIZON - 48, tx + 18, HORIZON - 48, dk);
    }
  } else if (biome == 3) {  // volcan
    gfx->fillTriangle(118, HORIZON - 96, 28, HORIZON + 8, 208, HORIZON + 8, dk);
    gfx->fillTriangle(360, HORIZON - 70, 280, HORIZON + 8, 440, HORIZON + 8, dk);
    gfx->fillTriangle(118, HORIZON - 96, 96, HORIZON - 70, 140, HORIZON - 70, C565(0xff, 0x6a, 0x22));
    for (int e = 0; e < 5; e++) {
      int ex = 70 + e * 78;
      int ey = HORIZON + 10 + ((now / 180 + e * 13) % 18);
      gfx->fillRect(ex, ey, 5, 5, C565(0xff, 0x9b, 0x3a));
    }
  } else if (biome == 4) {  // montana
    gfx->fillTriangle(130, HORIZON - 110, 20, HORIZON + 6, 240, HORIZON + 6, dk);
    gfx->fillTriangle(340, HORIZON - 86, 230, HORIZON + 6, 450, HORIZON + 6, dk);
    gfx->fillTriangle(130, HORIZON - 110, 104, HORIZON - 72, 156, HORIZON - 72, UI_WHITE);
    gfx->fillTriangle(340, HORIZON - 86, 318, HORIZON - 54, 362, HORIZON - 54, UI_WHITE);
  } else {  // nieve
    gfx->fillRoundRect(-40, HORIZON - 10, 240, 36, 18, UI_WHITE);
    gfx->fillRoundRect(260, HORIZON - 6, 260, 32, 16, UI_WHITE);
    // snofall kommer naa fra vaeret (W_SNOW); i opphold ligger snoen bare paa bakken
  }
  if (wx == W_STORM) drawLightning(now);
  drawWeatherFx(wx, now, night);
}

// vaeret der Pokemonen er (egg: noytralt, scenen er alltid engen)
uint8_t sceneWeather() { return pet.isEgg() ? W_CLEAR : pet.weatherNow(); }

// lite vaerikon til venstre for batteriet (opphold: ingen ikon)
void drawWeatherIcon(int x, int y, uint16_t ink) {
  uint8_t wx = sceneWeather();
  if (wx == W_CLEAR) return;
  uint16_t sun = C565(0xff, 0xc8, 0x3a), cloud = gNight ? C565(0x9a, 0xa4, 0xb4) : C565(0xb8, 0xc0, 0xcc);
  uint16_t drop = C565(0x5a, 0xa0, 0xf0);
  int cx = x + 9, cy = y + 7;
  auto drawCloud = [&](uint16_t c) {
    gfx->fillCircle(cx - 4, cy + 1, 4, c);
    gfx->fillCircle(cx + 2, cy - 1, 5, c);
    gfx->fillRect(cx - 8, cy + 1, 16, 5, c);
  };
  switch (wx) {
    case W_SUNNY:
    case W_HARSH_SUN: {
      uint16_t c = wx == W_HARSH_SUN ? C565(0xff, 0x7a, 0x2a) : sun;
      gfx->fillCircle(cx, cy, 4, c);
      for (int k = 0; k < 8; k++) {
        static const int8_t D[8][2] = { {0,-7},{5,-5},{7,0},{5,5},{0,7},{-5,5},{-7,0},{-5,-5} };
        gfx->fillRect(cx + D[k][0], cy + D[k][1], 2, 2, c);
      }
      break;
    }
    case W_CLOUDY: drawCloud(cloud); break;
    case W_RAIN:
      drawCloud(cloud);
      for (int k = 0; k < 3; k++) gfx->drawLine(cx - 5 + k * 5, cy + 8, cx - 6 + k * 5, cy + 11, drop);
      break;
    case W_STORM:
      drawCloud(C565(0x7c, 0x84, 0x90));
      gfx->fillTriangle(cx + 1, cy + 5, cx - 3, cy + 10, cx + 1, cy + 10, sun);
      gfx->fillTriangle(cx - 1, cy + 9, cx + 3, cy + 9, cx - 2, cy + 14, sun);
      break;
    case W_FOG:
      cy -= 3;
      drawCloud(cloud);
      cy += 3;
      gfx->fillRect(cx - 8, cy + 6, 16, 2, cloud);
      gfx->fillRect(cx - 5, cy + 10, 12, 2, cloud);
      break;
    case W_WIND: {
      // vindstrek med krokete ende (som et vaerkart-symbol)
      uint16_t c = gNight ? C565(0xc8, 0xd4, 0xe4) : C565(0x5a, 0x7c, 0xa4);
      gfx->fillRect(cx - 9, cy - 3, 13, 2, c);
      gfx->fillRect(cx + 4, cy - 6, 2, 4, c);
      gfx->fillRect(cx + 1, cy - 7, 4, 2, c);
      gfx->fillRect(cx - 9, cy + 2, 16, 2, c);
      gfx->fillRect(cx - 6, cy + 7, 10, 2, c);
      gfx->fillRect(cx + 4, cy + 7, 2, 4, c);
      gfx->fillRect(cx + 1, cy + 10, 4, 2, c);
      break;
    }
    case W_SNOW:
      gfx->drawLine(cx - 6, cy, cx + 6, cy, C565(0x8c, 0xc4, 0xf0));
      gfx->drawLine(cx, cy - 6, cx, cy + 6, C565(0x8c, 0xc4, 0xf0));
      gfx->drawLine(cx - 4, cy - 4, cx + 4, cy + 4, C565(0x8c, 0xc4, 0xf0));
      gfx->drawLine(cx - 4, cy + 4, cx + 4, cy - 4, C565(0x8c, 0xc4, 0xf0));
      break;
    default: break;
  }
}

// primera partida: elige inicial entre Bulbasaur / Charmander / Squirtle
// fondo de los menus a pantalla completa: disco en el AMOLED redondo, rectangulo en panel cuadrado
static inline void fillBackdrop(uint16_t colour) {
#if PANEL_ROUND
  gfx->fillCircle(CX, CY, 231, colour);
#else
  gfx->fillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, colour);
#endif
}

void renderStarterSelect() {
  gfx->fillScreen(RGB565_BLACK);
  fillBackdrop(UI_BG_DAY);
  const char *t = T(S_CHOOSE_STARTER);
  gfx->setTextColor(UI_INK);
  setSize(2);
  setCur(centerX(t, 2), 68);
  printT(t);
  for (int i = 0; i < 3; i++) {
    int16_t d = STARTER_DEX[i];
    const DexEntry &de = DEX_TBL[d];
    int ry = STARTER_ROW_Y + i * (STARTER_ROW_H + STARTER_ROW_GAP);
    gfx->fillRoundRect(70 + UI_DX, ry, 326, STARTER_ROW_H, 14, lerp565(de.accent, UI_WHITE, 6, 8));
    gfx->drawRoundRect(70 + UI_DX, ry, 326, STARTER_ROW_H, 14, de.accent);
    const uint8_t *th = thumbs.get(d);     // miniatura del inicial (si la SD esta lista)
    if (th) drawThumb(th, 76 + UI_DX, ry - 5, 3, false);
    gfx->setTextColor(UI_INK);
    setSize(3);
    setCur(178 + UI_DX, ry + 24);
    printT(dexName(d));
  }
  flushUI();
}

// ---------- texto: tamano y cursor (preparado para fuentes CJK) ----------
// La fuente clasica ancla el cursor en la ESQUINA SUPERIOR del texto, y las 74
// coordenadas Y del codigo estan escritas asi. Las fuentes U8g2 lo anclan en la
// LINEA BASE (drawChar hace curY = y - baseline*size), asi que al cambiar de
// fuente todo el texto subiria. setCur() compensa esa diferencia en un solo
// sitio, para que la Y siga significando "arriba" con cualquier fuente.
//
// setSize() existe solo porque la libreria tiene textsize_x protegido y setCur()
// necesita saber la escala activa para multiplicar el ascenso.
//
// Con la fuente clasica gFontAscent es 0, asi que setCur(x,y) es exactamente
// setCur(x,y): esto no mueve un pixel en los seis idiomas actuales.
uint8_t gTextSize = 1;
int gFontAscent = 0;  // px del borde superior a la linea base, 0 = fuente clasica

// --- ajuste de la fuente CJK (los dos valores van juntos) ---
// La fuente clasica mide 8 px de alto a escala 1. Si la CJK mide mas, hay que
// dividir la escala para que los tamanos cuadren... pero dividir ADELGAZA el
// trazo: a escala 1 la unifont pinta lineas de 1 px mientras el latino a escala
// 2 las pinta de 2, y el japones se ve tenue aunque mida igual.
//
// Por eso conviene una fuente base pequena Y EN NEGRITA (_b_), que permita usar
// la MISMA escala que el latino: asi el grosor coincide y no hay que dividir.
//
// Se probo una fuente realmente negrita (b10_b) y NO sirve a este tamano: los
// trazos se juntan y los kana pierden detalle, ilegibles incluso para un lector
// nativo. Se vuelve a la unifont, que es la mas legible, y el trazo fino se
// compensa en printT() repintando 1 px desplazado (pseudo-negrita).
// japanese3 y no japanese1: los subconjuntos 1 y 2 traen kana y kanji pero
// NINGUNA puntuacion CJK, y Arduino_GFX no dibuja nada cuando le falta el
// glifo (ni avanza el cursor), asi que los 25 signos ！ y ？ de las cadenas
// desaparecian. Es la misma familia unifont: cabecera de metricas identica y
// superconjunto estricto, comprobado glifo a glifo sobre los 226 codepoints
// que usa el firmware. Cuesta 102 KB mas de flash y no mueve un pixel.
// El coreano necesita una fuente con hangul, y CJK_FONT era un solo #define.
// En vez de dar por hecho que un subconjunto sirve para las dos escrituras, la
// fuente se elige por idioma. korean2 y no korean1: el coreano de aqui usa 296
// silabas distintas y todas estan en KS X 1001, el conjunto de 2350 que es el
// tamano medido para korean2; korean1 trae 478. La comprobacion mira la
// pertenencia a KS X 1001, no recorre la tabla de la fuente, asi que se apoya
// en que el conjunto de korean2 sea ese; el ASCII se da por presente.
// Sin comprobar en placa: si CJK_SIZE_DIV 2 le sienta a korean2 igual que a la
// japonesa. El ascenso si se mide en tiempo de ejecucion en applyLangFont().
#define CJK_FONT_JA u8g2_font_unifont_t_japanese3
#define CJK_FONT_KO u8g2_font_unifont_t_korean2
#define CJK_SIZE_DIV 2

void setSize(uint8_t n) {
  // gTextSize guarda la escala REALMENTE aplicada, no la pedida: setCur()
  // multiplica el ascenso por ella y tiene que cuadrar con lo que se pinta.
  gTextSize = gCjkFont ? (n >= CJK_SIZE_DIV ? n / CJK_SIZE_DIV : 1) : n;
  gfx->setTextSize(gTextSize);
}

void setCur(int x, int y) {
  gfx->setCursor(x, y + gFontAscent * gTextSize);
}

// Fija la fuente del idioma activo. Es el UNICO sitio que la toca: el resto del
// codigo dibuja igual para todos los idiomas gracias a textW()/setCur().
//
// El ascenso se mide en vez de codificarlo: getTextBounds() devuelve y1 como
// desplazamiento del borde superior respecto al cursor, negativo con las fuentes
// U8g2 (que anclan en la linea base). Asi setCur() puede seguir tratando la Y
// como "arriba" sea cual sea la fuente, sin constantes magicas por fuente.
void applyLangFont() {
  gCjkFont = LANG_IS_CJK(gLang);
  if (!gCjkFont) {
    gfx->setFont();            // 5x7 clasica, CP437: la Y ya es el borde superior
    gfx->setUTF8Print(false);
    gFontAscent = 0;
    return;
  }
  gfx->setFont((gLang == LANG_KO) ? CJK_FONT_KO : CJK_FONT_JA);
  gfx->setUTF8Print(true);     // las cadenas CJK son UTF-8 multibyte
  int16_t x1, y1;
  uint16_t w, h;
  uint8_t antes = gTextSize;
  gfx->setTextSize(1);
  gfx->getTextBounds("A", 0, 0, &x1, &y1, &w, &h);
  gFontAscent = -y1;           // y1 negativo: subir desde la linea base
  gfx->setTextSize(antes);
}

// ---------- medida de texto (preparado para fuentes CJK) ----------
// La fuente clasica de Arduino_GFX avanza 6 px por caracter a tamano 1, y la UI
// centraba con strlen(s)*6*n a pelo. Eso solo vale para un byte por caracter y
// ancho fijo: con una fuente U8g2 para japones/coreano/chino, ni strlen() cuenta
// caracteres (UTF-8 es multibyte) ni todos miden lo mismo. Centralizarlo aqui es
// lo que permitira anadir esos idiomas sin tocar cada punto de dibujado.
//
// Para la fuente clasica devuelve EXACTAMENTE la misma cuenta que habia antes,
// asi que este cambio no mueve un pixel en los seis idiomas actuales.
uint16_t textW(const char *s, uint8_t size) {
  if (!gCjkFont) return (uint16_t)strlen(s) * 6 * size;
  int16_t x1, y1;
  uint16_t w, h;
  gfx->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
  return w;
}

// x del cursor para dejar el texto centrado en CX
int centerX(const char *s, uint8_t size) { return CX - textW(s, size) / 2; }

// Imprime respetando la fuente activa. Con la CJK repinta el texto desplazado
// 1 px: la unifont a escala reducida deja trazos de 1 px y se ve tenue, y una
// fuente de verdad negrita a este tamano junta los trazos y estropea los kana.
// Repintar engorda el trazo sin deformar el glifo. Probado en placa por
// usakomint, que comparo las dos opciones en japones.
// El teclado de apodos es solo alfabeto (se deja asi a proposito), de modo que
// aqui nunca hay CJK y no hace falta engordar nada.
void printT(char c) { gfx->print(c); }

void printT(const char *s) {
  if (gCjkFont) {
    int16_t x = gfx->getCursorX(), y = gfx->getCursorY();
    gfx->print(s);
    gfx->setCursor(x + 1, y);
  }
  gfx->print(s);
}

// Pantallas que solo cambian con un toque (o con un dato que cambia muy de vez en cuando):
// mientras su "clave" no cambie no se repintan ni se vuelcan por QSPI.
static bool staticScreen() {
  if (pet.awaitingStarter()) return true;
  if (galleryOpen || travelOpen || sackOpen
#if HAS_SD
      || gbOpen
#endif
      )
    return false;  // la galeria gestiona su propio repintado
  if (kbOpen || clockOpen || settingsOpen || powerOpen) return true;
  return cardOpen && cardPage != 0;  // la pagina 0 tiene el retrato animado
}
static uint32_t mixKey(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }
static uint32_t screenKey() {
  uint32_t h = 2166136261u;
  h = mixKey(h, powerOpen ? 9 : settingsOpen ? 8 : pet.awaitingStarter() ? 1 : kbOpen ? 2 : clockOpen ? 3 : 4 + cardPage);
  h = mixKey(h, sdEpoch);
  if (kbOpen) {
    h = mixKey(h, nameLen);
    for (int i = 0; i < nameLen; i++) h = mixKey(h, (uint8_t)nameBuf[i]);
  } else if (clockOpen) {
    h = mixKey(h, clockH * 60 + clockM);
    h = mixKey(h, audioEnabled());
    h = mixKey(h, audioVolume());
    h = mixKey(h, userDim);
    h = mixKey(h, gLang);
    h = mixKey(h, batGaugeKey(batPercent(), batCharging()));  // repaint when the gauge changes
  } else if (powerOpen) {
    h = mixKey(h, userDim);
    h = mixKey(h, standbyDim);
    h = mixKey(h, offChoice);
  } else if (settingsOpen) {
    h = mixKey(h, rtcEpoch() / 60);  // CLOCK-raden viser klokkeslett
    h = mixKey(h, pet.itemCount());
  } else if (cardOpen) {
    for (uint32_t v : { (uint32_t)pet.speciesId, (uint32_t)pet.shiny, (uint32_t)pet.ageMinutes, (uint32_t)pet.streak,
                        (uint32_t)pet.bestStreak, (uint32_t)pet.bond, (uint32_t)pet.medals, (uint32_t)pet.weight,
                        (uint32_t)pet.trAtk, (uint32_t)pet.trDef, (uint32_t)pet.trSpe, (uint32_t)pet.geneAtk,
                        (uint32_t)pet.geneDef, (uint32_t)pet.geneSpe, (uint32_t)pet.careMistakes,
                        (uint32_t)pet.fullness, (uint32_t)pet.joy, (uint32_t)pet.energy, (uint32_t)pet.hygiene,
                        (uint32_t)pet.berryKnown, (uint32_t)pet.strHi, (uint32_t)gLang,
                        (uint32_t)pet.friendship(), (uint32_t)pet.countTms(), (uint32_t)pet.itemCount() })
      h = mixKey(h, v);
    for (const char *c = pet.nick; *c; c++) h = mixKey(h, (uint8_t)*c);
  }
  return h;
}
bool screenKeyValid = false;  // (el renderer del host lo invalida entre escenas)
uint32_t lastScreenKey = 0;

// Dibuja un frame y devuelve true si lo ha volcado al panel.
bool render() {
#if BOARD_AMOLED_175C
  if (controlToastVisible || screenIsLocked()) {
    screenKeyValid = false;
    galleryDirty = true;
    // Also invalidate on the first frame after expiry to erase the overlay.
    if ((int32_t)(controlToastUntil - millis()) <= 0) controlToastVisible = false;
  }
#endif
  if (staticScreen()) {
    uint32_t k = screenKey();
    if (screenKeyValid && k == lastScreenKey) return false;
    lastScreenKey = k;
    screenKeyValid = true;
  } else {
    screenKeyValid = false;
  }
  if (battleBusy()) {
    battleScreenDraw(gfx, pet);
    flushUI();
    return true;
  }
#if HAS_SD
  if (gbOpen) {
    gbRender();
    return true;
  }
#endif
  if (pet.awaitingStarter()) {  // primera partida: elegir inicial (prioridad total)
    renderStarterSelect();
    return true;
  }
  if (pet.movePrompt()) {
    drawLearnDialog();
    flushUI();
    return true;
  }
  if (galleryOpen) {
    renderGallery();
    return true;
  }
  if (travelOpen) {
    renderTravel();
    return true;
  }
  if (centerOpen) {
    renderCenter();
    return true;
  }
  if (craftOpen) {
    renderCraft();
    return true;
  }
  if (forageOpen) {
    renderForage();
    return true;
  }
  if (huntOpen) {
    renderHunt();
    return true;
  }
  if (bagOpen) {
    renderBag();
    return true;
  }
  if (sackOpen) {
    renderSack();
    return true;
  }
  if (kbOpen) {
    renderKeyboard();
    return true;
  }
  if (clockOpen) {
    renderClock();
    return true;
  }
  if (powerOpen) {
    renderPower();
    return true;
  }
  if (settingsOpen) {
    renderSettings();
    return true;
  }
  if (partyOpen) {
    renderParty();
    return true;
  }
  if (tiltOpen) {
    renderTilt();
    return true;
  }
  if (cardOpen) {
    renderCard();
    return true;
  }
  int h = sceneHour();
  gNight = pet.sleeping || h < 6 || h >= 20;
  // drawScene cubre la pantalla completa (LCD_WIDTH x LCD_HEIGHT): sin fillScreen(NEGRO) previo para
  // que un flush DMA solapado nunca capture negro a medias (anti-parpadeo)
  drawScene(pet.isEgg() ? 0 : wildBiome, millis(), gNight, sceneWeather());

  if (pet.ceremony) {
    const DexEntry &d = DEX_TBL[pet.speciesId];
    const char *msg = (pet.ceremony == CER_FAREWELL) ? T(S_FAREWELL)
                      : (pet.ceremony == CER_RUNAWAY) ? T(S_RUNAWAY)
                                                      : T(S_GOODBYE);
    drawHeader(dexName(pet.speciesId), d.accent, msg);
    drawCeremony();
    flushUI();
    return true;
  }

  if (pet.isMysteryEgg()) {
    char tl[16], hm[32];
    eggTimeText(pet.mysteryEggSecsLeft(), tl, sizeof(tl));
    snprintf(hm, sizeof(hm), "Hatches in %s", tl);
    drawHeader("MYSTERY EGG", inkColor(), hm);
    int s = 5, x = CX - 16 * s, y = PET_CY - 16 * s;
    drawMap(SPR_EGG, SPRITE_H, x, y, s, false);
    uint32_t left = pet.mysteryEggSecsLeft();
    if (left < BAG_EGG_SECS / 3)
      for (auto &c : CRACK1) gfx->fillRect(x + c[0] * s, y + c[1] * s, s, s, INK_K);
    if (left < BAG_EGG_SECS / 12)
      for (auto &c : CRACK2) gfx->fillRect(x + c[0] * s, y + c[1] * s, s, s, INK_K);
    gfx->fillRect(0, 312, LCD_WIDTH, LCD_HEIGHT - 312, gNight ? UI_BG_NIGHT : UI_BG_DAY);
    gfx->setTextColor(inkColor());
    setSize(3);
    setCur(centerX(tl, 3), 330);
    printT(tl);
    setSize(2);
    const char *k = "Keep me active to hatch";
    setCur(centerX(k, 2), 372);
    printT(k);
    flushUI();
    return true;
  }
  if (pet.isEgg()) {
    drawHeader(T(S_EGG_HDR), inkColor(), eggMsg());
    int s = 5, x = CX - 16 * s, y = PET_CY - 16 * s;
    drawMap(SPR_EGG, SPRITE_H, x, y, s, false);
    if (pet.eggCracks() >= 1)
      for (auto &c : CRACK1) gfx->fillRect(x + c[0] * s, y + c[1] * s, s, s, INK_K);
    if (pet.eggCracks() >= 2)
      for (auto &c : CRACK2) gfx->fillRect(x + c[0] * s, y + c[1] * s, s, s, INK_K);
    if (pet.eggRarity() >= R_RARO) {
      const char *rar = (pet.eggRarity() == R_LEGENDARIO) ? T(S_EGG_LEGEND) : T(S_EGG_RARE);
      gfx->setTextColor(pet.eggRarity() == R_LEGENDARIO ? UI_BAR_WARN : 0x4C98);
      setSize(2);
      setCur(centerX(rar, 2), 316);
      printT(rar);
    }
    char reg[24];
    snprintf(reg, sizeof(reg), T(S_POKEDEX_FMT), pet.registeredCount());
    gfx->fillRect(0, 312, LCD_WIDTH, LCD_HEIGHT - 312, gNight ? UI_BG_NIGHT : UI_BG_DAY);
    gfx->setTextColor(inkColor());
    setSize(2);
    setCur(centerX(reg, 2), 348);
    printT(reg);
  } else {
    const DexEntry &d = DEX_TBL[pet.speciesId];
    char name[28];
    const char *base = pet.nick[0] ? pet.nick : dexName(pet.speciesId);
    snprintf(name, sizeof(name), T(S_NAME_FMT), pet.shiny ? "*" : "", base, pet.level());
    pet.showPendingEvent();  // hendelser vises først når hjemskjermen er synlig
    drawHeader(name, gNight ? UI_INK_NIGHT : d.accent, statusMsg());
    drawStreakBadge();
    drawFriendBadge();
    drawPet();
    drawAttentionBubble();
    drawBath();
    drawPoops();
    // panel inferior: base limpia para barras y botones sobre el paisaje
    // (y=312, como antes de la barra de EXP: los pies quedan por encima)
    gfx->fillRect(0, 312, LCD_WIDTH, LCD_HEIGHT - 312, gNight ? UI_BG_NIGHT : UI_BG_DAY);
    drawExpBar();
    drawBars();
    drawButtons();
    drawCelebration();
    if (pet.wantEvolveButton()) drawEvolveButton();        // CTA rojo: evolucionar
    else if (pet.wantFarewellButton()) drawFarewellButton();  // CTA dorado: despedida
  }

  if (pet.sleeping) {
    gfx->setTextColor(UI_INK_NIGHT);
    setSize(3);
    setCur(320 + UI_DX, 130);
    printT("Zz");
  }
  if (playPickUntil) {
    if (!timeLeft(playPickUntil)) playPickUntil = 0;
    else {
      const int MY[3] = { 146, 208, 270 };
      const int MH = 56;
      for (int r = 0; r < 3; r++)
        for (int c = 0; c < 2; c++) {
          int x = c ? 256 : 70;
          gfx->fillRoundRect(x, MY[r], 140, MH, 12, UI_WHITE);
          gfx->drawRoundRect(x, MY[r], 140, MH, 12, RGB565_BLACK);
        }
      gfx->setTextColor(RGB565_BLACK);
      setSize(2);
      setCur(70 + (140 - textW("TRAVEL", 2)) / 2, MY[0] + 10);
      printT("TRAVEL");
      setCur(256 + (140 - textW("BALANCE", 2)) / 2, MY[0] + 10);
      printT("BALANCE");
      setCur(70 + (140 - textW("CRAFT", 2)) / 2, MY[1] + 10);
      printT("CRAFT");
      setCur(256 + (140 - textW("FORAGE", 2)) / 2, MY[1] + 10);
      printT("FORAGE");
      setCur(70 + (140 - textW("ITEM HUNT", 2)) / 2, MY[2] + 10);
      printT("ITEM HUNT");
      setCur(256 + (140 - textW("CENTER", 2)) / 2, MY[2] + 10);
      printT("CENTER");
      char cl[28];
      setSize(1);
      snprintf(cl, sizeof(cl), "at %s", battleBiomeName(wildBiome));
      setCur(70 + (140 - textW(cl, 1)) / 2, MY[0] + 36);
      printT(cl);
      snprintf(cl, sizeof(cl), "%u left today", (unsigned)pet.balanceLeftToday());
      setCur(256 + (140 - textW(cl, 1)) / 2, MY[0] + 36);
      printT(cl);
      snprintf(cl, sizeof(cl), "%u left today", (unsigned)pet.craftLeftToday());
      setCur(70 + (140 - textW(cl, 1)) / 2, MY[1] + 36);
      printT(cl);
      snprintf(cl, sizeof(cl), "%u left today", (unsigned)pet.forageLeftToday());
      setCur(256 + (140 - textW(cl, 1)) / 2, MY[1] + 36);
      printT(cl);
      snprintf(cl, sizeof(cl), "%u left today", pet.dailyItemLeft() ? 1u : 0u);
      setCur(70 + (140 - textW(cl, 1)) / 2, MY[2] + 36);
      printT(cl);
      setCur(256 + (140 - textW("heal HP + PP", 1)) / 2, MY[2] + 36);
      printT("heal HP + PP");
    }
  }

  // selector de comida
  if (feedMenuUntil) {
    if (!timeLeft(feedMenuUntil)) {
      feedMenuUntil = 0;
    } else {
      gfx->fillRoundRect(101 + UI_DX, 288, 264, 64, 14, UI_WHITE);
      gfx->drawRoundRect(101 + UI_DX, 288, 264, 64, 14, inkColor());
      drawMap(SPR_ICON_FOOD, 16, 110 + UI_DX, 296, 3, false);
      drawMap(SPR_ICON_BERRY_B, 16, 176 + UI_DX, 296, 3, false);
      drawMap(SPR_ICON_BERRY_G, 16, 242 + UI_DX, 296, 3, false);
      drawMap(SPR_ICON_CANDY, 16, 308 + UI_DX, 296, 3, false);
    }
  }

  // dialogo "soltar?" (pulsacion larga sobre el bicho)
  if (confirmUntil) {
    if (!timeLeft(confirmUntil)) {
      confirmUntil = 0;
    } else {
      gfx->fillRoundRect(94 + UI_DX, 168, 278, 152, 16, UI_WHITE);
      gfx->drawRoundRect(94 + UI_DX, 168, 278, 152, 16, UI_INK);
      // 48 y no 28: el buffer se dimensiono cuando toda cadena era de un byte
      // por caracter. Con una fila UTF-8, "%s 놓아줄까요?" mas el nombre pasa
      // de 28 y snprintf corta a mitad de una secuencia de 3 bytes, que la
      // fuente ya no sabe dibujar.
      gfx->setTextColor(UI_INK);
      setSize(2);
      if (confirmKind == 2) {
        setCur(centerX("Wipe Pokemon?", 2), 200);
        printT("Wipe Pokemon?");
      } else {
        char q[48];
        snprintf(q, sizeof(q), T(S_RELEASE_FMT), dexName(pet.speciesId));
        setCur(centerX(q, 2), 196);
        printT(q);
      }
      gfx->fillRoundRect(118 + UI_DX, 252, 100, 52, 12, UI_BAR_OK);
      gfx->setTextColor(UI_WHITE);
      setCur(118 + UI_DX + (100 - textW(T(S_YES), 2)) / 2, 270);
      printT(T(S_YES));
      gfx->fillRoundRect(248 + UI_DX, 252, 100, 52, 12, UI_BAR_BAD);
      setCur(248 + UI_DX + (100 - textW(T(S_NO), 2)) / 2, 270);
      printT(T(S_NO));
    }
  }

  // dialogo de decision (evolucionar/mantener, despedirse/quedaros)
  if (choiceKind) {
    if (!timeLeft(choiceUntil)) choiceKind = 0;
    else drawChoiceDialog();
  }

  flushUI();
  return true;
}

// ---------- Game Boy (Peanut-GB, ROM en la SD) ----------

#if HAS_SD
static void gbDrawOverlay() {
  auto btn = [](int16_t rx, int16_t ry, int16_t rw, int16_t rh, const char *lbl) {
    gfx->fillRoundRect(rx, ry, rw, rh, 10, C565(0x28, 0x28, 0x28));
    gfx->drawRoundRect(rx, ry, rw, rh, 10, UI_WHITE);
    gfx->setTextColor(UI_WHITE);
    setSize(1);
    setCur(rx + (rw - textW(lbl, 1)) / 2, ry + (rh - 8) / 2);
    printT(lbl);
  };
  btn(112, 360, 44, 36, "^");
  btn(112, 398, 44, 36, "v");
  btn(64, 398, 44, 36, "<");
  btn(160, 398, 44, 36, ">");
  btn(310, 398, 48, 40, "B");
  btn(370, 360, 48, 44, "A");
  btn(210, 400, 80, 32, "ST");
  btn(210, 360, 80, 32, "SEL");
  gfx->fillRoundRect(GB_EXIT_X, GB_EXIT_Y, GB_EXIT_W, GB_EXIT_H, 10, C565(0x28, 0x28, 0x28));
  gfx->drawRoundRect(GB_EXIT_X, GB_EXIT_Y, GB_EXIT_W, GB_EXIT_H, 10, UI_WHITE);
  gfx->setTextColor(UI_WHITE);
  setSize(2);
  setCur(GB_EXIT_X + (GB_EXIT_W - textW("EXIT", 2)) / 2, GB_EXIT_Y + 12);
  printT("EXIT");
}

void gbStart() {
  if (!sdReady) {
    Serial.println("GB: sin almacen — monta la SD o flashea LittleFS");
    return;
  }
  if (!gbCoreBegin()) {
    Serial.println("GB: falta ROM en /yellow.gb o /pokemon.gb (raiz)");
    return;
  }
  gbOpen = true;
  settingsOpen = false;
  wakeUI();
}

void gbStop() {
  if (!gbOpen) return;
  gbCoreEnd();
  gbOpen = false;
}

void gbRender() {
  gbCoreRunFrames(4);
  gfx->fillScreen(RGB565_BLACK);
  const uint16_t *fb = gbCoreFramebuffer();
  if (fb)
    gfx->draw16bitRGBBitmap(gbCoreFbX(), gbCoreFbY(), (uint16_t *)fb,
                            gbCoreFbWidth(), gbCoreFbHeight());
  gbDrawOverlay();
  flushUI();
}
#endif

// ---------- minijuego: toques con la pokeball ----------

void startSack() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
#if BOARD_AMOLED_175C
  if (!trainingCaptureReady) { showControlToast("Touch capture unavailable"); return; }
  trainingCapture.reset();
#endif
  sackOpen = true;
  sackUntil = millis() + 10000;
  sackOverUntil = 0;
  sackHits = 0;
  sackShake = 0;
  sackNewHi = false;
}

void sackTap() {
  if (!timeLeft(sackUntil)) return;  // ya termino el tiempo
  sackHits++;
  sackShake = 16;  // sacude el saco
}

void drawGameScene();  // prototipo (definida mas abajo)

void renderSack() {
  uint32_t now = millis();
  drawGameScene();  // fondo del habitat
  bool night = sceneHour() < 6 || sceneHour() >= 20;
  uint16_t ink = night ? UI_INK_NIGHT : UI_INK;

  // pantalla de resultado
  if (sackOverUntil) {
    if (!timeLeft(sackOverUntil)) {
#if BOARD_AMOLED_175C
      leaveSack();
#else
      sackOpen = false;
#endif
      return;
    }
    char b[20];
    snprintf(b, sizeof(b), T(S_HITS_FMT), sackHits);
    gfx->setTextColor(ink);
    setSize(4);
    setCur(centerX(b, 4), 150);
    printT(b);
    char g[18];
    snprintf(g, sizeof(g), T(S_STR_GAIN_FMT), sackGain);
    gfx->setTextColor(UI_BAR_BAD);
    setSize(3);
    setCur(centerX(g, 3), 210);
    printT(g);
    setSize(2);
    if (sackNewHi && sackHits > 0) {
      gfx->setTextColor(UI_BAR_WARN);
      setCur(centerX(T(S_NEW_RECORD), 2), 256);
      printT(T(S_NEW_RECORD));
    } else {
      char r[18];
      snprintf(r, sizeof(r), T(S_RECORD_FMT), pet.strHi);
      gfx->setTextColor(ink);
      setCur(centerX(r, 2), 256);
      printT(r);
    }
    flushUI();
    return;
  }

  // se acabaron los 10 s: aplicar entrenamiento
  if (!timeLeft(sackUntil)) {
    sackNewHi = (sackHits > pet.strHi);
    sackGain = pet.trainStrength(sackHits);
#if BOARD_AMOLED_175C
    Serial.printf("Strength training: hits=%u input_drops=%lu poll=20ms exit_hold=1000ms\n",
                  sackHits, (unsigned long)trainingCapture.dropped());
#endif
    sfxPlay(sackNewHi ? SFX_MEDAL : SFX_PLAY);
    sackOverUntil = now + 3500;
    flushUI();
    return;
  }

#if BOARD_AMOLED_175C
  // Everything below is I2C-free. Snapshot policy state before starting the
  // worker; RAII joins it on return, including the blocking QSPI flush.
  uint32_t exitHeld = trainingCapture.exitHeldMs(now);
  TrainingCapture::Frame captureFrame(trainingCapture, !screenIsLocked());
#endif
  // aporreo activo
  sackShake *= 0.84f;
  int off = (int)(sackShake * sinf(now * 0.05f));
  int sx = CX + off, top = 86, sy = 150;
  gfx->fillRect(CX - 3, 56, 6, top - 56, ink);          // gancho/cuerda
  gfx->fillRect(sx - 4, top - 30, 8, 34, ink);          // cadena
  gfx->fillRoundRect(sx - 42, top, 84, 150, 26, C565(0xb5, 0x3a, 0x3a));  // saco
  gfx->fillRoundRect(sx - 42, top, 84, 22, 18, C565(0x7e, 0x28, 0x28));   // tapa
  gfx->drawRoundRect(sx - 42, top, 84, 150, 26, ink);
  gfx->fillRect(sx - 42, top + 70, 84, 4, C565(0x7e, 0x28, 0x28));        // costura

  // contador de golpes
  char buf[8];
  snprintf(buf, sizeof(buf), "%u", sackHits);
  gfx->setTextColor(ink);
  setSize(6);
  setCur(centerX(buf, 6), 268);
  printT(buf);

  setSize(2);
  setCur(centerX(T(S_HIT_FAST), 2), 322);
  printT(T(S_HIT_FAST));

  // barra de tiempo
  uint32_t left = sackUntil - now;
  int bw = 280, fw = (int)((uint32_t)bw * left / 10000);
  gfx->fillRoundRect(CX - bw / 2, 350, bw, 16, 5, UI_TRACK);
  if (fw > 2) gfx->fillRoundRect(CX - bw / 2, 350, fw, 16, 5, UI_BAR_OK);
#if BOARD_AMOLED_175C
  // Visible, separated from the bag/count/time bar, fully inside the circle.
  const int ex = TrainingTouch::EXIT_X, ey = TrainingTouch::EXIT_Y;
  const int ew = TrainingTouch::EXIT_W, eh = TrainingTouch::EXIT_H;
  gfx->fillRoundRect(ex, ey, ew, eh, 8, UI_TRACK);
  int progress = (int)(ew * (exitHeld > 1000 ? 1000 : exitHeld) / 1000);
  if (progress > 2) gfx->fillRoundRect(ex, ey, progress, eh, 8, UI_BAR_WARN);
  gfx->drawRoundRect(ex, ey, ew, eh, 8, ink);
  gfx->setTextColor(ink);
  setSize(2);
  setCur(centerX(T(S_HOLD_EXIT), 2), ey + 16);
  printT(T(S_HOLD_EXIT));
#endif

  flushUI();
}

// fondo del minijuego: mismo bioma salvaje que la pantalla de inicio (wildBiome)
void drawGameScene() {
  int h = sceneHour();
  bool night = h < 6 || h >= 20;
  drawScene(pet.isEgg() ? 0 : wildBiome, millis(), night, sceneWeather());
}


// ---------------- POKECENTER ----------------
// Trykk den lysende Poké Ball-en på helbredelsesbrettet. 6 riktige trykk lader maskinen
// til 100 %, så helbredes hele party: full HP, status borte, full PP. Ingen dagsgrense.
#define CTR_N 6
static uint8_t ctrLit = 0, ctrDone = 0;
static bool ctrHealed = false;
static uint32_t ctrEndAt = 0;

void startCenter() {
  if (pet.isEgg() && !pet.isMysteryEgg()) return;
  centerOpen = true;
  ctrLit = (uint8_t)random(CTR_N);
  ctrDone = 0;
  ctrHealed = false;
  ctrEndAt = 0;
  wakeUI();
}

void centerTap(int16_t x, int16_t y) {
  if (ctrHealed) {
    if (millis() - ctrEndAt > 600) centerOpen = false;
    return;
  }
  if (y < 70) { centerOpen = false; return; }
  for (uint8_t i = 0; i < CTR_N; i++) {
    int cx = 118 + i * 46, cy = 262;
    int dx = x - cx, dy = y - cy;
    if (dx * dx + dy * dy > 24 * 24) continue;
    if (i != ctrLit) { sfxPlay(SFX_DENY); return; }
    ctrDone++;
    sfxPlay(SFX_PLAY);
    if (ctrDone >= CTR_N) {
      pet.healParty();
      pet.flushSave();
      ctrHealed = true;
      ctrEndAt = millis();
      sfxPlay(SFX_MEDAL);
    } else {
      ctrLit = (uint8_t)((ctrLit + 1 + random(CTR_N - 1)) % CTR_N);
    }
    return;
  }
}

void renderCenter() {
  gfx->fillScreen(RGB565_BLACK);
  // Pokécenter: lys vegg, rød stripe
  gfx->fillRect(0, 0, LCD_WIDTH, LCD_HEIGHT, C565(0xf6, 0xee, 0xea));
  gfx->fillRect(0, 0, LCD_WIDTH, 96, C565(0xe0, 0x3a, 0x3a));
  gfx->fillCircle(CX, 96, 34, UI_WHITE);
  gfx->drawCircle(CX, 96, 34, RGB565_BLACK);
  gfx->fillRect(CX - 34, 92, 68, 8, RGB565_BLACK);
  gfx->fillCircle(CX, 96, 10, UI_WHITE);
  gfx->drawCircle(CX, 96, 10, RGB565_BLACK);
  gfx->setTextColor(UI_WHITE);
  setSize(3);
  setCur(centerX("POKECENTER", 3), 30);
  printT("POKECENTER");

  if (ctrHealed) {
    gfx->fillRoundRect(63, 170, 340, 130, 16, UI_WHITE);
    gfx->drawRoundRect(63, 170, 340, 130, 16, RGB565_BLACK);
    gfx->setTextColor(RGB565_BLACK);
    setSize(3);
    setCur(centerX("ALL HEALED!", 3), 192);
    printT("ALL HEALED!");
    setSize(2);
    setCur(centerX("HP + PP restored", 2), 240);
    printT("HP + PP restored");
    if (millis() - ctrEndAt > 4000) centerOpen = false;
    flushUI();
    return;
  }
  gfx->setTextColor(RGB565_BLACK);
  setSize(2);
  setCur(centerX("Tap the glowing ball!", 2), 150);
  printT("Tap the glowing ball!");
  // brett
  gfx->fillRoundRect(84, 232, 298, 62, 18, C565(0xd0, 0xd4, 0xdc));
  gfx->drawRoundRect(84, 232, 298, 62, 18, RGB565_BLACK);
  for (uint8_t i = 0; i < CTR_N; i++) {
    int cx = 118 + i * 46, cy = 262;
    bool lit = i == ctrLit;
    if (lit) gfx->fillCircle(cx, cy, 22, C565(0xff, 0xe0, 0x60));
    gfx->fillCircle(cx, cy, 16, UI_WHITE);
    gfx->fillArc(cx, cy, 16, 0, 180, 360, lit ? C565(0xff, 0x40, 0x40) : C565(0xc8, 0x8a, 0x8a));
    gfx->drawCircle(cx, cy, 16, RGB565_BLACK);
    gfx->drawFastHLine(cx - 16, cy, 32, RGB565_BLACK);
    gfx->fillCircle(cx, cy, 5, UI_WHITE);
    gfx->drawCircle(cx, cy, 5, RGB565_BLACK);
  }
  // lading
  int bx = 103, by = 326, bw = 260, bh = 18;
  gfx->fillRoundRect(bx, by, bw, bh, 8, UI_WHITE);
  int fw = (bw - 4) * ctrDone / CTR_N;
  if (fw > 0) gfx->fillRoundRect(bx + 2, by + 2, fw, bh - 4, 6, UI_BAR_OK);
  gfx->drawRoundRect(bx, by, bw, bh, 8, RGB565_BLACK);
  char pc[16];
  snprintf(pc, sizeof(pc), "%u%%", (unsigned)(ctrDone * 100 / CTR_N));
  setSize(2);
  setCur(centerX(pc, 2), 354);
  printT(pc);
  setSize(1);
  setCur(centerX("Top edge = leave", 1), 392);
  printT("Top edge = leave");
  flushUI();
}

// ---------------- TRAVEL (Hurdles, inspirert av botero50/TamaPoke Eevee Run) ----------------
// Aktiv Pokémon løper langs en løype i gjeldende bioma og hopper over 6 hindre på trykk.
// Når løypa er fullført, reiser man til et TILFELDIG nytt sted (aldri samme som nå).
#define TRV_GOAL 20
#define TRV_GROUND 326
#define TRV_PET_X 124
#define TRV_OBS_N 3
struct TrvObs { float x; uint8_t kind; bool alive; bool passed; };
static TrvObs trvObs[TRV_OBS_N];
static float trvY = 0, trvVY = 0;
static bool trvAir = false;
static uint8_t trvCleared = 0, trvHearts = 1, trvState = 0;  // 1 liv  // 0 spiller, 1 ankommet, 2 snublet
static uint8_t trvNewBiome = 0;
static uint8_t trvLoot[2] = { 0, 0 }, trvLootN = 0;
static uint32_t trvLastMs = 0, trvSpawnAt = 0, trvInvUntil = 0, trvEndAt = 0;

static void travelReset() {
  uint32_t now = millis();
  for (int i = 0; i < TRV_OBS_N; i++) trvObs[i].alive = false;
  trvY = 0; trvVY = 0; trvAir = false;
  trvCleared = 0; trvHearts = 1; trvState = 0;
  trvLastMs = now;
  trvSpawnAt = now + 900;
  trvInvUntil = 0;
  trvEndAt = 0;
}

void startTravel() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  travelOpen = true;
  travelReset();
  wakeUI();
}

void travelTap(int16_t x, int16_t y) {
  (void)x;
  uint32_t now = millis();
  if (trvState == 1) {
    if (now - trvEndAt > 700) travelOpen = false;
    return;
  }
  if (trvState == 2) {
    if (now - trvEndAt > 500) {
      if (y < 72) travelOpen = false;
      else travelReset();
    }
    return;
  }
  if (y < 64) { travelOpen = false; return; }  // toppkanten: avbryt reise
  if (!trvAir) {
    trvAir = true;
    trvVY = 0.62f;  // spenstig hopp (px/ms)
    sfxPlay(SFX_TAP);
  }
}

void renderTravel() {
  uint32_t now = millis();
  drawTiltBackdrop(wildBiome, now);

  if (trvState == 1) {
    gfx->fillRoundRect(78, 148, 310, 134, 16, UI_WHITE);
    gfx->drawRoundRect(78, 148, 310, 134, 16, RGB565_BLACK);
    gfx->setTextColor(RGB565_BLACK);
    setSize(2);
    setCur(centerX("ARRIVED AT", 2), 168);
    printT("ARRIVED AT");
    setSize(3);
    const char *bn = battleBiomeName(trvNewBiome);
    setCur(centerX(bn, 3), 200);
    printT(bn);
    setSize(1);
    if (trvLootN > 0) {
      char fl[48];
      if (trvLootN >= 2)
        snprintf(fl, sizeof(fl), "Found: %s + %s", ING_TBL[trvLoot[0]].shortName, ING_TBL[trvLoot[1]].shortName);
      else
        snprintf(fl, sizeof(fl), "Found: %s", ING_TBL[trvLoot[0]].shortName);
      setCur(centerX(fl, 1), 238);
      printT(fl);
    }
    setCur(centerX("Joy +10! Tap to continue", 1), 258);
    printT("Joy +10! Tap to continue");
    if (now - trvEndAt > 3600) travelOpen = false;
    flushUI();
    return;
  }
  if (trvState == 2) {
    gfx->fillRoundRect(88, 156, 290, 118, 16, UI_WHITE);
    gfx->drawRoundRect(88, 156, 290, 118, 16, RGB565_BLACK);
    gfx->setTextColor(RGB565_BLACK);
    setSize(3);
    setCur(centerX("TRIPPED!", 3), 176);
    printT("TRIPPED!");
    setSize(2);
    setCur(centerX("Tap to retry", 2), 218);
    printT("Tap to retry");
    setSize(1);
    setCur(centerX("Top edge = leave", 1), 250);
    printT("Top edge = leave");
    flushUI();
    return;
  }

  uint32_t dt = now - trvLastMs;
  if (dt > 80) dt = 80;
  trvLastMs = now;
  // hastigheten økes litt for hver 5. hindring (ved 5, 10 og 15): +12 % per trinn
  uint8_t tier = (uint8_t)(trvCleared / 5);
  float spd = 0.24f * (1.0f + 0.12f * tier);

  // hoppfysikk
  if (trvAir) {
    trvY += trvVY * dt;
    trvVY -= 0.00175f * dt;
    if (trvY <= 0) { trvY = 0; trvVY = 0; trvAir = false; }
  }

  // spawn hindre
  if (now >= trvSpawnAt) {
    for (int i = 0; i < TRV_OBS_N; i++) {
      if (!trvObs[i].alive) {
        trvObs[i] = { 490.0f, (uint8_t)random(3), true, false };
        break;
      }
    }
    // samme avstand i piksler mellom hindrene uansett fart (god tid til å lande og hoppe igjen)
    trvSpawnAt = now + (uint32_t)((1150 + random(550)) * (0.24f / spd));
  }

  // flytt hindre + kollisjon
  for (int i = 0; i < TRV_OBS_N; i++) {
    if (!trvObs[i].alive) continue;
    TrvObs &o = trvObs[i];
    o.x -= spd * dt;
    if (o.x < -60) { o.alive = false; continue; }
    int ow = o.kind == 2 ? 36 : 24;
    int oh = o.kind == 1 ? 42 : 28;
    if (!o.passed && o.x + ow < TRV_PET_X - 20) {
      o.passed = true;
      trvCleared++;
      sfxPlay(SFX_PLAY);
      if (trvCleared >= TRV_GOAL) {
        trvNewBiome = battlePickTravelBiome(wildBiome, (uint32_t)random(100000));
        wildBiome = trvNewBiome;
        saveWildBiome();
        pet.joy = (uint8_t)(pet.joy + 10 > 100 ? 100 : pet.joy + 10);
        pet.addFriendship(2);
        trvLootN = pet.travelLoot(wildBiome, trvLoot, 2);
        pet.markSave();
        trvState = 1;
        trvEndAt = now;
        sfxPlay(SFX_MEDAL);
        char tm[36];
        snprintf(tm, sizeof(tm), "Arrived at %s!", battleBiomeName(wildBiome));
        tpShowToast(tm, 4000);
        flushUI();
        return;
      }
    }
    bool hitX = (o.x < TRV_PET_X + 18) && (o.x + ow > TRV_PET_X - 18);
    bool hitY = trvY < (float)(oh - 6);
    if (hitX && hitY && now >= trvInvUntil) {
      o.alive = false;
      trvInvUntil = now + 900;
      sfxPlay(SFX_DENY);
      if (trvHearts > 0) trvHearts--;
      if (trvHearts == 0) {
        trvState = 2;
        trvEndAt = now;
        flushUI();
        return;
      }
    }
  }

  // løypelinje med rullende markeringer
  gfx->fillRect(0, TRV_GROUND, LCD_WIDTH, 6, C565(0x6e, 0x48, 0x28));
  for (int d = 0; d < 8; d++) {
    int gx = (int)(((int)(d * 60) - (int)(now * spd)) % 480);
    if (gx < 0) gx += 480;
    gfx->fillRect(gx, TRV_GROUND + 14, 22, 4, C565(0xb4, 0x82, 0x4c));
  }

  // tegn hindre (hekk / høy hekk / steiner)
  for (int i = 0; i < TRV_OBS_N; i++) {
    if (!trvObs[i].alive) continue;
    int x = (int)trvObs[i].x;
    uint8_t k = trvObs[i].kind;
    if (k == 1) {  // høy hekk
      gfx->fillRect(x + 3, TRV_GROUND - 42, 4, 42, UI_WHITE);
      gfx->fillRect(x + 17, TRV_GROUND - 42, 4, 42, UI_WHITE);
      gfx->fillRoundRect(x, TRV_GROUND - 42, 24, 12, 3, UI_BAR_BAD);
      gfx->drawRoundRect(x, TRV_GROUND - 42, 24, 12, 3, RGB565_BLACK);
    } else if (k == 2) {  // to steiner
      gfx->fillRoundRect(x, TRV_GROUND - 26, 20, 26, 7, C565(0x8c, 0x94, 0xa0));
      gfx->drawRoundRect(x, TRV_GROUND - 26, 20, 26, 7, RGB565_BLACK);
      gfx->fillRoundRect(x + 16, TRV_GROUND - 22, 20, 22, 7, C565(0x78, 0x80, 0x8c));
      gfx->drawRoundRect(x + 16, TRV_GROUND - 22, 20, 22, 7, RGB565_BLACK);
    } else {  // hekk
      gfx->fillRect(x + 3, TRV_GROUND - 28, 4, 28, UI_WHITE);
      gfx->fillRect(x + 17, TRV_GROUND - 28, 4, 28, UI_WHITE);
      gfx->fillRoundRect(x, TRV_GROUND - 28, 24, 10, 3, UI_BAR_WARN);
      gfx->drawRoundRect(x, TRV_GROUND - 28, 24, 10, 3, RGB565_BLACK);
    }
  }

  // aktiv Pokémon (blinker kort ved treff)
  bool blink = now < trvInvUntil && ((now / 90) & 1);
  if (!blink)
    drawOneBattle(0, pet.speciesId, pet.shiny, TRV_PET_X, TRV_GROUND - (int)trvY, 72, 68);

  // topp-HUD: hvit pille med tittel, fremdrift og hjerter
  gfx->fillRoundRect(118, 26, 230, 34, 14, UI_WHITE);
  gfx->drawRoundRect(118, 26, 230, 34, 14, RGB565_BLACK);
  char hdr[28];
  snprintf(hdr, sizeof(hdr), "TRAVEL  %u/%u", trvCleared, TRV_GOAL);
  gfx->setTextColor(RGB565_BLACK);
  setSize(2);
  setCur(centerX(hdr, 2), 35);
  printT(hdr);

  // fremdriftsbar + hjerter under pillen
  int px = 123, py = 68, pw = 220, ph = 12;
  gfx->fillRoundRect(px, py, pw, ph, 6, UI_WHITE);
  int fw = (pw - 4) * trvCleared / TRV_GOAL;
  if (fw > 0) gfx->fillRoundRect(px + 2, py + 2, fw, ph - 4, 4, UI_BAR_OK);
  gfx->drawRoundRect(px, py, pw, ph, 6, RGB565_BLACK);
  // 1 liv: ett hjerte
  gfx->fillCircle(CX, 94, 6, trvHearts ? UI_BAR_BAD : UI_TRACK);

  gfx->setTextColor(wildBiome == 2 || wildBiome == 3 || wildBiome == 4 ? UI_WHITE : RGB565_BLACK);
  setSize(2);
  setCur(centerX("Tap to jump!", 2), 366);
  printT("Tap to jump!");
  setSize(1);
  setCur(centerX("Top edge = leave", 1), 398);
  printT("Top edge = leave");
  flushUI();
}

static int statBarX() {
  const StrId ids[] = { S_STAT_ATK, S_STAT_DEF, S_STAT_SPE, S_STAT_WGT, S_VIN };
  int ancho = 0;
  for (StrId id : ids) {
    int w = textW(T(id), 2);
    if (w > ancho) ancho = w;
  }
  int x = 96 + UI_DX + ancho + 12;   // 12 px de aire entre etiqueta y barra
  return x < 150 + UI_DX ? 150 + UI_DX : x;
}

void drawCardStat(int y, const char *label, uint16_t val, uint16_t maxBar, uint16_t color) {
  gfx->setTextColor(UI_INK);
  setSize(2);
  setCur(96 + UI_DX, y);
  printT(label);
  char num[8];
  snprintf(num, sizeof(num), "%u", val);
  setCur(330 + UI_DX, y);
  printT(num);
  int bx = statBarX();
  int bw = 310 + UI_DX - bx;   // la barra siempre acaba en 310, dejando aire hasta el numero
  int fw = (int)val * bw / maxBar;
  if (fw > bw) fw = bw;
  gfx->fillRoundRect(bx, y + 2, bw, 11, 3, UI_TRACK);
  if (fw > 2) gfx->fillRoundRect(bx, y + 2, fw, 11, 3, color);
}

// ---------- ajuste de hora en pantalla (deslizar abajo) ----------
// El usuario pone su hora LOCAL. Sin zona horaria (lo normal) se usa tal cual,
// como siempre; con una zona puesta (TZ) se convierte a UTC con mktime.
// Preserva el dia local (no rompe racha/edad) y no aplica envejecimiento.

void openClock() {
  uint32_t e = pet.lastSeenEpoch ? pet.lastSeenEpoch : rtcEpoch();
  clockEditFields(e, clockH, clockM);
  clockOpen = true;
}

void applyClock() {
  uint32_t base = pet.lastSeenEpoch ? pet.lastSeenEpoch : rtcEpoch();
  uint32_t e = clockEditEpoch(base, clockH, clockM);  // always yields a time, even with no RTC yet
  rtcSetEpoch(e);
  pet.setClock(e);
  clockOpen = false;
  if (clockFromSettings) settingsOpen = true;  // OK: tilbake til Settings
  clockFromSettings = false;
}

void drawClockBtn(int x, int y, const char *l) {
  gfx->fillRoundRect(x, y, 58, 58, 12, UI_WHITE);
  gfx->drawRoundRect(x, y, 58, 58, 12, UI_INK);
  gfx->setTextColor(UI_INK);
  setSize(4);
  setCur(x + 17, y + 15);
  printT(l);
}

// pildoras de idioma centradas en y; rellena la activa
#define LANG_PILL_Y 296
#define LANG_PILL_H 30
#define LANG_PILL_X (336 + UI_DX)          // pildora de idioma (cicla LANG_COUNT al tocar)
#define LANG_PILL_W 96
#define SND_PILL_X (34 + UI_DX)          // pildora de sonido (cicla alto, medio, bajo y apagado)
#define SND_PILL_W 96
#define BRI_PILL_X (183 + UI_DX)         // pildora de brillo, centrada (cicla los niveles al tocar)
#define BRI_PILL_W 100
static const char *const LANG_CODES[LANG_COUNT] = { "ES", "EN", "FR", "DE", "IT", "PT", "JA", "KO", "NL" };

// tres barras crecientes (brillo, volumen); las `lit` primeras van rellenas
static void drawLevelBars(int x, int lit) {
  for (int i = 0; i < 3; i++) {
    int bh = 8 + i * 5, bx = x + i * 14, by = LANG_PILL_Y + LANG_PILL_H - 6 - bh;
    if (i < lit) gfx->fillRect(bx, by, 9, bh, UI_BAR_OK);
    gfx->drawRect(bx, by, 9, bh, UI_INK);
  }
}

void renderClock() {
  gfx->fillScreen(RGB565_BLACK);
  fillBackdrop(UI_BG_DAY);
  drawBattery(UI_INK);
  gfx->setTextColor(UI_INK);
  setSize(3);
  setCur(centerX(T(S_SET_TIME), 3), 44);
  printT(T(S_SET_TIME));

  char t[8];
  snprintf(t, sizeof(t), "%02d:%02d", clockH, clockM);
  setSize(7);
  setCur(CX - 105, 108);
  printT(t);

  drawClockBtn(104 + UI_DX, 190, "-");  // hora -
  drawClockBtn(170 + UI_DX, 190, "+");  // hora +
  drawClockBtn(252 + UI_DX, 190, "-");  // min -
  drawClockBtn(318 + UI_DX, 190, "+");  // min +
  setSize(2);
  gfx->setTextColor(UI_TRACK);
  setCur(120 + UI_DX, 256);
  printT(T(S_HOUR));
  setCur(276 + UI_DX, 256);
  printT(T(S_MIN));

  // sonido (izquierda de la fila): un altavoz y tres barras con el volumen, o una X si esta apagado
  gfx->fillRoundRect(SND_PILL_X, LANG_PILL_Y, SND_PILL_W, LANG_PILL_H, 8, UI_WHITE);
  gfx->drawRoundRect(SND_PILL_X, LANG_PILL_Y, SND_PILL_W, LANG_PILL_H, 8, UI_INK);
  {
    int sx = SND_PILL_X + 18, sy = LANG_PILL_Y + LANG_PILL_H / 2;
    gfx->fillRect(sx, sy - 4, 5, 8, UI_INK);                           // cuerpo del altavoz
    gfx->fillTriangle(sx + 4, sy, sx + 12, sy - 9, sx + 12, sy + 9, UI_INK);  // bocina
    if (audioEnabled()) {
      drawLevelBars(SND_PILL_X + 46, VOL_LEVELS - audioVolume());
    } else {
      int xx = SND_PILL_X + 58;
      for (int d = -1; d <= 1; d++) {  // X de 3 px de grueso
        gfx->drawLine(xx - 7 + d, sy - 7, xx + 7 + d, sy + 7, UI_BAR_BAD);
        gfx->drawLine(xx - 7 + d, sy + 7, xx + 7 + d, sy - 7, UI_BAR_BAD);
      }
    }
  }

  // nivel de brillo (centro de la fila): un sol y tres barras, las encendidas son el nivel
  gfx->fillRoundRect(BRI_PILL_X, LANG_PILL_Y, BRI_PILL_W, LANG_PILL_H, 8, UI_WHITE);
  gfx->drawRoundRect(BRI_PILL_X, LANG_PILL_Y, BRI_PILL_W, LANG_PILL_H, 8, UI_INK);
  {
    int sx = BRI_PILL_X + 26, sy = LANG_PILL_Y + LANG_PILL_H / 2;
    gfx->fillCircle(sx, sy, 5, UI_INK);
    static const int8_t RAY[8][2] = { {1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, -1}, {1, -1}, {-1, 1} };
    for (int i = 0; i < 8; i++) {
      int k = i < 4 ? 8 : 6, e = i < 4 ? 11 : 9;  // las diagonales algo mas cortas
      gfx->drawLine(sx + RAY[i][0] * k, sy + RAY[i][1] * k, sx + RAY[i][0] * e, sy + RAY[i][1] * e, UI_INK);
    }
    drawLevelBars(BRI_PILL_X + 52, BRIGHT_LEVELS - userDim);
  }

  // selector de idioma: una pildora que cicla los 6 idiomas al tocar
  gfx->fillRoundRect(LANG_PILL_X, LANG_PILL_Y, LANG_PILL_W, LANG_PILL_H, 8, UI_WHITE);
  gfx->drawRoundRect(LANG_PILL_X, LANG_PILL_Y, LANG_PILL_W, LANG_PILL_H, 8, UI_INK);
  char lp[10];
  snprintf(lp, sizeof(lp), "%s >", LANG_CODES[gLang]);
  gfx->setTextColor(UI_INK);
  setSize(2);
  setCur(LANG_PILL_X + (LANG_PILL_W - textW(lp, 2)) / 2, LANG_PILL_Y + 8);
  printT(lp);

  gfx->fillRoundRect(133 + UI_DX, 340, 200, 48, 14, UI_BAR_OK);
  gfx->setTextColor(UI_BG_DAY);
  setSize(3);
  setCur(CX - 18, 352);
  printT("OK");

  gfx->setTextColor(UI_TRACK);
  setSize(2);
  setCur(centerX(T(S_CLOCK_CANCEL), 2), 410);
  printT(T(S_CLOCK_CANCEL));

  // version del firmware (discreta, abajo del todo)
  char ver[20];
  snprintf(ver, sizeof(ver), "TamaPoke v%s", FW_VERSION);
  setSize(1);
  setCur(centerX(ver, 1), 436);
  printT(ver);
  flushUI();
}

void clockTap(int16_t x, int16_t y) {
  if (y >= 190 && y <= 248) {  // fila de botones +/-
    if (x >= 104 + UI_DX && x < 162 + UI_DX) clockH = (clockH + 23) % 24;
    else if (x >= 170 + UI_DX && x < 228 + UI_DX) clockH = (clockH + 1) % 24;
    else if (x >= 252 + UI_DX && x < 310 + UI_DX) clockM = (clockM + 59) % 60;
    else if (x >= 318 + UI_DX && x < 376 + UI_DX) clockM = (clockM + 1) % 60;
    return;
  }
  if (y >= LANG_PILL_Y && y <= LANG_PILL_Y + LANG_PILL_H) {
    if (x >= SND_PILL_X && x < SND_PILL_X + SND_PILL_W) {  // cicla sonido: alto, medio, bajo, apagado
      if (!audioEnabled()) {
        audioSetVolume(0);
        audioSetEnabled(true);
      } else if (audioVolume() + 1 < VOL_LEVELS) {
        audioSetVolume(audioVolume() + 1);
      } else {
        audioSetEnabled(false);
      }
      if (audioEnabled()) sfxPlay(SFX_TAP);    // se oye el nivel nuevo
      return;
    }
    if (x >= BRI_PILL_X && x < BRI_PILL_X + BRI_PILL_W) {  // cicla brillo: alto, medio, bajo
      userDim = (userDim + 1) % BRIGHT_LEVELS;
      Preferences p;
      p.begin("tamapoke", false);
      p.putUChar("bri", userDim);
      p.end();
      sfxPlay(SFX_TAP);
      return;
    }
    if (x >= LANG_PILL_X && x < LANG_PILL_X + LANG_PILL_W) {  // cicla idioma
      setLang((Lang)((gLang + 1) % LANG_COUNT));
      applyLangFont();  // la fuente cambia con el idioma
      sfxPlay(SFX_TAP);
      return;
    }
  }
  if (y >= 340 && y <= 388 && x >= 133 + UI_DX && x <= 333 + UI_DX) { applyClock(); return; }
}

// llama + numero de racha arriba a la izquierda
void drawStreakBadge() {
  if (pet.streak < 1) return;
  int x = 26, y = 16;
  gfx->fillTriangle(x + 8, y, x + 1, y + 17, x + 15, y + 17, UI_BAR_BAD);
  gfx->fillTriangle(x + 8, y + 7, x + 4, y + 17, x + 12, y + 17, UI_BAR_WARN);
  char s[6];
  snprintf(s, sizeof(s), "%u", pet.streak);
  gfx->setTextColor(inkColor());
  setSize(2);
  setCur(x + 22, y + 2);
  printT(s);
}

// banner temporal: medalla nueva o hito de racha
void drawCelebration() {
  const char *l1 = nullptr, *l2 = nullptr;
  // 32 y no 20: "%u にちれんぞく！" ya pasa de 20 con una sola cifra, y snprintf
  // cortaba a mitad de un caracter de 3 bytes.
  char buf[32];
  if (pet.showMedal()) {
    for (int i = 0; i < MED_COUNT; i++)
      if (pet.newMedal & (1 << i)) { l2 = medalName(i); break; }
    l1 = T(S_MEDAL_BANNER);
    // checkDaily() sets newMedal = 0x8000 (daily goal, no medal bit): l2 stayed
    // nullptr and centerX/printT -> strlen(nullptr) crashed right after the first
    // win/catch of the day (and the deferred save with the catch was lost).
    if (!l2) { l1 = T(S_GREAT); l2 = "Daily goal!"; }
  } else if (pet.showMilestone()) {
    snprintf(buf, sizeof(buf), T(S_STREAK_DAYS_FMT), pet.streak);
    l1 = T(S_GREAT);
    l2 = buf;
  }
  if (!l1) return;
  gfx->fillRoundRect(73 + UI_DX, 150, 320, 96, 16, UI_BAR_WARN);
  gfx->drawRoundRect(73 + UI_DX, 150, 320, 96, 16, UI_INK);
  gfx->setTextColor(UI_INK);
  setSize(3);
  setCur(centerX(l1, 3), 176);
  printT(l1);
  setSize(2);
  setCur(centerX(l2, 2), 212);
  printT(l2);
}

// medallas en la ficha: badge con etiqueta, color si conseguida
void drawMedalBadge(int x, int y, int i) {
  bool got = pet.hasMedal(1 << i);
  gfx->fillRoundRect(x, y, 100, 24, 6, got ? UI_BAR_OK : UI_TRACK);
  if (!got) gfx->drawRoundRect(x, y, 100, 24, 6, UI_TRACK);
  gfx->setTextColor(got ? UI_BG_DAY : 0x9492);
  setSize(2);
  setCur(x + (100 - textW(medalLabel(i), 2)) / 2, y + 5);
  printT(medalLabel(i));
}

// pagina 0: perfil (retrato grande, identidad, racha, vinculo, baya)
void renderCardProfile() {
  const DexEntry &d = DEX_TBL[pet.speciesId];
  const char *nm = pet.nick[0] ? pet.nick : dexName(pet.speciesId);
  char head[32];
  snprintf(head, sizeof(head), T(S_NAME_FMT), pet.shiny ? "*" : "", nm, pet.level());
  gfx->setTextColor(d.accent);
  // auto-encoge: a tamano 3 los nombres largos no caben en la franja estrecha de
  // arriba de la pantalla redonda, asi que se cortaban por el borde. El ancho se
  // MIDE con textW(): strlen() cuenta bytes, y en una fila UTF-8 no hay un byte
  // por caracter ni todos miden lo mismo. Con la fuente clasica textW() devuelve
  // strlen()*6*size, o sea exactamente la cuenta anterior: no mueve un pixel en
  // los seis idiomas latinos (11 caracteres a tamano 3 son esos 198 px).
  setSize(3);
  int hts = (textW(head, 3) <= 198) ? 3 : 2;
  setSize(hts);
  setCur(centerX(head, hts), hts == 3 ? 34 : 40);
  printT(head);
  if (pet.nick[0]) {  // especie real bajo el apodo
    const char *sp = dexName(pet.speciesId);
    char par[32];
    snprintf(par, sizeof(par), "(%s)", sp);
    gfx->setTextColor(UI_TRACK);
    setSize(2);
    setCur(centerX(par, 2), 64);   // medido, no contado en bytes
    printT(par);
  }

  // retrato grande animado
  if (pmd.loaded) drawPmdAct(PMD_IDLE, CX, 206, millis(), true, false, 4);

  // racha con llama
  int sx = 138 + UI_DX, sy = 224;
  gfx->fillTriangle(sx + 8, sy, sx + 1, sy + 18, sx + 15, sy + 18, UI_BAR_BAD);
  gfx->fillTriangle(sx + 8, sy + 7, sx + 4, sy + 18, sx + 12, sy + 18, UI_BAR_WARN);
  char rl[40];  // en japones pierde cifras con 30 a partir de 100 dias
  snprintf(rl, sizeof(rl), T(S_STREAK_FMT), pet.streak, pet.bestStreak);
  gfx->setTextColor(UI_INK);
  setSize(2);
  setCur(sx + 24, sy + 2);
  printT(rl);

  drawCardStat(258, T(S_VIN), pet.bond, 100, C565(0xd4, 0x52, 0x7e));

  const char *berry = !pet.berryKnown ? T(S_BERRY_UNK)
                      : pet.lovesBerry(0) ? T(S_BERRY_RED)
                      : pet.lovesBerry(1) ? T(S_BERRY_BLUE)
                                          : T(S_BERRY_GREEN);
  char info[48];
  snprintf(info, sizeof(info), T(S_INFO_FMT), berry,
           (unsigned long)(pet.ageMinutes / 1440));
  gfx->setTextColor(UI_INK);
  setSize(2);
  setCur(centerX(info, 2), 286);
  printT(info);

  gfx->setTextColor(UI_TRACK);
  setCur(centerX(T(S_RENAME_HINT), 2), 312);
  printT(T(S_RENAME_HINT));

  gfx->fillRoundRect(93 + UI_DX, 336, 280, 36, 8, UI_BAR_BAD);
  gfx->setTextColor(UI_BG_DAY);
  setSize(2);
  setCur(centerX("RELEASE", 2), 346);
  printT("RELEASE");
}

// pagina 1: combate (4 barras + boton de entrenar)
void renderCardStats() {
  gfx->setTextColor(UI_INK);
  setSize(3);
  setCur(centerX(T(S_BATTLE), 3), 48);
  printT(T(S_BATTLE));

  drawCardStat(102, T(S_STAT_ATK), pet.atkStat(), 260, UI_BAR_BAD);
  drawCardStat(138, T(S_STAT_DEF), pet.defStat(), 260, 0x4C98);
  drawCardStat(174, T(S_STAT_SPE), pet.speStat(), 260, UI_BAR_WARN);
  drawCardStat(210, T(S_STAT_WGT), pet.weight, 100, 0xB3C8);
  drawCardStat(246, "FRIEND", pet.friendship(), 255, C565(0xf0, 0x60, 0x90));  // vennskap (Yellow)

  // ITEM BAG: steiner, Rare Candy og TM/HM (svart tekst på lys knapp)
  gfx->fillRoundRect(96 + UI_DX, 288, 274, 52, 14, UI_WHITE);
  gfx->drawRoundRect(96 + UI_DX, 288, 274, 52, 14, RGB565_BLACK);
  gfx->drawRoundRect(97 + UI_DX, 289, 272, 50, 13, RGB565_BLACK);
  gfx->setTextColor(RGB565_BLACK);
  char b[24];
  snprintf(b, sizeof(b), "ITEM BAG (%u)", (unsigned)pet.itemCount());
  setSize(2);
  setCur(centerX(b, 2), 306);
  printT(b);
}

// pagina 2: medallas con etiqueta descriptiva
void renderCardMedals() {
  int got = 0;
  for (int i = 0; i < MED_COUNT; i++)
    if (pet.hasMedal(1 << i)) got++;
  char head[24];
  snprintf(head, sizeof(head), T(S_MEDALS_FMT), got, MED_COUNT);
  gfx->setTextColor(UI_INK);
  setSize(3);
  setCur(centerX(head, 3), 48);
  printT(head);

  for (int i = 0; i < MED_COUNT; i++) {
    int x = 28 + UI_DX + (i % 2) * 206, y = 104 + (i / 2) * 54;
    bool g = pet.hasMedal(1 << i);
    gfx->fillRoundRect(x, y, 196, 44, 10, g ? UI_BAR_OK : UI_TRACK);
    if (g) {  // marca de conseguida
      gfx->fillCircle(x + 22, y + 22, 11, UI_BG_DAY);
      gfx->setTextColor(UI_BAR_OK);
      setSize(2);
      setCur(x + 16, y + 13);
      printT("v");
    }
    gfx->setTextColor(g ? UI_BG_DAY : 0x8410);
    setSize(2);
    setCur(x + 44, y + 14);
    printT(medalDesc(i));
  }
}

// pagina 3: progreso (nivel, evolucion, descuidos) — saca a la luz mecanicas
// que antes eran invisibles (cuanto falta para subir/evolucionar y por que)
void renderCardProgress() {
  const DexEntry &d = DEX_TBL[pet.speciesId];
  gfx->setTextColor(UI_INK);
  setSize(3);
  setCur(centerX(T(S_PROGRESS), 3), 44);
  printT(T(S_PROGRESS));

  // nivel grande
  char lv[10];
  snprintf(lv, sizeof(lv), T(S_LVL_FMT), pet.level());
  setSize(5);
  setCur(centerX(lv, 5), 86);
  printT(lv);

  uint32_t span = pet.xpSpanThisLevel();
  uint32_t into = pet.xpIntoLevel();
  if (span < 1) span = 1;
  int bx = 93 + UI_DX, bw = 280, by = 158, bh = 22;
  gfx->fillRoundRect(bx, by, bw, bh, 6, UI_TRACK);
  int fw = (int)((bw - 4) * into / span);
  if (fw > 0) gfx->fillRoundRect(bx + 2, by + 2, fw, bh - 4, 5, UI_BAR_OK);
  char nx[32];
  snprintf(nx, sizeof(nx), "EXP %lu / %lu -> Lv%u", (unsigned long)into,
           (unsigned long)span, (unsigned)(pet.level() + 1));
  gfx->setTextColor(UI_INK);
  setSize(2);
  setCur(centerX(nx, 2), by + 32);
  printT(nx);

  // estado de evolucion
  gfx->setTextColor(UI_TRACK);
  setCur(centerX(T(S_EVO_LABEL), 2), 230);
  printT(T(S_EVO_LABEL));
  char evoBuf[32];
  const char *evo;
  uint16_t evoCol = UI_INK;
  if (d.evolvesTo == 0) {
    evo = T(S_FINAL_FORM);
  } else if (evoRequirementText(pet.speciesId, evoBuf, sizeof(evoBuf))) {
    evo = evoBuf;  // "Needs Fire Stone" / "Needs Link Trade"
    evoCol = RGB565_BLACK;
  } else {
    int needed = d.evolveLevel + pet.careMistakes;
    if (pet.level() >= needed) {
      if (pet.lowestStat() >= 40) { evo = T(S_EVO_READY); evoCol = UI_BAR_OK; }
      else { evo = T(S_EVO_BLOCKED); evoCol = UI_BAR_BAD; }
    } else {
      snprintf(evoBuf, sizeof(evoBuf), T(S_EVO_IN_FMT), needed - pet.level());
      evo = evoBuf;
    }
  }
  gfx->setTextColor(evoCol);
  setCur(centerX(evo, 2), 256);
  printT(evo);

  // (des. 2026: "slip-ups"-linjen og FIGHT-knappen er fjernet herfra)
}

void renderCard() {
  gfx->fillScreen(RGB565_BLACK);
  fillBackdrop(UI_BG_DAY);
  if (cardPage == 0) renderCardProfile();
  else if (cardPage == 1) renderCardStats();
  else if (cardPage == 2) renderCardMedals();
  else renderCardProgress();

  // indicador de 4 paginas + ayuda
  for (int i = 0; i < 4; i++) {
    if (i == cardPage) gfx->fillCircle(194 + UI_DX + i * 26, 374, 5, UI_INK);
    else gfx->drawCircle(194 + UI_DX + i * 26, 374, 4, UI_INK);
  }
  gfx->setTextColor(UI_TRACK);
  setSize(2);
  setCur(centerX(T(S_BACK), 2), 398);
  printT(T(S_BACK));
  flushUI();
}

// ---------- teclado para renombrar ----------

static const char KB_KEYS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ.-";  // 28 + DEL + OK = 30
#define KB_COLS 6
#define KB_X (40 + UI_DX)
#define KB_Y 150
#define KB_W 64
#define KB_H 52

void openKeyboard() {
  kbOpen = true;
  strncpy(nameBuf, pet.nick, sizeof(nameBuf) - 1);
  nameBuf[sizeof(nameBuf) - 1] = 0;
  nameLen = strlen(nameBuf);
}

void renderKeyboard() {
  gfx->fillScreen(RGB565_BLACK);
  fillBackdrop(UI_BG_DAY);
  gfx->setTextColor(UI_INK);
  setSize(2);
  setCur(centerX(T(S_NAME), 2), 56);
  printT(T(S_NAME));
  // buffer actual
  gfx->fillRoundRect(83 + UI_DX, 84, 300, 40, 8, UI_WHITE);
  gfx->drawRoundRect(83 + UI_DX, 84, 300, 40, 8, UI_INK);
  setSize(3);
  setCur(95 + UI_DX, 94);
  printT(nameLen ? nameBuf : "_");

  for (int i = 0; i < 30; i++) {
    int x = KB_X + (i % KB_COLS) * KB_W, y = KB_Y + (i / KB_COLS) * KB_H;
    bool special = (i >= 28);
    gfx->fillRoundRect(x, y, KB_W - 6, KB_H - 6, 6, special ? UI_BAR_WARN : UI_WHITE);
    gfx->drawRoundRect(x, y, KB_W - 6, KB_H - 6, 6, UI_INK);
    gfx->setTextColor(UI_INK);
    setSize(2);
    if (i < 28) {
      setCur(x + KB_W / 2 - 9, y + KB_H / 2 - 10);
      printT(KB_KEYS[i]);
    } else {
      const char *lab = (i == 28) ? "<-" : "OK";
      setCur(x + KB_W / 2 - 15, y + KB_H / 2 - 10);
      printT(lab);
    }
  }
  flushUI();
}

void keyboardTap(int16_t x, int16_t y) {
  // filtra ANTES de dividir: con x/y menores que KB_X/KB_Y la resta da negativo
  // y la division entera trunca hacia cero (no hacia -inf), asi que col/row
  // saldria 0 en vez de negativo y el filtro de abajo no lo detectaria
  if (x < KB_X || y < KB_Y) return;
  int col = (x - KB_X) / KB_W, row = (y - KB_Y) / KB_H;
  if (col >= KB_COLS || row >= 5) return;
  int i = row * KB_COLS + col;
  if (i >= 30) return;
  if (i == 28) {  // borrar
    if (nameLen) nameBuf[--nameLen] = 0;
  } else if (i == 29) {  // OK
    pet.rename(nameBuf);
    kbOpen = false;
  } else if (nameLen < sizeof(nameBuf) - 1) {
    nameBuf[nameLen++] = KB_KEYS[i];
    nameBuf[nameLen] = 0;
  }
}

// ---------- galeria pokedex ----------

#define GAL_X (73 + UI_DX)
#define GAL_Y 84
#define GAL_CELL 80

// dibuja una miniatura centrada en su celda; sil=true la pinta en tinta
void drawThumb(const uint8_t *b, int x, int y, int s, bool sil) {
  uint8_t w = b[0], h = b[1], n = b[2];
  const uint8_t *pal = b + 3;
  const uint8_t *d = pal + n * 2;
  int ox = x + (GAL_CELL - w * s) / 2;
  int oy = y + (GAL_CELL - h * s) / 2;
  for (int r = 0; r < h; r++) {
    const uint8_t *row = d + r * w;
    forRuns(w, [&](int c) { return indexedKey(row[c], sil); },
            [&](int c0, int len, int k) {
              uint16_t col = sil ? INK_K : (uint16_t)(pal[k * 2] | (pal[k * 2 + 1] << 8));
              gfx->fillRect(ox + c0 * s, oy + r * s, len * s, s, col);
            });
  }
}

void renderGallery() {
  if (galleryDetail) {  // vista detalle: se redibuja siempre (animada)
    gfx->fillScreen(RGB565_BLACK);
    fillBackdrop(UI_BG_DAY);
    const DexEntry &d = DEX_TBL[galleryDetail];
    bool reg = pet.isRegistered(galleryDetail);
    char head[32];
    snprintf(head, sizeof(head), "N.%03d %s%s", galleryDetail,
             pet.isShinyRegistered(galleryDetail) ? "*" : "", reg ? dexName(galleryDetail) : "???");
    gfx->setTextColor(reg ? d.accent : UI_INK);
    // auto-encoge nombres largos (no caben a t3), midiendo en vez de contar
    // bytes; 13 caracteres a tamano 3 son los 234 px de antes.
    setSize(3);
    int gts = (textW(head, 3) <= 234) ? 3 : 2;
    setSize(gts);
    setCur(centerX(head, gts), gts == 3 ? 56 : 60);
    printT(head);
    if (galleryPmd.loaded) {
      // animado y a color si esta registrado; silueta estatica si no (estilo "?")
      drawPmdActM(galleryPmd, PMD_IDLE, CX, 300, reg ? millis() : 0, true, !reg, 6);
    } else {
      const uint8_t *t = thumbs.get(galleryDetail);
      if (t) drawThumb(t, CX - GAL_CELL, 135, 4, !reg);
    }
    gfx->setTextColor(UI_INK);
    setSize(2);
    setCur(centerX(T(S_DETAIL_BACK), 2), 408);
    printT(T(S_DETAIL_BACK));
    flushUI();
    return;
  }

  if (!galleryDirty) return;  // la rejilla es estatica
  galleryDirty = false;

  gfx->fillScreen(RGB565_BLACK);
  fillBackdrop(UI_BG_DAY);
  int16_t cap = pet.dexCap();
  int maxP = (cap - 1) / 16;
  if (galleryPage > maxP) galleryPage = maxP;
  char head[24];
  snprintf(head, sizeof(head), "POKEDEX %u/%d", (unsigned)pet.registeredCount(), (int)cap);
  gfx->setTextColor(UI_INK);
  setSize(3);
  setCur(centerX(head, 3), 36);
  printT(head);

  for (int r = 0; r < 4; r++) {
    for (int c = 0; c < 4; c++) {
      int16_t dex = galleryPage * 16 + r * 4 + c + 1;
      if (dex > cap) break;
      int x = GAL_X + c * GAL_CELL, y = GAL_Y + r * GAL_CELL;
      const uint8_t *t = thumbs.get(dex);
      if (t) {
        drawThumb(t, x, y, 2, !pet.isRegistered(dex));
        if (pet.isShinyRegistered(dex)) {
          gfx->setTextColor(UI_BAR_WARN);
          setSize(2);
          setCur(x + 62, y + 4);
          printT("*");
        }
      } else {
        char num[6];
        snprintf(num, sizeof(num), "%d", dex);
        gfx->setTextColor(UI_TRACK);
        setSize(2);
        setCur(x + 24, y + 32);
        printT(num);
      }
    }
  }
  // sideindikator (prikker for 10 sider, tekst for Johto/Hoenn)
  if (maxP < 10) {
    for (int i = 0; i <= maxP; i++) {
      if (i == galleryPage) gfx->fillCircle(170 + UI_DX + i * 14, 436, 4, UI_INK);
      else gfx->drawCircle(170 + UI_DX + i * 14, 436, 3, UI_INK);
    }
  } else {
    char pg[16];
    snprintf(pg, sizeof(pg), "%d / %d", galleryPage + 1, maxP + 1);
    gfx->setTextColor(UI_INK);
    setSize(2);
    setCur(centerX(pg, 2), 426);
    printT(pg);
  }
  flushUI();
}

void galleryTap(int16_t x, int16_t y) {
  if (galleryDetail) {  // volver a la rejilla
    galleryDetail = 0;
    galleryPmd.unload();
    galleryDirty = true;
    return;
  }
  if (y < 72) {  // tocar la cabecera = salir
    galleryOpen = false;
    galleryPmd.unload();
    return;
  }
  // mismo motivo que en el teclado: filtrar antes de dividir
  if (x < GAL_X || y < GAL_Y) return;
  int c = (x - GAL_X) / GAL_CELL, r = (y - GAL_Y) / GAL_CELL;
  if (c > 3 || r > 3) return;
  int16_t dex = galleryPage * 16 + r * 4 + c + 1;
  if (dex > pet.dexCap()) return;
  galleryDetail = dex;
  galleryPmd.load(dex, pet.isShinyRegistered(dex));
}

// `ink` is the colour for a healthy, not-charging battery. The pet screen follows
// the day/night ink; the clock/settings screen always has the light day backdrop
// and passes UI_INK, otherwise the gauge is almost invisible there at night.
void drawBattery(uint16_t ink) {
  int pc = batPercent();
  if (pc < 0) return;  // sin bateria conectada
  int w = 24, h = 11, nub = 3, y = 12;
  bool charging = batCharging();
  uint16_t col = charging ? UI_BAR_OK
                 : (pc >= 40) ? ink
                 : (pc >= 15) ? UI_BAR_WARN
                              : UI_BAR_BAD;
  uint8_t shown = (uint8_t)(pc > 100 ? 100 : pc);
  char label[8];
  snprintf(label, sizeof(label), "%u%%", shown);
  setSize(2);
  int tw = textW(label, 2);
  const int gap = 4, iconW = w + nub;
  int x = CX - (iconW + gap + tw) / 2;
  gfx->drawRoundRect(x, y, w, h, 2, col);
  gfx->fillRect(x + w, y + 3, nub, 5, col);  // borne
  if (charging) {
    // rayo de carga (zigzag) en vez de la barra de nivel; el porcentaje sigue al lado
    uint16_t bolt = C565(0xff, 0xd9, 0x4a);
    int bx = x + w / 2;
    gfx->fillTriangle(bx + 3, y + 1, bx - 4, y + 6, bx + 1, y + 6, bolt);
    gfx->fillTriangle(bx - 1, y + 5, bx + 4, y + 5, bx - 3, y + 10, bolt);
  } else {
    int fw = (w - 4) * pc / 100;
    if (fw > 0) gfx->fillRect(x + 2, y + 2, fw, h - 4, col);
  }
  // cifra al lado del icono (tamano 2, como la racha): se lee de un vistazo
  gfx->setTextColor(col);
  setCur(x + iconW + gap, y - 2);  // texto 16 px, icono 11: centros alineados
  printT(label);
}

void drawHeader(const char *name, uint16_t nameColor, const char *msg) {
  drawBattery(inkColor());
  drawWeatherIcon(CX - 64, 10, inkColor());
  gfx->setTextColor(nameColor);
  setSize(3);
  setCur(centerX(name, 3), 52);
  printT(name);
  gfx->setTextColor(inkColor());
  setSize(2);
  setCur(centerX(msg, 2), 90);
  printT(msg);
}

// animacion de la ceremonia (10s): despedida = reverencia con corazones y se
// aleja caminando; escapada = se asusta y sale corriendo. Sustituye al idle.
void drawCeremony() {
  if (!pmd.loaded) { drawPet(); return; }  // respaldo si no hay sprite PMD
  uint32_t now = millis();
  float t = pet.ceremonyT();               // 0..1 a lo largo de los 10s
  bool panic = (pet.ceremony == CER_RUNAWAY);
  int x = CX, y = PET_GROUND;
  uint8_t act = PMD_IDLE;

  if (panic) {
    // final triste: penumbra azulada + lluvia
    for (int i = 0; i < 46; i++) {
      int rx = (i * 47 + now / 3) % LCD_WIDTH;
      int ry = (i * 91 + now / 2) % (LCD_HEIGHT + 4);
      gfx->drawLine(rx, ry, rx - 3, ry + 12, C565(0x6a, 0x84, 0xb0));
    }
    bool fade = false;
    if (t < 0.30f) {                       // cabizbajo, temblando
      act = pmd.has(PMD_HURT) ? PMD_HURT : PMD_IDLE;
      x = CX + (int)(4 * sinf(now * 0.04f));
    } else {                               // se aleja despacio y se desvanece
      act = pmd.has(PMD_WALKL) ? PMD_WALKL : PMD_IDLE;
      x = CX - (int)(((t - 0.30f) / 0.70f) * (CX + 120));
      fade = (t > 0.6f) && ((now / 160) % 2 == 0);  // parpadea hacia la silueta
    }
    drawPmdAct(act, x, y, now, true, fade, 5);  // fade=silueta: se difumina al irse
    // lagrima cayendo del bicho
    if (t < 0.55f) {
      int ty = y - 150 + (int)((now / 6) % 40);
      gfx->fillRect(x + 6, ty, 3, 6, C565(0x9a, 0xc4, 0xe8));
    }
    return;
  }

  // despedida epica: halo dorado pulsante + chispas y corazones que ascienden
  int gcy = PET_GROUND - 96;
  for (int k = 0; k < 4; k++) {
    int r = 60 + k * 34 + (int)(10 * sinf(now * 0.02f));
    gfx->drawCircle(CX, gcy, r, C565(0xff, 0xdf, 0x8a));
  }
  for (int i = 0; i < 16; i++) {
    int px = (i * 71 + 28) % LCD_WIDTH;
    int py = 410 - (int)((now / 8 + i * 70) % 360);   // suben y reaparecen abajo
    if (py < 30) continue;
    if (i % 4 == 0) drawMap(SPR_HEART, 32, px - 8, py - 8, 1, false);  // corazoncito
    else gfx->fillRect(px, py, 4, 4, (i % 2) ? C565(0xff, 0xe7, 0x9f) : C565(0xff, 0x9a, 0xc0));
  }

  if (t < 0.45f) {                         // reverencia / pose de despedida
    act = pmd.has(PMD_POSE) ? PMD_POSE : (pmd.has(PMD_NOD) ? PMD_NOD : PMD_IDLE);
  } else {                                 // se aleja por la derecha
    act = pmd.has(PMD_WALKR) ? PMD_WALKR : PMD_IDLE;
    x = CX + (int)(((t - 0.45f) / 0.55f) * (CX + 140));
  }
  drawPmdAct(act, x, y, now, true, false, 5);
  if (pet.showHeart())                     // corazon grande siguiendo al bicho
    drawMap(SPR_HEART, 32, x + 50, y - 190, 2, false);
}

// Yellow: the new move on top, the four current moves, and SKIP to keep them.
void drawLearnDialog() {
  gfx->fillScreen(C565(0x1a, 0x1c, 0x28));
  gfx->fillRoundRect(MV_DLG_X, MV_DLG_Y, MV_DLG_W, MV_DLG_H, 16, UI_WHITE);
  gfx->drawRoundRect(MV_DLG_X, MV_DLG_Y, MV_DLG_W, MV_DLG_H, 16, UI_INK);
  const MoveDef &nv = moveDef(pet.offeredMove());
  char title[24];
  snprintf(title, sizeof(title), "LEARN %s", nv.name);
  gfx->setTextColor(UI_INK);
  setSize(2);
  setCur(centerX(title, 2), MV_DLG_Y + 16);
  printT(title);
  setSize(1);
  setCur(centerX("forget one", 1), MV_DLG_Y + 40);
  printT("forget one");
  for (int i = 0; i < 4; i++) {
    int y0 = MV_BTN0_Y + i * MV_BTN_STEP;
    gfx->fillRoundRect(MV_BTN_X, y0, MV_BTN_W, MV_BTN_H, 12, UI_TRACK);
    gfx->drawRoundRect(MV_BTN_X, y0, MV_BTN_W, MV_BTN_H, 12, UI_INK);
    const char *nm = moveDef(pet.party[pet.active].moves[i]).name;
    gfx->setTextColor(UI_INK);
    setSize(2);
    setCur(centerX(nm, 2), y0 + 14);
    printT(nm);
  }
  gfx->fillRoundRect(MV_BTN_X, MV_SKIP_Y, MV_BTN_W, MV_BTN_H, 12, UI_BAR_BAD);
  gfx->drawRoundRect(MV_BTN_X, MV_SKIP_Y, MV_BTN_W, MV_BTN_H, 12, UI_INK);
  gfx->setTextColor(UI_WHITE);
  setSize(2);
  setCur(centerX("SKIP", 2), MV_SKIP_Y + 14);
  printT("SKIP");
}

// dialogo de decision (2 botones apilados): evolucionar/mantener o despedirse/quedaros
void drawChoiceDialog() {
  const char *q, *o1, *o2;
  uint16_t c1, c2, t1, t2;
  if (choiceKind == 1) {  // evolucion
    q = T(S_EVO_Q); o1 = T(S_EVO_TAP); o2 = T(S_EVO_KEEP);
    c1 = UI_BAR_BAD; t1 = UI_WHITE; c2 = UI_TRACK; t2 = UI_INK;
  } else {                // despedida
    q = T(S_FAR_Q); o1 = T(S_FAR_GO); o2 = T(S_FAR_STAY);
    c1 = UI_BAR_WARN; t1 = UI_INK; c2 = UI_BAR_OK; t2 = UI_WHITE;
  }
  gfx->fillRoundRect(73 + UI_DX, 156, 320, 188, 16, UI_WHITE);
  gfx->drawRoundRect(73 + UI_DX, 156, 320, 188, 16, UI_INK);
  gfx->setTextColor(UI_INK);
  setSize(2);
  setCur(centerX(q, 2), 176);
  printT(q);
  gfx->fillRoundRect(93 + UI_DX, 206, 280, 52, 12, c1);     // boton accion
  gfx->setTextColor(t1);
  setCur(centerX(o1, 2), 224);
  printT(o1);
  gfx->fillRoundRect(93 + UI_DX, 268, 280, 52, 12, c2);     // boton mantener/quedaros
  gfx->setTextColor(t2);
  setCur(centerX(o2, 2), 286);
  printT(o2);
}

// boton-CTA rojo y grande para evolucionar (pulsa para llamar la atencion)
void drawEvolveButton() {
  uint32_t now = millis();
  int p = (int)(5 * sinf(now * 0.006f));  // late: -5..5
  int x = EVO_BTN_X - p, y = EVO_BTN_Y - p, w = EVO_BTN_W + 2 * p, h = EVO_BTN_H + 2 * p;
  gfx->fillRoundRect(x, y, w, h, 18, UI_BAR_BAD);
  gfx->drawRoundRect(x, y, w, h, 18, UI_WHITE);
  gfx->drawRoundRect(x + 2, y + 2, w - 4, h - 4, 16, UI_WHITE);
  gfx->setTextColor(UI_WHITE);
  setSize(3);
  const char *t = T(S_EVO_TAP);
  setCur(centerX(t, 3), y + h / 2 - 11);
  printT(t);
}

// boton-CTA dorado de despedida: "<nombre> quiere decirte algo..."
void drawFarewellButton() {
  uint32_t now = millis();
  int p = (int)(4 * sinf(now * 0.005f));
  int x = FAR_BTN_X - p, y = FAR_BTN_Y - p, w = FAR_BTN_W + 2 * p, h = FAR_BTN_H + 2 * p;
  gfx->fillRoundRect(x, y, w, h, 16, UI_BAR_WARN);
  gfx->drawRoundRect(x, y, w, h, 16, UI_INK);
  char buf[52];
  const char *nm = pet.nick[0] ? pet.nick : dexName(pet.speciesId);
  snprintf(buf, sizeof(buf), T(S_FAREWELL_BTN), nm);
  gfx->setTextColor(UI_INK);
  setSize(2);
  setCur(centerX(buf, 2), y + h / 2 - 8);
  printT(buf);
}

// boton-CTA sombrio de escapada por abandono: "<nombre> se siente abandonado..."
// (final triste: azul-gris oscuro, latido lento y apagado)
void drawRunawayButton() {
  uint32_t now = millis();
  int p = (int)(3 * sinf(now * 0.003f));
  int x = FAR_BTN_X - p, y = FAR_BTN_Y - p, w = FAR_BTN_W + 2 * p, h = FAR_BTN_H + 2 * p;
  gfx->fillRoundRect(x, y, w, h, 16, C565(0x3a, 0x44, 0x5a));
  gfx->drawRoundRect(x, y, w, h, 16, C565(0x70, 0x80, 0x98));
  char buf[52];
  const char *nm = pet.nick[0] ? pet.nick : dexName(pet.speciesId);
  snprintf(buf, sizeof(buf), T(S_RUNAWAY_BTN), nm);
  gfx->setTextColor(C565(0xc8, 0xd2, 0xe0));
  setSize(2);
  setCur(centerX(buf, 2), y + h / 2 - 8);
  printT(buf);
}

// animacion epica de evolucion: halo radial + rayos giratorios + parpadeo del
// sprite acelerando + chispas que salen disparadas + fogonazo final
void drawEvolveFX(uint32_t now) {
  float t = pet.evolveT();          // 0..1
  int cx = CX, cy = PET_GROUND - 96;

  // halo radial que crece y pulsa
  int halo = 36 + (int)(t * 150) + (int)(8 * sinf(now * 0.02f));
  for (int k = 0; k < 4; k++) {
    int r = halo - k * 7;
    if (r > 0) gfx->drawCircle(cx, cy, r, UI_WHITE);
  }
  // rayos giratorios desde el centro del bicho
  float base = now * 0.004f;
  for (int i = 0; i < 12; i++) {
    float a = base + i * (float)(PI / 6);
    int len = 90 + (int)(70 * (0.5f + 0.5f * sinf(now * 0.012f + i)));
    gfx->drawLine(cx, cy, cx + (int)(cosf(a) * len), cy + (int)(sinf(a) * len), UI_WHITE);
  }
  // parpadeo entre la forma ANTERIOR y la NUEVA (siluetas), acelerando; al
  // final (t>0.9) se queda fija en la nueva para el fogonazo de revelado
  int period = 60 + (int)(220 * (1.0f - t));
  bool showOld = t < 0.9f && evoPmd.loaded && ((now / period) % 2) == 0;
  if (showOld) drawPmdActM(evoPmd, PMD_IDLE, cx, PET_GROUND, 0, true, true, 5);
  else drawPmdAct(PMD_IDLE, cx, PET_GROUND, 0, true, true, 5);
  // chispas que salen disparadas
  for (int i = 0; i < 10; i++) {
    float a = i * (float)(PI / 5) + t * 4.0f;
    int d = (int)((now / 14 + i * 33) % 200);
    int sx = cx + (int)(cosf(a) * d), sy = cy + (int)(sinf(a) * d);
    gfx->fillRect(sx - 2, sy - 2, 5, 5, (i & 1) ? C565(0xff, 0xe0, 0x70) : UI_WHITE);
  }
  // fogonazo final antes de revelar la forma nueva
  if (t > 0.9f) gfx->fillCircle(cx, cy, (int)(300 * (t - 0.9f) / 0.1f), UI_WHITE);
}

void drawPet() {
  if (pmd.loaded) {
    drawPetPMD();
    return;
  }
  if (mon.loaded) {
    drawPetSD();
    return;
  }
  int fi = flashIdxForDex(pet.speciesId);
  if (fi < 0) {
    // sin SD y sin sprite de flash: aviso claro de que faltan sprites
    gfx->setTextColor(inkColor());
    setSize(6);
    setCur(CX - 18, PET_CY - 80);
    printT("?");
    setSize(2);
    const char *l1 = T(S_NO_SPRITES);
    setCur(centerX(l1, 2), PET_CY - 4);
    printT(l1);
    const char *l2 = T(S_LOAD_SPRITES);
    setCur(centerX(l2, 2), PET_CY + 20);
    printT(l2);
    return;
  }
  const Species &sp = SPECIES[fi];
  int s = sp.scale;
  int x = CX - 16 * s;
  int y = PET_CY - 16 * s;

  // animacion de evolucion: alterna la silueta de la forma anterior y la nueva
  if (pet.evolving()) {
    bool flash = (millis() / 300) % 2;
    int16_t showDex = (flash && pet.prevSpeciesId >= 0) ? pet.prevSpeciesId : pet.speciesId;
    int sfi = flashIdxForDex(showDex);
    if (sfi >= 0) {
      const Species &show = SPECIES[sfi];
      drawMap(show.sprite, SPRITE_H, CX - 16 * show.scale, PET_CY - 16 * show.scale, show.scale, flash);
    }
    return;
  }

  PetMood m = pet.mood();
  if (m == MOOD_HAPPY && (millis() / 500) % 2) y -= 6;  // saltito

  drawMap(sp.sprite, SPRITE_H, x, y, s, false);

  // expresiones superpuestas usando las anclas de la especie
  bool blink = (millis() % 3500 < 300);
  if (m == MOOD_SLEEPING || blink) {
    overlayEye(sp, x, y, s, sp.eyeColL);
    overlayEye(sp, x, y, s, sp.eyeColR);
  }
  if (m == MOOD_EATING) overlayMouth(sp, x, y, s, true);
  else if (m == MOOD_SAD) overlayMouth(sp, x, y, s, false);

  if (pet.showHeart()) drawMap(SPR_HEART, 32, x + 20 * s, y - 2 * s, 2, false);
}

// ---------- escena de bano ----------

void startBath() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony || bathUntil) return;
  bathUntil = millis() + 3000;
  bathPending = true;
  int cx = (int)beh.x;
  for (auto &b : bubbles) {
    b.x = cx - 70 + random(140);
    b.y = PET_GROUND - random(150);
    b.r = 8 + random(16);
    b.ph = random(64);
  }
}

void drawBath() {
  uint32_t now = millis();
  if (!timeLeft(bathUntil)) {
    bathUntil = 0;
    if (bathPending) {
      bathPending = false;
      pet.clean();
      // pose de alegria al quedar limpio
      if (pmd.has(PMD_POSE)) {
        beh.mode = 2;
        beh.act = PMD_POSE;
        beh.t0 = now;
        beh.until = now + pmdActTotalMs(pmd.acts[PMD_POSE]) * 2;
      }
    }
    return;
  }
  uint32_t left = bathUntil - now;
  if (left > 800) {
    // espuma: pompas meciendose y subiendo poco a poco
    float t = now / 220.0f;
    for (auto &b : bubbles) {
      int bx = b.x + (int)(sinf(t + b.ph) * 6);
      int by = b.y - (int)((3000 - left) / 90);
      gfx->fillCircle(bx, by, b.r, UI_WHITE);
      gfx->drawCircle(bx, by, b.r, 0x7E3D);
      gfx->fillCircle(bx - b.r / 3, by - b.r / 3, b.r / 4, UI_BG_DAY);
    }
  } else {
    // las pompas revientan: destellos
    for (int i = 0; i < 8; i++) {
      auto &b = bubbles[i];
      int sx = b.x + (i % 3) * 6 - 6, sy = b.y - 18;
      uint16_t col = (i % 2) ? UI_BAR_WARN : UI_WHITE;
      gfx->fillRect(sx - 6, sy - 1, 13, 3, col);
      gfx->fillRect(sx - 1, sy - 6, 3, 13, col);
    }
  }
}

// ---------- mascota PMD: comportamiento ----------

uint32_t pmdActTotalMs(const PmdAct &a) {
  uint32_t t = 0;
  for (uint8_t i = 0; i < a.frames; i++) t += a.ms[i];
  return t ? t : 100;
}

uint8_t pmdFrameAt(const PmdAct &a, uint32_t t, bool loop) {
  uint32_t total = pmdActTotalMs(a);
  if (!loop && t >= total) return a.frames - 1;
  t %= total;
  uint8_t i = 0;
  // guarda: nunca mas vueltas que frames, por si un .bin corrupto trae ms[]=0
  // pese al saneo de la carga (defensa en profundidad)
  for (uint8_t guard = 0; guard < a.frames && t >= a.ms[i]; guard++) {
    t -= a.ms[i];
    i = (i + 1) % a.frames;
  }
  return i;
}

// dibuja una accion anclada por la base (centro-x, suelo) y devuelve su escala
// dibuja una accion de un PmdMon concreto (m); drawPmdAct usa el global pmd
void drawPmdActM(PmdMon &m, uint8_t actId, int cx, int groundY, uint32_t t, bool loop, bool sil, uint8_t maxS) {
  const PmdAct &a = m.acts[actId];
  if (!a.frames) return;
  uint8_t sBase = m.acts[PMD_IDLE].h ? 170 / m.acts[PMD_IDLE].h : 5;
  if (sBase < 2) sBase = 2;
  if (sBase > maxS) sBase = maxS;
  uint8_t s = sBase;
  while (s > 2 && a.h * s > 250) s--;  // acciones con frame grande (ataque)
  uint8_t fi = pmdFrameAt(a, t, loop);
  const uint8_t *fr = a.data + (uint32_t)fi * a.w * a.h;
  // anclar por los pies (a.base), no por el alto del lienzo: asi las acciones
  // con padding distinto (Hurt, Eat...) quedan todas a la misma altura de suelo
  int x0 = cx - a.w * s / 2, y0 = groundY - (a.base ? a.base : a.h) * s;
  for (int r = 0; r < a.h; r++) {
    const uint8_t *row = fr + r * a.w;
    forRuns(a.w, [&](int c) { return indexedKey(row[c], sil); },
            [&](int c0, int len, int k) { gfx->fillRect(x0 + c0 * s, y0 + r * s, len * s, s, sil ? INK_K : m.pal[k]); });
  }
}
void drawPmdAct(uint8_t actId, int cx, int groundY, uint32_t t, bool loop, bool sil, uint8_t maxS) {
  drawPmdActM(pmd, actId, cx, groundY, t, loop, sil, maxS);
}

// elige el siguiente capricho del bicho cuando esta contento
void behNext() {
  uint32_t now = millis();
  beh.t0 = now;
  int r = random(100);
  if (r < 35 && (pmd.has(PMD_WALKL) || pmd.has(PMD_WALKR))) {
    beh.mode = 1;  // paseo
    beh.targetX = 150 + UI_DX + random(176);
    beh.until = now + 15000;
  } else if (r < 60) {
    // gesto aleatorio entre los disponibles
    // (Hop fuera: salta demasiado alto; Sit fuera: mira hacia atras)
    static const uint8_t flair[] = { PMD_POSE, PMD_NOD, PMD_BREATH };
    uint8_t pick[3], n = 0;
    for (uint8_t f : flair)
      if (pmd.has(f)) pick[n++] = f;
    if (n) {
      beh.mode = 2;
      beh.act = pick[random(n)];
      beh.until = now + pmdActTotalMs(pmd.acts[beh.act]);
      return;
    }
    beh.mode = 0;
    beh.until = now + 2000 + random(3000);
  } else {
    beh.mode = 0;  // mirar al frente
    beh.until = now + 2000 + random(3000);
  }
}

void drawPetPMD() {
  uint32_t now = millis();

  if (pet.evolving()) {
    drawEvolveFX(now);
    return;
  }
  if (evoPmd.loaded) evoPmd.unload();  // termino la evolucion: libera la forma anterior

  PetMood m = pet.mood();
  uint8_t act;
  bool loop = true;
  if (m == MOOD_SLEEPING && pmd.has(PMD_SLEEP)) {
    act = PMD_SLEEP;
    beh.mode = 0;
  } else if (m == MOOD_EATING && pmd.has(PMD_EAT)) {
    act = PMD_EAT;
    beh.t0 = 0;
  } else if (m == MOOD_SAD && pmd.has(PMD_HURT)) {
    act = PMD_HURT;
  } else {
    // contento: el planificador decide (idle / paseo / gesto)
    if (now > beh.until) behNext();
    if (beh.mode != 1) walkLast = 0;  // al volver a caminar no se cuenta el tiempo parado
    if (beh.mode == 1) {
      float d = beh.targetX - beh.x;
      if (fabsf(d) < 4) {
        behNext();
        act = PMD_IDLE;
      } else {
        // 30 px/s de diseno (3 px por frame a 10 fps), midiendo el tiempo real: con menos frames
        // por segundo camina igual de rapido
        uint32_t dt = walkLast ? now - walkLast : 100;
        uint32_t cap = frameIntervalMs(powerCtx(now)) + 100;  // un hueco mayor (otra pantalla de por medio) no es un paso largo
        if (dt > cap) dt = cap;
        walkLast = now;
        float step = 30.0f * dt / 1000.0f;
        if (step > fabsf(d)) step = fabsf(d);  // un frame lento no sobrepasa el destino
        beh.x += d > 0 ? step : -step;
        act = (d > 0) ? PMD_WALKR : PMD_WALKL;
      }
    } else {
      act = (beh.mode == 2) ? beh.act : PMD_IDLE;
      loop = false;
    }
    if (!pmd.has(act)) act = PMD_IDLE;
  }

  drawPmdAct(act, (int)beh.x, PET_GROUND, now - beh.t0, loop || act == PMD_IDLE, false, 5);

  if (pet.showHeart()) drawMap(SPR_HEART, 32, (int)beh.x + 50, PET_GROUND - 190, 2, false);
}

// sprite animado desde la SD: zoom entero por pixel, frames a su ritmo
void drawPetSD() {
  int s = mon.scale;
  int w = mon.w * s, h = mon.h * s;
  int x = CX - w / 2;
  int y = PET_CY - h / 2;

  bool sil = false;
  if (pet.evolving()) {
    sil = (millis() / 300) % 2;
  } else if (pet.mood() == MOOD_HAPPY && (millis() / 500) % 2) {
    y -= 6;  // saltito
  }

  uint16_t fm = mon.frameMs ? mon.frameMs : 100;
  uint16_t fi = pet.sleeping ? 0 : (millis() / fm) % mon.frames;
  const uint8_t *fr = mon.data + (uint32_t)fi * mon.w * mon.h;
  for (int r = 0; r < mon.h; r++) {
    const uint8_t *row = fr + r * mon.w;
    forRuns(mon.w, [&](int c) { return indexedKey(row[c], sil); },
            [&](int c0, int len, int k) { gfx->fillRect(x + c0 * s, y + r * s, len * s, s, sil ? INK_K : mon.pal[k]); });
  }

  // emotes en vez de expresiones (los sprites importados no tienen anclas)
  if (pet.showHeart()) drawMap(SPR_HEART, 32, x + w - 30, y - 50, 2, false);
}

// ojo cerrado: borra el ojo 3x4 y dibuja el parpado
void overlayEye(const Species &sp, int x, int y, int s, int col) {
  gfx->fillRect(x + col * s, y + sp.eyeRow * s, 3 * s, 4 * s, sp.bodyColor);
  gfx->fillRect(x + col * s, y + (sp.eyeRow + 2) * s, 3 * s, s, INK_K);
}

// borra la sonrisa base y pinta boca abierta (comer) o ceno (triste)
void overlayMouth(const Species &sp, int x, int y, int s, bool open) {
  int mc = sp.mouthCol, mr = sp.mouthRow;
  gfx->fillRect(x + (mc - 3) * s, y + mr * s, 7 * s, 2 * s, sp.bodyColor);
  if (open) {
    gfx->fillRect(x + (mc - 2) * s, y + mr * s, 5 * s, 2 * s, INK_K);
  } else {
    gfx->fillRect(x + (mc - 2) * s, y + mr * s, 5 * s, s, INK_K);
    gfx->fillRect(x + (mc - 3) * s, y + (mr + 1) * s, s, s, INK_K);
    gfx->fillRect(x + (mc + 3) * s, y + (mr + 1) * s, s, s, INK_K);
  }
}

void drawPoops() {
  for (int i = 0; i < pet.poops; i++) {
    drawMap(SPR_POOP, 32, 36 + i * 46, 244, 2, false);
  }
}

static const char *brightWord(uint8_t d) {
  return d == 1 ? "MID" : d >= 2 ? "LOW" : "HIGH";
}
static const char *offWord(uint8_t c) {
  return c == 1 ? "1 MIN" : c == 2 ? "3 MIN" : c == 3 ? "10 MIN" : "5 MIN";
}

// 0 PARTY, 1 ITEMS, 2 POWER, 3 GB PLAY, 4 CLOCK, 5 RESET, 6 CLOSE
static int settingsRowY(int which) {
#if !HAS_SD
  if (which == 3) return -1;
#endif
  if (pet.isEgg() && !pet.isMysteryEgg() && which == 0) return -1;  // Mystery Egg: PARTY må kunne byttes
  int y = 82;
  int step = 48;
  int shown = 0;
  for (int i = 0; i < which; i++) {
    if (pet.isEgg() && !pet.isMysteryEgg() && i == 0) continue;
#if !HAS_SD
    if (i == 3) continue;
#endif
    shown++;
  }
  return y + shown * step;
}

static void drawSetRow(int y, uint16_t fill, const char *label, uint16_t fg) {
  gfx->fillRoundRect(SET_ROW_X, y, SET_ROW_W, SET_ROW_H, 12, fill);
  gfx->drawRoundRect(SET_ROW_X, y, SET_ROW_W, SET_ROW_H, 12, UI_INK);
  gfx->setTextColor(fg);
  setSize(2);
  setCur(SET_ROW_X + (SET_ROW_W - textW(label, 2)) / 2, y + 16);
  printT(label);
}

static void saveBrightPrefs() {
  Preferences p;
  p.begin("tamapoke", false);
  p.putUChar("bri", userDim);
  p.putUChar("sbri", standbyDim);
  p.putUChar("soff", offChoice);
  p.end();
}

void renderSettings() {
  gfx->fillScreen(RGB565_BLACK);
  fillBackdrop(UI_BG_DAY);
  gfx->setTextColor(UI_INK);
  setSize(2);
  setCur(centerX("SETTINGS", 2), 48);
  printT("SETTINGS");
  char line[24];
  int y;
  y = settingsRowY(0);
  if (y >= 0) drawSetRow(y, UI_WHITE, "PARTY", UI_INK);
  snprintf(line, sizeof(line), "ITEMS (%u)", pet.itemCount());
  drawSetRow(settingsRowY(1), UI_WHITE, line, UI_INK);
  drawSetRow(settingsRowY(2), UI_WHITE, "POWER", UI_INK);
#if HAS_SD
  drawSetRow(settingsRowY(3), UI_WHITE, "GB PLAY", UI_INK);
#endif
  {
    time_t t = (time_t)rtcEpoch();
    struct tm lt;
    localtime_r(&t, &lt);
    snprintf(line, sizeof(line), "CLOCK %02d:%02d", lt.tm_hour, lt.tm_min);
    drawSetRow(settingsRowY(4), UI_WHITE, line, UI_INK);
  }
  drawSetRow(settingsRowY(5), UI_BAR_WARN, "RESET", UI_INK);
  drawSetRow(settingsRowY(6), UI_WHITE, "CLOSE", UI_INK);
  flushUI();
}

static bool inSetRow(int16_t x, int16_t y, int rowY) {
  return rowY >= 0 && x >= SET_ROW_X && x < SET_ROW_X + SET_ROW_W
      && y >= rowY && y < rowY + SET_ROW_H;
}

void settingsTap(int16_t x, int16_t y) {
  if (inSetRow(x, y, settingsRowY(0))) {
    settingsOpen = false;
    partyOpen = true;
    partyOnBox = false;
    sfxPlay(SFX_TAP);
    return;
  }
  if (inSetRow(x, y, settingsRowY(1))) {
    settingsOpen = false;
    bagOpen = true;
    bagFromSettings = true;
    sfxPlay(SFX_TAP);
    return;
  }
  if (inSetRow(x, y, settingsRowY(2))) {
    settingsOpen = false;
    powerOpen = true;
    sfxPlay(SFX_TAP);
    return;
  }
#if HAS_SD
  if (inSetRow(x, y, settingsRowY(3))) {
    gbStart();
    sfxPlay(SFX_TAP);
    return;
  }
#endif
  if (inSetRow(x, y, settingsRowY(4))) {
    settingsOpen = false;
    openClock();
    clockFromSettings = true;  // OK/Avbryt/dra ned går tilbake hit
    sfxPlay(SFX_TAP);
    return;
  }
  if (inSetRow(x, y, settingsRowY(5))) {
    settingsOpen = false;
    confirmKind = 2;
    confirmUntil = millis() + 10000;
    sfxPlay(SFX_TAP);
    return;
  }
  if (inSetRow(x, y, settingsRowY(6))) {
    settingsOpen = false;
    sfxPlay(SFX_TAP);
  }
}

void renderPower() {
  gfx->fillScreen(RGB565_BLACK);
  fillBackdrop(UI_BG_DAY);
  gfx->setTextColor(UI_INK);
  setSize(2);
  setCur(centerX("POWER SETTINGS", 2), 64);
  printT("POWER SETTINGS");
  char line[24];
  snprintf(line, sizeof(line), "BRIGHT %s", brightWord(userDim));
  drawSetRow(118, UI_WHITE, line, UI_INK);
  snprintf(line, sizeof(line), "DIM %s", brightWord(standbyDim));
  drawSetRow(176, UI_WHITE, line, UI_INK);
  snprintf(line, sizeof(line), "OFF %s", offWord(offChoice));
  drawSetRow(234, UI_WHITE, line, UI_INK);
  drawSetRow(304, UI_WHITE, "BACK", UI_INK);
  flushUI();
}

void powerTap(int16_t x, int16_t y) {
  if (inSetRow(x, y, 118)) {
    userDim = (userDim + 1) % BRIGHT_LEVELS;
    saveBrightPrefs();
    sfxPlay(SFX_TAP);
    return;
  }
  if (inSetRow(x, y, 176)) {
    standbyDim = (standbyDim + 1) % BRIGHT_LEVELS;
    saveBrightPrefs();
    sfxPlay(SFX_TAP);
    return;
  }
  if (inSetRow(x, y, 234)) {
    offChoice = (offChoice + 1) % 4;
    saveBrightPrefs();
    sfxPlay(SFX_TAP);
    return;
  }
  if (inSetRow(x, y, 304)) {
    powerOpen = false;
    settingsOpen = true;
    sfxPlay(SFX_TAP);
  }
}

static void monLine(const Mon &m, char *buf, size_t n) {
  if (m.speciesId >= 1) {
    const char *nm = m.nick[0] ? m.nick : dexName(m.speciesId);
    snprintf(buf, n, "%s", nm);
  } else if (monIsMysteryEgg(m)) {
    char tl[12];
    eggTimeText(m.xp, tl, sizeof(tl));
    snprintf(buf, n, "EGG (%s)", tl);
  } else if (m.speciesId < 0 && m.speciesId != MON_EMPTY) {
    snprintf(buf, n, "EGG");
  } else {
    snprintf(buf, n, "-");
  }
}

void renderParty() {
  gfx->fillScreen(RGB565_BLACK);
  fillBackdrop(UI_BG_DAY);
  gfx->setTextColor(UI_INK);
  setSize(2);
  setCur(centerX(partyOnBox ? "BOX" : "PARTY", 2), 48);
  printT(partyOnBox ? "BOX" : "PARTY");
  uint16_t base = partyOnBox ? (uint16_t)boxPage * 6 : 0;
  for (int i = 0; i < 6; i++) {
    int y = 84 + i * 44;
    bool on = false;
    char buf[20];
    if (!partyOnBox) {
      monLine(pet.party[i], buf, sizeof(buf));
      on = (uint8_t)i == pet.active && pet.party[i].speciesId != MON_EMPTY;
    } else {
      uint16_t idx = base + i;
      if (idx < BOX_SLOTS) monLine(pet.boxMons[idx], buf, sizeof(buf));
      else snprintf(buf, sizeof(buf), "-");
    }
    gfx->fillRoundRect(78, y, 310, 38, 8, on ? UI_BAR_OK : UI_WHITE);
    gfx->drawRoundRect(78, y, 310, 38, 8, UI_INK);
    gfx->setTextColor(on ? UI_BG_DAY : UI_INK);
    setCur(96, y + 11);
    printT(buf);
  }
  gfx->fillRoundRect(70, 360, 100, 40, 8, UI_WHITE);
  gfx->drawRoundRect(70, 360, 100, 40, 8, UI_INK);
  gfx->setTextColor(UI_INK);
  setCur(70 + (100 - textW(partyOnBox ? "TEAM" : "BOX", 2)) / 2, 372);
  printT(partyOnBox ? "TEAM" : "BOX");
  gfx->fillRoundRect(183, 360, 100, 40, 8, UI_WHITE);
  gfx->drawRoundRect(183, 360, 100, 40, 8, UI_INK);
  const char *mid = partyOnBox ? "PAGE" : "STORE";
  setCur(183 + (100 - textW(mid, 2)) / 2, 372);
  printT(mid);
  gfx->fillRoundRect(296, 360, 100, 40, 8, UI_BAR_BAD);
  gfx->drawRoundRect(296, 360, 100, 40, 8, UI_INK);
  gfx->setTextColor(UI_BG_DAY);
  setCur(296 + (100 - textW("CLOSE", 2)) / 2, 372);
  printT("CLOSE");
  flushUI();
}

void partyTap(int16_t x, int16_t y) {
  if (y >= 360 && y < 400) {
    if (x >= 70 && x < 170) {
      partyOnBox = !partyOnBox;
      sfxPlay(SFX_TAP);
      return;
    }
    if (x >= 183 && x < 283) {
      if (partyOnBox) boxPage = (boxPage + 1) % 26;
      else pet.depositActive();
      sfxPlay(SFX_TAP);
      return;
    }
    if (x >= 296 && x < 396) {
      partyOpen = false;
      sfxPlay(SFX_TAP);
    }
    return;
  }
  if (y < 84) return;
  int row = (y - 84) / 44;
  if (row < 0 || row > 5) return;
  if (!partyOnBox) {
    pet.setActive((uint8_t)row);
  } else {
    pet.withdrawBox((uint16_t)boxPage * 6 + row);
  }
  sfxPlay(SFX_TAP);
}

// Extra PMD only when the species is not already the home sprite and there is
// no gallery thumb in RAM. Loaded once per species, freed when the fight ends.
static PmdMon btlExtra[2];
static int16_t btlExtraFor[2] = { -2, -2 };

static void releaseBattleSprites() {
  for (int i = 0; i < 2; i++) {
    if (btlExtraFor[i] == -2) continue;
    btlExtra[i].unload();
    btlExtraFor[i] = -2;
  }
}

static void drawThumbFit(const uint8_t *b, int cx, int foot, int maxW, int maxH) {
  uint8_t w = b[0], h = b[1], n = b[2];
  if (!w || !h || n == 0 || n > 256) return;
  int s = 4;
  while (s > 1 && (w * s > maxW || h * s > maxH)) s--;
  const uint8_t *palb = b + 3;
  const uint8_t *d = palb + (int)n * 2;
  uint16_t pal[256];
  for (uint8_t i = 0; i < n; i++) pal[i] = (uint16_t)(palb[i * 2] | (palb[i * 2 + 1] << 8));
  // anker ved foettene (laveste rad med innhold), ikke bunnen av ruten: ellers
  // svever spriten med tomrommet under seg ganger skaleringen
  int base = h;
  while (base > 1) {
    const uint8_t *row = d + (base - 1) * w;
    bool any = false;
    for (int c = 0; c < w && !any; c++) any = indexedKey(row[c], false) >= 0;
    if (any) break;
    base--;
  }
  int x0 = cx - w * s / 2;
  int y0 = foot - base * s;
  for (int r = 0; r < h; r++) {
    const uint8_t *row = d + r * w;
    forRuns(w, [&](int c) { return indexedKey(row[c], false); },
            [&](int c0, int len, int k) {
              gfx->fillRect(x0 + c0 * s, y0 + r * s, len * s, s, pal[k]);
            });
  }
}

// Animert PMD-sprite som faar plass i maxH over foettene: skaleres etter fotlinjen
// (base) i Idle, ikke hele lerretet, saa tomrom over spriten ikke krymper den.
static void drawPmdFit(PmdMon &m, int cx, int foot, int maxH, uint32_t t) {
  const PmdAct &a = m.acts[PMD_IDLE];
  if (!a.frames) return;
  int base = a.base ? a.base : a.h;
  int s = maxH / base;
  if (s > 3) s = 3;
  if (s < 1) s = 1;
  uint8_t fi = pmdFrameAt(a, t, true);
  const uint8_t *fr = a.data + (uint32_t)fi * a.w * a.h;
  int x0 = cx - a.w * s / 2, y0 = foot - base * s;
  for (int r = 0; r < a.h; r++) {
    const uint8_t *row = fr + r * a.w;
    forRuns(a.w, [&](int c) { return indexedKey(row[c], false); },
            [&](int c0, int len, int k) { gfx->fillRect(x0 + c0 * s, y0 + r * s, len * s, s, m.pal[k]); });
  }
}

static void drawOneBattle(int side, int16_t species, bool shiny, int cx, int foot, int maxW, int maxH) {
  if (species < 1 || species > DEX_COUNT) return;
  // egen aktiv Pokemon: samme animerte sprite som paa hjemskjermen
  if (side == 0 && pmd.loaded && pet.speciesId == species && pet.shiny == shiny) {
    drawPmdAct(PMD_IDLE, cx, foot, millis(), true, false, 3);
    return;
  }
  // alle andre (motstander, innbyttere): animert PMD fra SD, lastet en gang per art
  int16_t key = (int16_t)(species * 2 + (shiny ? 1 : 0));
  if (btlExtraFor[side] != key) {
    btlExtraFor[side] = key;
    btlExtra[side].load(species, shiny);
  }
  if (btlExtra[side].loaded) {
    if (side == 1) drawPmdFit(btlExtra[side], cx, foot, maxH, millis());
    else drawPmdActM(btlExtra[side], PMD_IDLE, cx, foot, millis(), true, false, 3);
    return;
  }
  const uint8_t *th = thumbs.get(species);  // reserve: stillbilde
  if (th) {
    drawThumbFit(th, cx, foot, maxW, maxH);
    return;
  }
  int fi = flashIdxForDex(species);
  if (fi < 0) return;
  const Species &sp = SPECIES[fi];
  int s = sp.scale > 3 ? 3 : sp.scale;
  if (s < 2) s = 2;
  drawMap(sp.sprite, SPRITE_H, cx - 16 * s, foot - 32 * s, s, false);
}

void drawBattleSprites() {
  if (gBattle.phase == BP_IDLE || gBattle.phase == BP_MENU || gBattle.phase == BP_SEARCH ||
      gBattle.phase == BP_GYM_PICK || gBattle.phase == BP_BIOME || gBattle.phase == BP_WALK)
    return;
  uint32_t now = millis();
  bool blinkB = false, blinkA = false;
  int8_t shakeB = battleHitShake(1, now, &blinkB);
  int8_t shakeA = battleHitShake(0, now, &blinkA);
  // FireRed diagonal: fiende oppe til høyre, spiller nede til venstre.
  // Ramme 136x124: 40 px-miniatyrene tegnes i 3x (120 px), samme storrelse som
  // den animerte spriten til egen Pokemon (des. 2026; var 92x84 -> 2x).
  if (battleDispHp(1, now) > 0 && !blinkB)
    drawOneBattle(1, gBattle.b.species, gBattle.b.shiny, 324 + shakeB, 160, 136, 120);
  if (battleDispHp(0, now) > 0 && !blinkA)
    drawOneBattle(0, gBattle.a.species, gBattle.a.shiny, 134 + shakeA, 264, 136, 124);
}

static uint8_t imuAddr = 0x6B;
static int8_t imuAxis = 0;
static bool imuPrimed = false;
static float imuX0 = 0, imuY0 = 0;

static bool imuWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(imuAddr);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}

static uint8_t imuReadReg(uint8_t reg) {
  Wire.beginTransmission(imuAddr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return 0xFF;
  if (Wire.requestFrom(imuAddr, (uint8_t)1) != 1) return 0xFF;
  return Wire.read();
}

// QMI8658: CTRL1 bit 6 auto-increments the address, bit 5 would swap endian.
// The old init set both and never set CTRL7, so the accel stayed off and the
// two bytes at 0x35 were read backwards.
static void imuBegin() {
  imuOk = false;
  imuAxis = 0;
  const uint8_t addrs[] = { 0x6B, 0x6A };
  for (uint8_t a : addrs) {
    Wire.beginTransmission(a);
    if (Wire.endTransmission() != 0) continue;
    imuAddr = a;
    if (imuReadReg(0x00) != 0x05) continue;
    imuWrite(0x02, 0x40);
    imuWrite(0x03, 0x06);
    imuWrite(0x08, 0x01);
    imuOk = true;
    return;
  }
}

void imuTiltReset() {
  imuAxis = 0;
  imuPrimed = false;
}

// Angle away from how the watch was held when the game started. The axis is
// whichever one the wearer actually moves, so the board's mounting doesn't
// matter, and the value stays while the tilt is held.
float deviceTilt() {
  if (!imuOk) return 0;
  Wire.beginTransmission(imuAddr);
  Wire.write(0x35);
  if (Wire.endTransmission(false) != 0) return 0;
  if (Wire.requestFrom(imuAddr, (uint8_t)6) != 6) return 0;
  uint8_t b[6];
  for (int i = 0; i < 6; i++) b[i] = Wire.read();
  float rx = (int16_t)(b[0] | (b[1] << 8)) / 16384.0f;
  float ry = (int16_t)(b[2] | (b[3] << 8)) / 16384.0f;
  float rz = (int16_t)(b[4] | (b[5] << 8)) / 16384.0f;
  float rollX = atan2f(rx, sqrtf(ry * ry + rz * rz));
  float rollY = atan2f(ry, sqrtf(rx * rx + rz * rz));
  if (!imuPrimed) { imuX0 = rollX; imuY0 = rollY; imuPrimed = true; return 0; }
  float dx = rollX - imuX0;
  float dy = rollY - imuY0;
  if (imuAxis == 0) {
    if (fabsf(dx) < 0.03f && fabsf(dy) < 0.03f) return 0;
    imuAxis = (fabsf(dx) >= fabsf(dy)) ? 1 : 2;
  }
  float t = ((imuAxis == 2) ? dy : dx) / 0.14f;
  if (t > 1) t = 1;
  if (t < -1) t = -1;
  return t;
}

void saveWildBiome() {
  pet.wildBiome = wildBiome % 6;
  Preferences p;
  p.begin("tamapoke", false);
  p.putUChar("wbio", pet.wildBiome);
  p.end();
}

void startTilt() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  if (pet.balanceLeftToday() == 0) { tpShowToast("Balance: 10/10 today. Come back tomorrow!", 3000); return; }
  tiltOpen = true;
  imuTiltReset();
  tiltScore = 0;
  balanceClockReset(tiltClock);
  tiltExp = 0;
  tiltLevelUp = false;
  tiltBerry = 0;
  tiltPlank = 0;
  tiltFinger = -1;
  tiltOverUntil = 0;
  tiltUntil = millis() + 20000;
}

static void drawPineTree(int cx, int baseY, bool snow) {
  gfx->fillRect(cx - 8, baseY - 26, 16, 28, C565(0x5c, 0x38, 0x20));
  uint16_t dark = snow ? C565(0x28, 0x5c, 0x46) : C565(0x1e, 0x5a, 0x2c);
  uint16_t mid  = snow ? C565(0x3c, 0x7a, 0x5e) : C565(0x2e, 0x7e, 0x3a);
  for (int k = 0; k < 3; k++) {
    int y0 = baseY - 22 - k * 36;
    int w = 44 - k * 8;
    gfx->fillTriangle(cx - w, y0, cx, y0 - 46, cx + w, y0, k == 0 ? dark : mid);
    if (snow)
      gfx->fillTriangle(cx - w / 2, y0 - 24, cx, y0 - 46, cx + w / 2, y0 - 24, C565(0xf0, 0xf8, 0xff));
  }
}

static void drawPalmTree(int cx, int baseY, int lean) {
  uint16_t tr = C565(0x88, 0x58, 0x30);
  for (int i = 0; i < 6; i++)
    gfx->fillRect(cx + i * lean - 6, baseY - 20 - i * 18, 12, 20, tr);
  int tx = cx + 5 * lean, ty = baseY - 120;
  uint16_t lf = C565(0x32, 0x9c, 0x44);
  gfx->fillTriangle(tx, ty, tx - 44, ty + 14, tx - 14, ty - 14, lf);
  gfx->fillTriangle(tx, ty, tx + 44, ty + 14, tx + 14, ty - 14, lf);
  gfx->fillTriangle(tx, ty, tx - 32, ty - 26, tx, ty - 10, lf);
  gfx->fillTriangle(tx, ty, tx + 32, ty - 26, tx, ty - 10, lf);
}

static void drawTiltBackdrop(uint8_t b, uint32_t now) {
  if (b > 5) b = 0;
  static const uint16_t SKY_T[6] = {
    C565(0x64, 0xb8, 0xf2),  // 0 MEADOW: lys sommerhimmel
    C565(0x40, 0xb0, 0xf2),  // 1 BEACH: solfylt strandhimmel
    C565(0xd6, 0x5a, 0x2c),  // 2 FOREST: varm solnedgang (som referansebildet)
    C565(0x7c, 0x1c, 0x18),  // 3 VOLCANO: glødende vulkanhimmel
    C565(0x58, 0x86, 0xc2),  // 4 PEAK: klar fjellhimmel
    C565(0x84, 0xb4, 0xe2),  // 5 SNOW: klar vinterhimmel
  };
  static const uint16_t SKY_B[6] = {
    C565(0xdc, 0xf2, 0xe4),  // 0 MEADOW
    C565(0xc2, 0xee, 0xf8),  // 1 BEACH
    C565(0xf8, 0xbe, 0x72),  // 2 FOREST
    C565(0xf4, 0x74, 0x28),  // 3 VOLCANO
    C565(0xc8, 0xd8, 0xe8),  // 4 PEAK
    C565(0xe8, 0xf4, 0xfc),  // 5 SNOW
  };
  static const uint16_t GND[6] = {
    C565(0x64, 0xb0, 0x50),  // 0 MEADOW
    C565(0xe4, 0xce, 0x8e),  // 1 BEACH
    C565(0x3a, 0x5e, 0x32),  // 2 FOREST
    C565(0x42, 0x28, 0x24),  // 3 VOLCANO
    C565(0x6c, 0x6a, 0x66),  // 4 PEAK
    C565(0xdc, 0xec, 0xf8),  // 5 SNOW
  };
  for (int y = 0; y < 332; y += 8)
    gfx->fillRect(0, y, LCD_WIDTH, 8, lerp565(SKY_T[b], SKY_B[b], y, 332));
  gfx->fillRect(0, 332, LCD_WIDTH, LCD_HEIGHT - 332, GND[b]);

  if (b == 2) {  // FOREST: to grønne furutrær på sidene
    drawPineTree(54, 338, false);
    drawPineTree(412, 338, false);
  } else if (b == 5) {  // SNOW: snødyner + snødekte furutrær + snøfnugg
    gfx->fillRoundRect(-30, 316, 260, 36, 18, C565(0xf4, 0xfc, 0xff));
    gfx->fillRoundRect(230, 318, 270, 34, 18, C565(0xf4, 0xfc, 0xff));
    drawPineTree(54, 338, true);
    drawPineTree(412, 338, true);
    for (int k = 0; k < 10; k++) {
      int sx = (k * 47 + (int)(now / 60)) % 440 + 12;
      int sy = (k * 37 + (int)(now / 28)) % 300 + 20;
      gfx->fillCircle(sx, sy, 2, UI_WHITE);
    }
  } else if (b == 1) {  // BEACH: turkist hav + sandstrand + palmer
    gfx->fillRect(0, 294, LCD_WIDTH, 40, C565(0x32, 0xb2, 0xd4));
    gfx->fillRect(0, 330, LCD_WIDTH, 4, C565(0xf4, 0xfa, 0xff));
    drawPalmTree(44, 338, 4);
    drawPalmTree(422, 338, -4);
  } else if (b == 3) {  // VOLCANO: mørke vulkanske skråninger + lavaglød + basalttopper
    gfx->fillRect(0, 326, LCD_WIDTH, 8, C565(0xf4, 0x58, 0x1a));
    gfx->fillRect(0, 331, LCD_WIDTH, 3, C565(0xff, 0xd0, 0x42));
    uint16_t sp = C565(0x34, 0x22, 0x20);
    gfx->fillTriangle(12, 336, 48, 178, 86, 336, sp);
    gfx->fillTriangle(380, 336, 418, 184, 454, 336, sp);
  } else if (b == 4) {  // PEAK: fjelltopper på sidene
    uint16_t m1 = C565(0x68, 0x6a, 0x70), m2 = C565(0x88, 0x8a, 0x90);
    gfx->fillTriangle(0, 336, 62, 168, 128, 336, m1);
    gfx->fillTriangle(46, 210, 62, 168, 78, 210, C565(0xe8, 0xf0, 0xf8));
    gfx->fillTriangle(338, 336, 404, 172, 466, 336, m2);
    gfx->fillTriangle(388, 212, 404, 172, 420, 212, C565(0xe8, 0xf0, 0xf8));
  } else {  // MEADOW: grønne åser + busker og blomster
    gfx->fillRoundRect(-40, 314, 546, 40, 20, C565(0x78, 0xc8, 0x5e));
    uint16_t bush = C565(0x2e, 0x7e, 0x36);
    gfx->fillCircle(48, 326, 26, bush);
    gfx->fillCircle(74, 332, 20, bush);
    gfx->fillCircle(418, 326, 26, bush);
    gfx->fillCircle(392, 332, 20, bush);
    gfx->fillCircle(62, 322, 4, C565(0xff, 0xe0, 0x50));
    gfx->fillCircle(404, 322, 4, C565(0xf4, 0x78, 0x96));
  }
}

static void drawTiltLogAndRock(uint8_t b, int plankY, int half, int drop) {
  // steinfundament (fulcrum) i midten
  uint16_t rock = b == 5 ? C565(0x98, 0xc8, 0xe4) :
                  b == 3 ? C565(0x46, 0x30, 0x2e) :
                  b == 1 ? C565(0xb8, 0xa8, 0x86) :
                  b == 0 ? C565(0x7a, 0x84, 0x72) :
                           C565(0x84, 0x88, 0x90);
  uint16_t rockDk = lerp565(rock, C565(0x18, 0x18, 0x20), 7, 16);
  uint16_t rockHi = lerp565(rock, UI_WHITE, 6, 16);
  gfx->fillTriangle(CX - 34, plankY + 64, CX, plankY + 6, CX + 34, plankY + 64, rock);
  gfx->fillRoundRect(CX - 38, plankY + 46, 76, 22, 10, rock);
  gfx->drawTriangle(CX - 34, plankY + 64, CX, plankY + 6, CX + 34, plankY + 64, rockDk);
  gfx->fillTriangle(CX - 16, plankY + 38, CX - 2, plankY + 14, CX + 6, plankY + 34, rockHi);
  if (b == 0) gfx->fillRoundRect(CX - 16, plankY + 20, 26, 8, 4, C565(0x48, 0x9c, 0x42));  // mose

  // tømmerstokk (tilted wooden log)
  uint16_t bark = b == 3 ? C565(0x3a, 0x24, 0x20) :
                  b == 1 ? C565(0xa8, 0x88, 0x64) :
                  b == 5 ? C565(0x74, 0x56, 0x42) :
                           C565(0x7c, 0x4c, 0x28);
  uint16_t grain = lerp565(bark, C565(0xd8, 0xa8, 0x70), 6, 16);
  uint16_t outline = C565(0x28, 0x18, 0x10);
  int yL = plankY - drop, yR = plankY + drop;
  for (int t = -8; t <= 8; t++) {
    uint16_t col = (t == -8 || t == 8) ? outline :
                   (t <= -5 && b == 5) ? C565(0xe8, 0xf4, 0xff) :
                   (t == -4 || t == -3 || t == 2) ? grain : bark;
    gfx->drawLine(CX - half, yL + t, CX + half, yR + t, col);
  }
  // lys snittflate på høyre ende av stokken
  gfx->fillCircle(CX + half, yR, 8, C565(0xe8, 0xc8, 0x96));
  gfx->drawCircle(CX + half, yR, 8, outline);
  gfx->drawCircle(CX + half, yR, 4, bark);
  gfx->fillCircle(CX - half, yL, 8, bark);
  gfx->drawCircle(CX - half, yL, 8, outline);
}

void renderTilt() {
  uint32_t now = millis();
  drawTiltBackdrop(wildBiome, now);
  if (tiltOverUntil) {
    if (!timeLeft(tiltOverUntil)) { tiltOpen = false; return; }
    gfx->fillRoundRect(93, 140, 280, 160, 16, UI_WHITE);
    gfx->drawRoundRect(93, 140, 280, 160, 16, RGB565_BLACK);
    char buf[24];
    snprintf(buf, sizeof(buf), "SCORE %u", tiltScore);
    gfx->setTextColor(RGB565_BLACK);
    setSize(3);
    setCur(centerX(buf, 3), 156);
    printT(buf);
    snprintf(buf, sizeof(buf), "+%lu EXP", (unsigned long)tiltExp);
    setSize(2);
    gfx->setTextColor(C565(0x1a, 0x8a, 0x2a));
    setCur(centerX(buf, 2), 196);
    printT(buf);
    gfx->setTextColor(RGB565_BLACK);
    if (tiltLevelUp) {
      snprintf(buf, sizeof(buf), "LEVEL UP! Lv %u", (unsigned)pet.level());
      setCur(centerX(buf, 2), 226);
    } else {
      snprintf(buf, sizeof(buf), "Best %u", (unsigned)pet.gameHi);
      setCur(centerX(buf, 2), 226);
    }
    printT(buf);
    if (tiltLevelUp) {
      snprintf(buf, sizeof(buf), "Best %u", (unsigned)pet.gameHi);
      setSize(1);
      setCur(centerX(buf, 1), 262);
      printT(buf);
    }
    flushUI();
    return;
  }
  float target = 0;
  if (imuOk) target = -deviceTilt();  // raa akse peker motsatt av haandleddet
  else if (tiltFinger >= 0) target = (tiltFinger - CX) / 140.0f;
  if (target > 1) target = 1;
  if (target < -1) target = -1;
  tiltPlank = tiltPlank * 0.45f + target * 0.55f;
  tiltBerry += tiltPlank * 0.24f;
  bool fell = tiltBerry > 1.0f || tiltBerry < -1.0f;
  // poeng for tid inne i gronn sone, ogsa nar indikatoren star stille
  bool inGreen = !fell && tiltBerry > -0.34f && tiltBerry < 0.34f;
  balanceClockTick(tiltClock, now, inGreen, tiltScore);
  if (fell || now >= tiltUntil) {
    pet.playResult(tiltScore);
    uint16_t lvBefore = pet.level();
    tiltExp = pet.awardBalanceExp(tiltScore);
    pet.noteBalanceRun();  // bare fullforte runder teller mot 10/dag
    tiltLevelUp = pet.level() > lvBefore;
    if (tiltExp) pet.flushSave();
    tiltOverUntil = now + 3200;
  }
  int plankY = 266;
  int half = 110;
  int drop = (int)(tiltPlank * 42);
  drawTiltLogAndRock(wildBiome, plankY, half, drop);

  // aktiv Pokémon balanserer oppå tømmerstokken
  float along = tiltBerry;
  if (along > 1) along = 1;
  if (along < -1) along = -1;
  int bx = CX + (int)(along * half);
  int by = plankY + (int)(along * drop) - 7;
  drawOneBattle(0, pet.speciesId, pet.shiny, bx, by, 68, 64);

  // topp-HUD: stor score, hvit tids-pille og Best-rekord
  char sc[12];
  snprintf(sc, sizeof(sc), "%u", tiltScore);
  uint16_t hudFg = (wildBiome == 3) ? UI_WHITE : RGB565_BLACK;
  gfx->setTextColor(hudFg);
  setSize(4);
  setCur(centerX(sc, 4), 24);
  printT(sc);

  uint32_t secsLeft = tiltUntil > now ? (tiltUntil - now + 999) / 1000 : 0;
  char tm[10];
  snprintf(tm, sizeof(tm), "%lus", (unsigned long)secsLeft);
  gfx->fillRoundRect(CX - 34, 64, 68, 26, 12, UI_WHITE);
  gfx->drawRoundRect(CX - 34, 64, 68, 26, 12, RGB565_BLACK);
  gfx->setTextColor(RGB565_BLACK);
  setSize(2);
  setCur(centerX(tm, 2), 69);
  printT(tm);

  char rec[20];
  uint16_t best = tiltScore > pet.gameHi ? tiltScore : pet.gameHi;
  snprintf(rec, sizeof(rec), "Best %u", (unsigned)best);
  gfx->setTextColor(hudFg);
  setSize(2);
  setCur(centerX(rec, 2), 98);
  printT(rec);

  // bunn-HUD: balansemåler med grønn målsone + pil under
  int gx = 103, gy = 358, gw = 260, gh = 16;
  gfx->fillRoundRect(gx, gy, gw, gh, 8, UI_WHITE);
  int zx = CX - (int)(gw * 0.34f / 2.0f);
  int zw = (int)(gw * 0.34f);
  gfx->fillRect(zx, gy + 2, zw, gh - 4, UI_BAR_OK);
  gfx->drawRoundRect(gx, gy, gw, gh, 8, RGB565_BLACK);
  int px = CX + (int)(along * (gw / 2 - 8));
  gfx->fillTriangle(px, gy + gh + 2, px - 7, gy + gh + 14, px + 7, gy + gh + 14, UI_WHITE);
  gfx->drawTriangle(px, gy + gh + 2, px - 7, gy + gh + 14, px + 7, gy + gh + 14, RGB565_BLACK);

  gfx->setTextColor(wildBiome == 2 || wildBiome == 3 || wildBiome == 4 ? UI_WHITE : RGB565_BLACK);
  setSize(1);
  setCur(centerX(imuOk ? "tilt the watch" : "touch to tilt", 1), 398);
  printT(imuOk ? "tilt the watch" : "touch to tilt");
  flushUI();
}

// EXP hacia el siguiente nivel, arriba, entre la bateria (acaba ~y=26) y el
// nombre (y=52). Centrada: en esa altura el bisel redondo corta lo que quede
// fuera de ~x=117. En nivel 999 va llena.
static int barLabelGap();
void drawExpBar() {
  if (pet.isEgg() || pet.speciesId < 1) return;
  uint8_t g = DEX_TBL[pet.speciesId].growth;
  uint16_t lv = pet.level();
  uint8_t pct = 100;
  if (lv < 999) {
    uint32_t at = xpToReachLevel(lv, g);
    uint32_t next = xpToReachLevel((uint16_t)(lv + 1), g);
    uint32_t span = next > at ? next - at : 1;
    uint32_t into = pet.xp > at ? pet.xp - at : 0;
    if (into > span) into = span;
    pct = (uint8_t)((uint64_t)into * 100 / span);
  }
  gfx->setTextColor(inkColor());
  setSize(2);
  int gap = barLabelGap();
  int bw = 232 - (78 + gap);
  if (bw > 100) bw = 100;
  if (bw < 24) bw = 24;
  int y = 31;
  int x = CX - (gap + bw) / 2;
  setCur(x, y);
  printT("EXP");
  int bx = x + gap, bh = 15;
  gfx->fillRoundRect(bx, y, bw, bh, 4, UI_TRACK);
  int fw = (bw - 4) * pct / 100;
  if (fw > 0) gfx->fillRoundRect(bx + 2, y + 2, fw, bh - 4, 3, UI_BAR_OK);
}

// Same HP battle uses: live level and genes, current HP stored on the active mon.
static void activeBattleHp(uint16_t &cur, uint16_t &mx) {
  cur = 0;
  mx = 0;
  if (pet.isEgg() || pet.speciesId < 1 || pet.active >= PARTY_SIZE) return;
  Mon m = pet.party[pet.active];
  m.speciesId = pet.speciesId;
  m.xp = pet.xp;
  m.geneAtk = pet.geneAtk;
  m.geneDef = pet.geneDef;
  m.geneSpe = pet.geneSpe;
  mx = Pet::monHp(m);
  cur = m.curHp;
  if (mx > 0 && cur > mx) cur = mx;
}

// Kurvet HP-bue langs venstre ytterkant av den runde 466x466-skjermen (162..212 grader).
void drawHpArc() {
  uint16_t cur = 0, mx = 0;
  activeBattleHp(cur, mx);
  if (mx == 0) return;
  uint8_t pct = 0;
  if (cur > 0) {
    uint32_t p = (uint32_t)cur * 100 / mx;
    if (p > 100) p = 100;
    if (p == 0) p = 1;
    pct = (uint8_t)p;
  }
  const float a0 = 162.0f, sweep = 50.0f;
  const int rOut = 225, rIn = 213;
  uint16_t fill = (pct >= 50) ? UI_BAR_OK : (pct >= 25) ? UI_BAR_WARN : UI_BAR_BAD;
  gfx->fillArc(CX, CY, rOut, rIn, a0, a0 + sweep, UI_TRACK);
  if (pct > 0)
    gfx->fillArc(CX, CY, rOut - 1, rIn + 1, a0, a0 + sweep * (float)pct / 100.0f, fill);
  // HP-etikett og tall rett innenfor midten av buen (x=28, y=218..238)
  char hpnum[12];
  snprintf(hpnum, sizeof(hpnum), "%u/%u", (unsigned)cur, (unsigned)mx);
  gfx->setTextColor(inkColor());
  setSize(1);
  setCur(28 + UI_DX, 218);
  printT("HP");
  setCur(26 + UI_DX, 230);
  printT(hpnum);
}

void drawBars() {
  drawBar(78 + UI_DX, 318, T(S_BAR_FOOD), pet.fullness, nullptr);
  drawBar(244 + UI_DX, 318, T(S_BAR_JOY), pet.joy, nullptr);
  drawBar(78 + UI_DX, 346, T(S_BAR_ENE), pet.energy, nullptr);
  drawBar(244 + UI_DX, 346, T(S_BAR_HYG), pet.hygiene, nullptr);
  drawHpArc();
}

// Separacion entre la etiqueta y su barra en la fila de necesidades. Estaba fija
// en 48 px, justo lo que ocupan 4 letras latinas a escala 2, sin margen. Las
// etiquetas japonesas son mas anchas (ごきげん son 4 kana, ~64 px) y se metian
// dentro de la barra. Se deriva de la etiqueta mas larga, con el 48 de suelo
// para que en los idiomas latinos no cambie nada.
// Requiere el tamano de texto 2 ya puesto, porque textW() lo necesita.
static int barLabelGap() {
  const StrId ids[] = { S_BAR_FOOD, S_BAR_JOY, S_BAR_ENE, S_BAR_HYG };
  int ancho = 0;
  for (StrId id : ids) {
    int w = textW(T(id), 2);
    if (w > ancho) ancho = w;
  }
  // por debajo del umbral original se deja EXACTAMENTE 48, para no mover nada en
  // los idiomas latinos; por encima se anade aire para que la etiqueta respire
  return ancho <= 48 ? 48 : ancho + 8;
}

void drawBar(int x, int y, const char *label, uint8_t val, const char *num) {
  gfx->setTextColor(inkColor());
  setSize(2);
  setCur(x, y);
  printT(label);
  int gap = barLabelGap();
  // las dos columnas empiezan en 78 y 244: la barra de la primera tiene que
  // acabar antes de la etiqueta de la segunda, y ambas se pintan igual de anchas
  int bw = 232 - (78 + gap);
  if (bw > 100) bw = 100;   // con etiquetas latinas sale 100, como estaba
  int bx = x + gap, bh = 15;
  uint16_t fill = (val >= 50) ? UI_BAR_OK : (val >= 25) ? UI_BAR_WARN : UI_BAR_BAD;
  gfx->fillRoundRect(bx, y, bw, bh, 4, UI_TRACK);
  int fw = (bw - 4) * val / 100;
  if (fw > 0) gfx->fillRoundRect(bx + 2, y + 2, fw, bh - 4, 3, fill);
  if (num && num[0]) {
    setSize(1);
    gfx->setTextColor(inkColor());
    int tw = textW(num, 1);
    setCur(bx + (bw - tw) / 2, y + 4);
    printT(num);
  }
}

void drawButtons() {
  for (int i = 0; i < BTN_COUNT; i++) {
    bool off = pet.sleeping && i != 2;  // durmiendo solo funciona LUZ
    int bx = buttons[i].cx - BTN_HALF, by = buttons[i].cy - BTN_HALF;
    // durmiendo, con suelo de brillo (Guition) LUZ conserva su relleno claro: es el unico modo de despertar
    if (!off || (i == 2 && BRIGHTNESS_FLOOR > 0)) gfx->fillRoundRect(bx, by, 2 * BTN_HALF, 2 * BTN_HALF, 14, UI_WHITE);
    gfx->drawRoundRect(bx, by, 2 * BTN_HALF, 2 * BTN_HALF, 14, inkColor());
    if (off) continue;
    drawMap(buttons[i].icon, 16, buttons[i].cx - 16, buttons[i].cy - 16, 2, false);
  }
}

const char *eggMsg() {
  switch (pet.eggCracks()) {
    case 0: return T(S_EGG_TOUCH);
    case 1: return T(S_EGG_MOVES);
    default: return T(S_EGG_ALMOST);
  }
}

// vaer og dognrytme: hva Pokemonen synes (nullptr = bryr seg ikke)
const char *weatherMoodMsg() {
  int8_t mood = pet.weatherMood();
  if (!mood) return nullptr;
  uint8_t wx = pet.weatherNow();
  const DexEntry &e = DEX_TBL[pet.speciesId];
  bool fromWeather = weatherMoodFor(e.type, e.type2, wx, false) != 0;  // ellers er det natta
  if (mood > 0) {
    if (!fromWeather) return "Loves the night...";
    switch (wx) {
      case W_RAIN:      return "Loves the rain!";
      case W_STORM:     return "Loves the storm!";
      case W_SUNNY:     return "Enjoying the sun!";
      case W_HARSH_SUN: return "Basking in the heat!";
      case W_SNOW:      return "Loves the snow!";
      case W_FOG:       return "Loves the fog...";
      case W_WIND:      return "Loves the wind!";
      default:          return nullptr;
    }
  }
  switch (wx) {
    case W_RAIN:      return "Hates the rain...";
    case W_STORM:     return "Scared of the storm";
    case W_SNOW:      return "Freezing...";
    case W_SUNNY:
    case W_HARSH_SUN: return "Too hot...";
    default:          return nullptr;
  }
}

const char *statusMsg() {
  if (pet.evolving()) return T(S_EVOLVING);
  if (bathUntil) return "Splish splash!";  // onomatopeya universal
  if (tpToastUntil && timeLeft(tpToastUntil)) return tpToast;
  if (pet.showShush()) return "Shh... sleeping";
  if (pet.eventShowing() && pet.eventText()) return pet.eventText();
  if (pet.sleeping) return pet.nightSleep ? "Zzz... good night" : "Zzz...";
  if (pet.eating()) return T(S_EATING);
  if (pet.showHeart()) return T(S_LIKES);
  if (pet.fullness < 25) return T(S_HUNGRY);
  if (pet.hygiene < 25) return T(S_NEEDS_BATH);
  if (pet.energy < 25) return T(S_EXHAUSTED);
  if (pet.joy < 25) return T(S_SAD);
  if (pet.weight > 60) return T(S_CHUBBY);
  if (pet.shiny && pet.ageMinutes < 15) return T(S_IS_SHINY);
  if (const char *wm = weatherMoodMsg()) return wm;
  return T(S_HAPPY);
}

// dibuja un mapa de n x n pixeles escalado; silhouette=true lo pinta en tinta
void drawMap(const char *const *map, int n, int x, int y, int s, bool silhouette) {
  for (int r = 0; r < n; r++) {
    const char *row = map[r];
    forRuns(n, [&](int c) { return charKey(row[c], silhouette); },
            [&](int c0, int len, int k) { gfx->fillRect(x + c0 * s, y + r * s, len * s, s, silhouette ? INK_K : spriteColor((char)k)); });
  }
}


// ======================================================================
// v2 (des. 2026): vennskap-merke, kos-boble, Pokéball-verksted, trade-miniatyr
// ======================================================================

static void drawMiniHeart(int x, int y, int r, uint16_t col, bool filled) {
  if (filled) {
    gfx->fillCircle(x - r / 2 - 1, y, r / 2 + 1, col);
    gfx->fillCircle(x + r / 2 + 1, y, r / 2 + 1, col);
    gfx->fillTriangle(x - r - 1, y + 1, x + r + 1, y + 1, x, y + r + 3, col);
  } else {
    gfx->drawCircle(x - r / 2 - 1, y, r / 2 + 1, col);
    gfx->drawCircle(x + r / 2 + 1, y, r / 2 + 1, col);
    gfx->drawLine(x - r - 1, y + 1, x, y + r + 3, col);
    gfx->drawLine(x + r + 1, y + 1, x, y + r + 3, col);
  }
}

// vennskap (Yellow): 0-5 små hjerter under navnet, diskret
void drawFriendBadge() {
  if (pet.isEgg() || pet.speciesId < 1) return;
  uint8_t h = friendHearts(pet.friendship());
  const uint16_t pink = C565(0xf0, 0x60, 0x90);
  int x0 = CX - 2 * 16;
  for (int i = 0; i < 5; i++)
    drawMiniHeart(x0 + i * 16, 118, 5, i < h ? pink : (gNight ? UI_INK_NIGHT : UI_TRACK), i < h);
}

// tilfeldig hendelse: Pokémon-en vil ha kos -> blinkende "!"-boble
void drawAttentionBubble() {
  if (!pet.wantsAttention() || pet.sleeping) return;
  if ((millis() / 500) % 2) return;
  int bx = CX + 70, by = 150;
  gfx->fillRoundRect(bx, by, 40, 40, 12, UI_WHITE);
  gfx->drawRoundRect(bx, by, 40, 40, 12, UI_INK);
  gfx->fillTriangle(bx + 6, by + 34, bx + 18, by + 38, bx + 2, by + 50, UI_WHITE);
  gfx->setTextColor(UI_BAR_BAD);
  setSize(3);
  setCur(bx + 12, by + 9);
  printT("!");
}

// miniatyr fra SD-kortets thumbs.bin (samme kilde som galleriet). Uten SD: ingenting.
void drawMonThumb(int16_t dex, bool shiny, int cx, int foot, int maxW, int maxH) {
  if (dex < 1 || dex > DEX_COUNT) return;
  if (pmd.loaded && pet.speciesId == dex && pet.shiny == shiny) {
    drawPmdAct(PMD_IDLE, cx, foot, millis(), true, false, 2);
    return;
  }
  const uint8_t *th = thumbs.get(dex);
  if (th) drawThumbFit(th, cx, foot, maxW, maxH);
}

// ---------------- Pokéball-verksted ----------------
// 3 runder: en Poké Ball går rundt en ring, trykk når den er i det grønne feltet.
// Gull-midten = PERFECT (2 poeng), grønt = GOOD (1). 0-6 poeng -> 0-3 baller
// (craftBallsFor), maks CRAFT_DAILY_CAP per dag, koster CRAFT_ENERGY energi.
#define CRAFT_R 168
static uint8_t craftRound = 0, craftScore = 0, craftLast = 0;
static int16_t craftTarget = 0;      // senter av målfeltet (grader)
static uint8_t craftHalf = 24;       // halv bredde på grønt felt (grader)
static uint32_t craftRoundStart = 0, craftFlashUntil = 0, craftOverUntil = 0;
static uint8_t craftMade = 0;
static uint8_t craftBallType = BALL_POKE;
static bool craftPicking = true;
static uint8_t craftPickPage = 0;
static float craftAngle = 0;

static uint8_t craftableList(uint8_t *out, uint8_t cap) {
  uint8_t n = 0;
  for (uint8_t i = 0; i < BALL_TYPE_COUNT && n < cap; i++)
    if (BALL_TBL[i].craftable) out[n++] = i;
  return n;
}

// Ekte Pokeball-sprite (Bulbapedia SV-grafikk) sentrert i (x, y).
// size = ikonets bredde/hoyde i piksler; skaleres jevnt med myke kanter.
static void drawBallIcon(int x, int y, int size, uint8_t ballType) {
  drawBallSprite(gfx, ballType, x, y, size);
}

static float craftSpeed() { return 0.16f + craftRound * 0.05f; }

static void craftNewRound() {
  craftTarget = (int16_t)random(360);
  craftHalf = (uint8_t)(36 - craftRound * 7);
  craftRoundStart = millis();
}

void startCraft() {
  if (!pet.canCraft()) { tpShowToast(pet.sleeping ? "Zzz... not now" : "Too tired to craft"); return; }
  if (pet.craftLeftToday() == 0) { tpShowToast("Workshop closed: come back tomorrow"); return; }
  craftOpen = true;
  craftPicking = true;
  craftPickPage = 0;
  craftBallType = BALL_POKE;
  craftRound = 0;
  craftScore = 0;
  craftMade = 0;
  craftOverUntil = 0;
  craftFlashUntil = 0;
  wakeUI();
}

static int craftDiff(int a, int b) {
  int d = (a - b) % 360;
  if (d < 0) d += 360;
  return d > 180 ? 360 - d : d;
}

#define CP_Y0 100
#define CP_H 54
#define CP_STEP 58
#define CP_ROWS 4

void craftTap(int16_t x, int16_t y) {
  if (craftPicking) {
    uint8_t list[BALL_TYPE_COUNT];
    uint8_t n = craftableList(list, BALL_TYPE_COUNT);
    uint8_t pages = (uint8_t)((n + CP_ROWS - 1) / CP_ROWS);
    if (y >= 344 && y < 388) {
      if (x >= 183 && x < 283) { craftOpen = false; sfxPlay(SFX_TAP); return; }
      if (pages > 1 && x >= 93 && x < 173) { craftPickPage = (uint8_t)((craftPickPage + pages - 1) % pages); sfxPlay(SFX_TAP); return; }
      if (pages > 1 && x >= 293 && x < 373) { craftPickPage = (uint8_t)((craftPickPage + 1) % pages); sfxPlay(SFX_TAP); return; }
      return;
    }
    if (y >= CP_Y0 && y < CP_Y0 + CP_ROWS * CP_STEP && x >= 58 && x < 408) {
      uint8_t r0 = (uint8_t)((y - CP_Y0) / CP_STEP);
      if ((y - CP_Y0) % CP_STEP >= CP_H) return;
      uint8_t idx = (uint8_t)(craftPickPage * CP_ROWS + r0);
      if (idx >= n) return;
      uint8_t bt = list[idx];
      if (!pet.canCraftBall(bt)) { sfxPlay(SFX_DENY); return; }
      craftBallType = bt;
      craftPicking = false;
      craftRound = 0;
      craftScore = 0;
      craftMade = 0;
      craftOverUntil = 0;
      craftFlashUntil = 0;
      craftNewRound();
      sfxPlay(SFX_TAP);
    }
    return;
  }
  if (craftOverUntil) {
    if (!timeLeft(craftOverUntil) || millis() - (craftOverUntil - 3500) > 800) craftOpen = false;
    return;
  }
  if (y < 40 && craftRound == 0 && !craftFlashUntil) { craftOpen = false; return; }
  if (timeLeft(craftFlashUntil)) return;
  craftAngle = fmodf((millis() - craftRoundStart) * craftSpeed(), 360.0f);
  int d = craftDiff((int)craftAngle, craftTarget);
  craftLast = d <= 6 ? 2 : d <= craftHalf ? 1 : 0;
  craftScore = (uint8_t)(craftScore + craftLast);
  sfxPlay(craftLast ? SFX_PLAY : SFX_DENY);
  craftFlashUntil = millis() + 800;
  craftRound++;
  if (craftRound >= 3) {
    craftMade = pet.craftBallResult(craftBallType, craftScore);
    sfxPlay(craftMade ? SFX_MEDAL : SFX_LEVEL);
    craftOverUntil = millis() + 3500;
  }
}

void renderCraft() {
  uint32_t now = millis();
  if (craftPicking) {
    gfx->fillScreen(RGB565_BLACK);
    fillBackdrop(UI_BG_DAY);
    gfx->setTextColor(RGB565_BLACK);
    setSize(3);
    setCur(centerX("CRAFT BALL", 3), 30);
    printT("CRAFT BALL");
    char sub[32];
    snprintf(sub, sizeof(sub), "%u tries left today", (unsigned)pet.craftLeftToday());
    setSize(1);
    setCur(centerX(sub, 1), 66);
    printT(sub);
    uint8_t list[BALL_TYPE_COUNT];
    uint8_t n = craftableList(list, BALL_TYPE_COUNT);
    uint8_t pages = (uint8_t)((n + CP_ROWS - 1) / CP_ROWS);
    if (craftPickPage >= pages) craftPickPage = 0;
    for (uint8_t r = 0; r < CP_ROWS; r++) {
      uint8_t idx = (uint8_t)(craftPickPage * CP_ROWS + r);
      if (idx >= n) break;
      uint8_t bt = list[idx];
      const BallDef &bd = BALL_TBL[bt];
      bool ok = pet.canCraftBall(bt);
      int y = CP_Y0 + r * CP_STEP;
      gfx->fillRoundRect(58, y, 350, CP_H, 10, ok ? UI_WHITE : C565(0xd8, 0xd8, 0xd8));
      gfx->drawRoundRect(58, y, 350, CP_H, 10, ok ? RGB565_BLACK : UI_TRACK);
      drawBallIcon(82, y + CP_H / 2, 32, bt);
      uint16_t tc = ok ? RGB565_BLACK : C565(0x70, 0x70, 0x70);
      gfx->setTextColor(tc);
      char l1[32], l2[44];
      snprintf(l1, sizeof(l1), "%s x%u", bd.name, (unsigned)pet.ballCount(bt));
      setSize(2);
      setCur(106, y + 7);
      printT(l1);
      setSize(1);
      int tw = textW(bd.tag, 1);
      setCur(400 - tw, y + 10);
      printT(bd.tag);
      if (bd.ing1 == ING_NONE) {
        snprintf(l2, sizeof(l2), "Free (no ingredients)");
      } else {
        snprintf(l2, sizeof(l2), "%s(%u) + %s(%u)",
                 ING_TBL[bd.ing1].shortName, (unsigned)pet.ingBag[bd.ing1],
                 ING_TBL[bd.ing2].shortName, (unsigned)pet.ingBag[bd.ing2]);
      }
      setCur(106, y + 34);
      printT(l2);
    }
    if (pages > 1) {
      gfx->fillRoundRect(93, 344, 80, 40, 10, UI_WHITE);
      gfx->drawRoundRect(93, 344, 80, 40, 10, RGB565_BLACK);
      gfx->fillRoundRect(293, 344, 80, 40, 10, UI_WHITE);
      gfx->drawRoundRect(293, 344, 80, 40, 10, RGB565_BLACK);
      gfx->setTextColor(RGB565_BLACK);
      setSize(2);
      setCur(127, 356); printT("<");
      setCur(327, 356); printT(">");
    }
    gfx->fillRoundRect(183, 344, 100, 40, 10, UI_WHITE);
    gfx->drawRoundRect(183, 344, 100, 40, 10, RGB565_BLACK);
    gfx->setTextColor(RGB565_BLACK);
    setSize(2);
    setCur(centerX("BACK", 2), 356);
    printT("BACK");
    char pg[16];
    snprintf(pg, sizeof(pg), "%u / %u", (unsigned)(craftPickPage + 1), (unsigned)pages);
    setSize(1);
    setCur(centerX(pg, 1), 394);
    printT(pg);
    flushUI();
    return;
  }
  gfx->fillScreen(C565(0x3a, 0x2a, 0x20));
  gfx->fillCircle(CX, CY, 214, C565(0x5a, 0x40, 0x2c));
  uint16_t ink = UI_WHITE;
  if (craftOverUntil) {
    if (!timeLeft(craftOverUntil)) { craftOpen = false; return; }
    char a[36];
    snprintf(a, sizeof(a), craftMade ? "Crafted %u %s!" : "No ball this time",
             (unsigned)craftMade, BALL_TBL[craftBallType].name);
    for (uint8_t i = 0; i < craftMade; i++) drawBallIcon(CX - (craftMade - 1) * 40 + i * 80, 188, 56, craftBallType);
    gfx->setTextColor(ink);
    int asz = textW(a, 2) > 360 ? 1 : 2;
    setSize(asz);
    setCur(centerX(a, asz), 248);
    printT(a);
    char b[36];
    snprintf(b, sizeof(b), "Score %u/6  Have %u", craftScore, (unsigned)pet.ballCount(craftBallType));
    setSize(2);
    setCur(centerX(b, 2), 292);
    printT(b);
    flushUI();
    return;
  }
  gfx->drawCircle(CX, CY, CRAFT_R + 16, UI_TRACK);
  gfx->drawCircle(CX, CY, CRAFT_R - 16, UI_TRACK);
  float t0 = (float)(craftTarget - craftHalf), t1 = (float)(craftTarget + craftHalf);
  gfx->fillArc(CX, CY, CRAFT_R + 15, CRAFT_R - 15, t0, t1, UI_BAR_OK);
  gfx->fillArc(CX, CY, CRAFT_R + 15, CRAFT_R - 15, (float)(craftTarget - 6), (float)(craftTarget + 6), UI_BAR_WARN);
  if (!timeLeft(craftFlashUntil)) {
    if (craftFlashUntil) { craftFlashUntil = 0; if (craftRound < 3) craftNewRound(); }
    craftAngle = fmodf((now - craftRoundStart) * craftSpeed(), 360.0f);
  }
  float rad = craftAngle * 3.14159265f / 180.0f;
  int bx = CX + (int)(cosf(rad) * CRAFT_R), by = CY + (int)(sinf(rad) * CRAFT_R);
  if (timeLeft(craftFlashUntil)) {
    uint16_t mc = craftLast == 2 ? UI_BAR_WARN : craftLast == 1 ? UI_BAR_OK : UI_BAR_BAD;
    gfx->fillCircle(bx, by, 30, mc);
    gfx->drawCircle(bx, by, 30, UI_WHITE);
    gfx->drawCircle(bx, by, 31, UI_WHITE);
  }
  drawBallIcon(bx, by, 32, craftBallType);
  gfx->setTextColor(ink);
  setSize(2);
  char r[20];
  snprintf(r, sizeof(r), "ROUND %u/3", (unsigned)(craftRound < 3 ? craftRound + 1 : 3));
  setCur(centerX(r, 2), CY - 60);
  printT(r);
  const char *msg = "TAP in the green!";
  if (timeLeft(craftFlashUntil)) msg = craftLast == 2 ? "PERFECT!" : craftLast == 1 ? "GOOD!" : "MISS";
  setSize(3);
  setCur(centerX(msg, 3), CY - 16);
  printT(msg);
  char s[24];
  snprintf(s, sizeof(s), "Score %u", craftScore);
  setSize(2);
  setCur(centerX(s, 2), CY + 34);
  printT(s);
  if (craftRound == 0 && !craftFlashUntil) {
    setSize(1);
    setCur(centerX("tap the top edge to leave", 1), 46);
    printT("tap the top edge to leave");
  }
  flushUI();
}



// ======================================================================
// Item Bag + ITEM HUNT (des. 2026)
// ======================================================================
static char bagMsg[40] = "";
static uint32_t bagMsgUntil = 0;
static uint8_t bagTmPage = 0;
// ---------------- FORAGE (sanke-minispill, maks 10/norsk døgn) ----------------
#define FORAGE_SPOTS 6
#define FORAGE_DUR_MS 12000UL
static uint32_t forageEndAt = 0, forageOverUntil = 0, forageNextSpawn = 0;
static uint32_t forageSpotUntil[FORAGE_SPOTS] = { 0 };
static uint8_t forageSpotIng[FORAGE_SPOTS] = { 0 };
static uint8_t forageHits = 0;
static uint8_t forageLoot[4] = { 0 }, forageLootN = 0;

static void forageSpotPos(int i, int &sx, int &sy) {
  float a = (float)i * 60.0f * 3.14159265f / 180.0f;
  sx = CX + (int)(cosf(a) * 130.0f);
  sy = CY + 8 + (int)(sinf(a) * 116.0f);
}

void startForage() {
  if (!pet.canForage()) { tpShowToast(pet.sleeping ? "Zzz... not now" : "Not right now"); return; }
  if (pet.forageLeftToday() == 0) { tpShowToast("Forage: 10/10 today. Come back tomorrow!", 3000); return; }
  forageOpen = true;
  forageHits = 0;
  forageLootN = 0;
  forageOverUntil = 0;
  uint32_t now = millis();
  forageEndAt = now + FORAGE_DUR_MS;
  forageNextSpawn = now + 400;
  for (int i = 0; i < FORAGE_SPOTS; i++) forageSpotUntil[i] = 0;
  wakeUI();
}

void forageTap(int16_t x, int16_t y) {
  uint32_t now = millis();
  if (forageOverUntil) {
    if (!timeLeft(forageOverUntil) || now - (forageOverUntil - 4000) > 600) forageOpen = false;
    return;
  }
  for (int i = 0; i < FORAGE_SPOTS; i++) {
    if (!timeLeft(forageSpotUntil[i])) continue;
    int sx, sy;
    forageSpotPos(i, sx, sy);
    int dx = x - sx, dy = y - sy;
    if (dx * dx + dy * dy <= 44 * 44) {
      forageSpotUntil[i] = 0;
      if (forageHits < 99) forageHits++;
      sfxPlay(SFX_PLAY);
      return;
    }
  }
}

void renderForage() {
  uint32_t now = millis();
  drawScene(wildBiome, now, gNight, sceneWeather());
  if (forageOverUntil) {
    if (!timeLeft(forageOverUntil)) { forageOpen = false; return; }
    gfx->fillRoundRect(58, 106, 350, 240, 16, UI_WHITE);
    gfx->drawRoundRect(58, 106, 350, 240, 16, RGB565_BLACK);
    gfx->setTextColor(RGB565_BLACK);
    setSize(3);
    setCur(centerX("FORAGE DONE!", 3), 124);
    printT("FORAGE DONE!");
    char hs[36];
    snprintf(hs, sizeof(hs), "Harvested %u spots (%u left)", (unsigned)forageHits, (unsigned)pet.forageLeftToday());
    setSize(1);
    setCur(centerX(hs, 1), 160);
    printT(hs);
    if (forageLootN == 0) {
      setSize(2);
      setCur(centerX("Nothing found!", 2), 210);
      printT("Nothing found!");
    } else {
      for (uint8_t i = 0; i < forageLootN; i++) {
        int y = 186 + i * 32;
        uint8_t ing = forageLoot[i];
        gfx->fillCircle(104, y + 8, 8, ING_TBL[ing].color);
        gfx->drawCircle(104, y + 8, 8, RGB565_BLACK);
        setSize(2);
        setCur(122, y);
        printT(ING_TBL[ing].name);
      }
    }
    setSize(1);
    setCur(centerX("Tap to continue", 1), 322);
    printT("Tap to continue");
    flushUI();
    return;
  }
  if (!timeLeft(forageEndAt)) {
    forageLootN = pet.forageResult(forageHits, wildBiome, forageLoot, 4);
    sfxPlay(forageLootN ? SFX_MEDAL : SFX_DENY);
    forageOverUntil = now + 4000;
    flushUI();
    return;
  }
  if (now >= forageNextSpawn) {
    int tries = 0;
    while (tries++ < 6) {
      int idx = (int)random(FORAGE_SPOTS);
      if (!timeLeft(forageSpotUntil[idx])) {
        forageSpotUntil[idx] = now + 1350;
        forageSpotIng[idx] = pickBiomeCommonIngredient(wildBiome, (uint32_t)random(10000));
        break;
      }
    }
    forageNextSpawn = now + 750 + (uint32_t)random(450);
  }
  char hdr[32];
  uint32_t sec = (timeLeft(forageEndAt) + 999) / 1000;
  snprintf(hdr, sizeof(hdr), "FORAGE  %lus  x%u", (unsigned long)sec, (unsigned)forageHits);
  gfx->fillRoundRect(93, 28, 280, 34, 10, UI_WHITE);
  gfx->drawRoundRect(93, 28, 280, 34, 10, RGB565_BLACK);
  gfx->setTextColor(RGB565_BLACK);
  setSize(2);
  setCur(centerX(hdr, 2), 37);
  printT(hdr);
  setSize(1);
  setCur(centerX("Tap glowing spots!", 1), 70);
  printT("Tap glowing spots!");
  uint16_t bushCol = (wildBiome == 1) ? C565(0xc8, 0xb8, 0x78)
                   : (wildBiome == 3 || wildBiome == 4) ? C565(0x78, 0x6c, 0x64)
                   : (wildBiome == 5) ? C565(0xd8, 0xec, 0xf8)
                   : C565(0x40, 0x98, 0x48);
  for (int i = 0; i < FORAGE_SPOTS; i++) {
    int sx, sy;
    forageSpotPos(i, sx, sy);
    bool lit = timeLeft(forageSpotUntil[i]) > 0;
    gfx->fillCircle(sx, sy, 32, lit ? UI_WHITE : bushCol);
    gfx->drawCircle(sx, sy, 32, RGB565_BLACK);
    if (lit) {
      uint16_t ic = ING_TBL[forageSpotIng[i]].color;
      gfx->fillCircle(sx, sy, 18, ic);
      gfx->drawCircle(sx, sy, 18, RGB565_BLACK);
      gfx->setTextColor(RGB565_BLACK);
      setSize(2);
      setCur(sx - 5, sy - 7);
      printT("!");
    }
  }
  flushUI();
}

static uint8_t bagTab = 0;  // 0=ITEMS, 1=BALLS, 2=INGR
static uint8_t bagListPage = 0;
static bool bagMsgGood = false;
static void bagSay(const char *m) { snprintf(bagMsg, sizeof(bagMsg), "%s", m); bagMsgUntil = millis() + 3000; bagMsgGood = false; }
static void bagCheer(const char *m) { snprintf(bagMsg, sizeof(bagMsg), "%s", m); bagMsgUntil = millis() + 4500; bagMsgGood = true; }

static const uint8_t BAG_STONES[6] = { STONE_FIRE, STONE_WATER, STONE_THUNDER, STONE_LEAF, STONE_MOON, STONE_SUN };
static const char *const BAG_STONE_LBL[6] = { "FIRE", "WATER", "THUNDER", "LEAF", "MOON", "SUN" };
static uint16_t stoneColor(uint8_t s) {
  switch (s) {
    case STONE_FIRE: return UI_BAR_BAD;
    case STONE_WATER: return 0x4C98;
    case STONE_THUNDER: return UI_BAR_WARN;
    case STONE_LEAF: return UI_BAR_OK;
    case STONE_SUN: return C565(0xff, 0xa8, 0x20);
    default: return C565(0xb0, 0xa8, 0xd8);
  }
}
#define BAG_ST_N 6
#define BAG_ST_X0 58
#define BAG_ST_Y 96
#define BAG_ST_W 54
#define BAG_ST_H 60
#define BAG_ST_GAP 5
#define BAG_CANDY_Y 166
#define BAG_TM_Y0 214
#define BAG_TM_H 40
#define BAG_TM_STEP 44
#define BAG_TM_ROWS 3
#define BAG_NAV_Y 348

// eide TM/HM sortert etter Yellow-nummer
static uint8_t bagTmList(uint8_t *out, uint8_t cap) {
  uint8_t n = 0;
  for (uint16_t id = 0; id < BAG_TM_MAX && n < cap; id++)
    if (pet.hasTm((uint8_t)id) && yellowTmNumber((uint8_t)id)) out[n++] = (uint8_t)id;
  for (uint8_t i = 1; i < n; i++)
    for (uint8_t j = i; j > 0 && yellowTmNumber(out[j]) < yellowTmNumber(out[j - 1]); j--) {
      uint8_t t = out[j]; out[j] = out[j - 1]; out[j - 1] = t;
    }
  return n;
}

static void tmLabel(uint8_t mv, char *b, size_t n) {
  uint8_t no = yellowTmNumber(mv);
  if (no > 100) snprintf(b, n, "HM%02u %s", no - 100, moveDef(mv).name);
  else snprintf(b, n, "TM%02u %s", no, moveDef(mv).name);
}

static const char *activeName() { return pet.nick[0] ? pet.nick : dexName(pet.speciesId); }

static void eggTimeText(uint32_t s, char *b, size_t n) {
  if (s >= 86400) snprintf(b, n, "%lud %luh", (unsigned long)(s / 86400), (unsigned long)((s % 86400) / 3600));
  else if (s >= 3600) snprintf(b, n, "%luh %lum", (unsigned long)(s / 3600), (unsigned long)((s % 3600) / 60));
  else if (s >= 60) snprintf(b, n, "%lum", (unsigned long)(s / 60));
  else snprintf(b, n, "<1m");
}

static void drawBagTabs() {
  const char *lbl[3] = { "ITEMS", "BALLS", "INGR" };
  for (int i = 0; i < 3; i++) {
    int tx = 98 + i * 92;
    bool sel = (bagTab == i);
    gfx->fillRoundRect(tx, 58, 86, 26, 8, sel ? RGB565_BLACK : UI_WHITE);
    gfx->drawRoundRect(tx, 58, 86, 26, 8, RGB565_BLACK);
    gfx->setTextColor(sel ? UI_WHITE : RGB565_BLACK);
    setSize(1);
    setCur(tx + (86 - textW(lbl[i], 1)) / 2, 67);
    printT(lbl[i]);
  }
}

void renderBag() {
  gfx->fillScreen(RGB565_BLACK);
  fillBackdrop(UI_BG_DAY);
  gfx->setTextColor(RGB565_BLACK);
  setSize(3);
  setCur(centerX("ITEM BAG", 3), 22);
  printT("ITEM BAG");
  drawBagTabs();
  if (bagTab == 1 || bagTab == 2) {
    const int ROWS = 5, Y0 = 104, RH = 44, STEP = 48;
    uint8_t total = (bagTab == 1) ? BALL_TYPE_COUNT : ING_COUNT;
    uint8_t pages = (uint8_t)((total + ROWS - 1) / ROWS);
    if (bagListPage >= pages) bagListPage = 0;
    if (timeLeft(bagMsgUntil)) {
      setSize(1);
      gfx->setTextColor(RGB565_BLACK);
      setCur(centerX(bagMsg, 1), 90);
      printT(bagMsg);
    }
    for (int r = 0; r < ROWS; r++) {
      uint8_t idx = (uint8_t)(bagListPage * ROWS + r);
      if (idx >= total) break;
      int y = Y0 + r * STEP;
      gfx->fillRoundRect(63, y, 340, RH, 10, UI_WHITE);
      gfx->drawRoundRect(63, y, 340, RH, 10, RGB565_BLACK);
      if (bagTab == 1) {
        const BallDef &bd = BALL_TBL[idx];
        drawBallIcon(86, y + RH / 2, 28, idx);
        gfx->setTextColor(RGB565_BLACK);
        setSize(2);
        char l1[26];
        snprintf(l1, sizeof(l1), "%s x%u", bd.name, (unsigned)pet.ballCount(idx));
        setCur(104, y + 6);
        printT(l1);
        setSize(1);
        setCur(104, y + 28);
        printT(bd.desc);
      } else {
        const IngDef &id = ING_TBL[idx];
        gfx->fillCircle(84, y + RH / 2, 10, id.color);
        gfx->drawCircle(84, y + RH / 2, 10, RGB565_BLACK);
        gfx->setTextColor(RGB565_BLACK);
        setSize(2);
        char l1[28];
        snprintf(l1, sizeof(l1), "%s x%u", id.shortName, (unsigned)pet.ingBag[idx]);
        setCur(104, y + 6);
        printT(l1);
        setSize(1);
        char l2[36];
        snprintf(l2, sizeof(l2), "%s: %s", id.rare ? "Rare" : "Common", id.source);
        setCur(104, y + 28);
        printT(l2);
      }
    }
    if (pages > 1) {
      gfx->fillRoundRect(93, BAG_NAV_Y, 80, 40, 10, UI_WHITE);
      gfx->drawRoundRect(93, BAG_NAV_Y, 80, 40, 10, RGB565_BLACK);
      gfx->fillRoundRect(293, BAG_NAV_Y, 80, 40, 10, UI_WHITE);
      gfx->drawRoundRect(293, BAG_NAV_Y, 80, 40, 10, RGB565_BLACK);
      gfx->setTextColor(RGB565_BLACK);
      setSize(2);
      setCur(127, BAG_NAV_Y + 12); printT("<");
      setCur(327, BAG_NAV_Y + 12); printT(">");
    }
    gfx->fillRoundRect(183, BAG_NAV_Y, 100, 40, 10, UI_WHITE);
    gfx->drawRoundRect(183, BAG_NAV_Y, 100, 40, 10, RGB565_BLACK);
    gfx->setTextColor(RGB565_BLACK);
    setSize(2);
    setCur(centerX("BACK", 2), BAG_NAV_Y + 12);
    printT("BACK");
    char pg[16];
    snprintf(pg, sizeof(pg), "%u / %u", (unsigned)(bagListPage + 1), (unsigned)pages);
    setSize(1);
    setCur(centerX(pg, 1), 394);
    printT(pg);
    flushUI();
    return;
  }
  const char *msg = timeLeft(bagMsgUntil) ? bagMsg : "Tap an item to use it";
  setSize(1);
  gfx->setTextColor(timeLeft(bagMsgUntil) && !bagMsgGood ? UI_BAR_BAD : RGB565_BLACK);
  setCur(centerX(msg, 1), 87);
  printT(msg);
  // steiner
  for (int i = 0; i < BAG_ST_N; i++) {
    int x = BAG_ST_X0 + i * (BAG_ST_W + BAG_ST_GAP);
    uint8_t s = BAG_STONES[i];
    uint8_t cnt = pet.bagStones[s];
    gfx->fillRoundRect(x, BAG_ST_Y, BAG_ST_W, BAG_ST_H, 10, UI_WHITE);
    gfx->drawRoundRect(x, BAG_ST_Y, BAG_ST_W, BAG_ST_H, 10, RGB565_BLACK);
    gfx->fillCircle(x + BAG_ST_W / 2, BAG_ST_Y + 13, 8, stoneColor(s));
    gfx->drawCircle(x + BAG_ST_W / 2, BAG_ST_Y + 13, 8, RGB565_BLACK);
    gfx->setTextColor(RGB565_BLACK);
    setSize(1);
    setCur(x + (BAG_ST_W - textW(BAG_STONE_LBL[i], 1)) / 2, BAG_ST_Y + 26);
    printT(BAG_STONE_LBL[i]);
    char c[6];
    snprintf(c, sizeof(c), "x%u", cnt);
    setSize(2);
    setCur(x + (BAG_ST_W - textW(c, 2)) / 2, BAG_ST_Y + 38);
    printT(c);
  }
  // Rare Candy
  char cb[24];
  snprintf(cb, sizeof(cb), "RARE CANDY x%u", pet.bagCandy);
  gfx->fillRoundRect(93, BAG_CANDY_Y, 280, 40, 10, UI_WHITE);
  gfx->drawRoundRect(93, BAG_CANDY_Y, 280, 40, 10, RGB565_BLACK);
  gfx->setTextColor(RGB565_BLACK);
  setSize(2);
  setCur(centerX(cb, 2), BAG_CANDY_Y + 12);
  printT(cb);
  // TM/HM
  uint8_t list[40];
  uint8_t n = bagTmList(list, sizeof(list));
  uint8_t pages = n ? (uint8_t)((n + BAG_TM_ROWS - 1) / BAG_TM_ROWS) : 1;
  if (bagTmPage >= pages) bagTmPage = 0;
  if (!n) {
    setSize(2);
    setCur(centerX("No TMs yet", 2), BAG_TM_Y0 + 14);
    printT("No TMs yet");
    setSize(1);
    setCur(centerX("win them in ITEM HUNT", 1), BAG_TM_Y0 + 44);
    printT("win them in ITEM HUNT");
  }
  for (uint8_t r = 0; r < BAG_TM_ROWS; r++) {
    uint8_t idx = (uint8_t)(bagTmPage * BAG_TM_ROWS + r);
    if (idx >= n) break;
    uint8_t mv = list[idx];
    int y = BAG_TM_Y0 + r * BAG_TM_STEP;
    gfx->fillRoundRect(63, y, 340, BAG_TM_H, 10, UI_WHITE);
    gfx->drawRoundRect(63, y, 340, BAG_TM_H, 10, RGB565_BLACK);
    char lb[28];
    tmLabel(mv, lb, sizeof(lb));
    gfx->setTextColor(RGB565_BLACK);
    int ls = textW(lb, 2) > 236 ? 1 : 2;
    setSize(ls);
    setCur(73, y + (ls == 2 ? 12 : 16));
    printT(lb);
    // kan aktiv Pokémon lære den? (ekte Yellow-kompatibilitet)
    bool knows = false;
    for (int k = 0; k < 4; k++) if (pet.party[pet.active].moves[k] == mv) knows = true;
    const char *tag = knows ? "KNOWS" : pet.tmCompatible(mv) ? "OK" : "NO";
    uint16_t tc = knows ? UI_TRACK : pet.tmCompatible(mv) ? UI_BAR_OK : UI_TRACK;
    gfx->fillRoundRect(323, y + 8, 72, 24, 8, tc);
    gfx->setTextColor(RGB565_BLACK);
    setSize(textW(tag, 2) > 64 ? 1 : 2);
    setCur(323 + (72 - textW(tag, textW(tag, 2) > 64 ? 1 : 2)) / 2, y + (textW(tag, 2) > 64 ? 16 : 13));
    printT(tag);
  }
  // nav: <  CLOSE  >
  gfx->setTextColor(RGB565_BLACK);
  setSize(2);
  if (pages > 1) {
    gfx->fillRoundRect(93, BAG_NAV_Y, 80, 40, 10, UI_WHITE);
    gfx->drawRoundRect(93, BAG_NAV_Y, 80, 40, 10, RGB565_BLACK);
    gfx->fillRoundRect(293, BAG_NAV_Y, 80, 40, 10, UI_WHITE);
    gfx->drawRoundRect(293, BAG_NAV_Y, 80, 40, 10, RGB565_BLACK);
    setCur(93 + 34, BAG_NAV_Y + 12);
    printT("<");
    setCur(293 + 34, BAG_NAV_Y + 12);
    printT(">");
  }
  gfx->fillRoundRect(183, BAG_NAV_Y, 100, 40, 10, UI_WHITE);
  gfx->drawRoundRect(183, BAG_NAV_Y, 100, 40, 10, RGB565_BLACK);
  setCur(183 + (100 - textW("CLOSE", 2)) / 2, BAG_NAV_Y + 12);
  printT("CLOSE");
  if (pages > 1) {
    char pg[12];
    snprintf(pg, sizeof(pg), "%u/%u", bagTmPage + 1, pages);
    setSize(1);
    setCur(centerX(pg, 1), BAG_NAV_Y + 46);
    printT(pg);
  }
  flushUI();
}

void bagTap(int16_t x, int16_t y) {
  char m[44];
  if (y >= 54 && y < 88) {
    for (int i = 0; i < 3; i++) {
      int tx = 98 + i * 92;
      if (x >= tx && x < tx + 86) {
        bagTab = (uint8_t)i;
        bagListPage = 0;
        sfxPlay(SFX_TAP);
        return;
      }
    }
    return;
  }
  if (bagTab == 1 || bagTab == 2) {
    const int ROWS = 5;
    uint8_t total = (bagTab == 1) ? BALL_TYPE_COUNT : ING_COUNT;
    uint8_t pages = (uint8_t)((total + ROWS - 1) / ROWS);
    if (y >= BAG_NAV_Y && y < BAG_NAV_Y + 40) {
      if (x >= 183 && x < 283) {
        bagOpen = false;
        if (bagFromSettings) { bagFromSettings = false; settingsOpen = true; }
        sfxPlay(SFX_TAP);
        return;
      }
      if (pages > 1 && x >= 93 && x < 173) { bagListPage = (uint8_t)((bagListPage + pages - 1) % pages); sfxPlay(SFX_TAP); }
      if (pages > 1 && x >= 293 && x < 373) { bagListPage = (uint8_t)((bagListPage + 1) % pages); sfxPlay(SFX_TAP); }
    }
    return;
  }
  // steiner
  if (y >= BAG_ST_Y && y < BAG_ST_Y + BAG_ST_H) {
    for (int i = 0; i < BAG_ST_N; i++) {
      int bx = BAG_ST_X0 + i * (BAG_ST_W + BAG_ST_GAP);
      if (x < bx || x >= bx + BAG_ST_W) continue;
      uint8_t s = BAG_STONES[i];
      uint8_t r = pet.useStone(s);
      if (r == Pet::ITEM_OK) {
        snprintf(m, sizeof(m), "%s is evolving!", dexName(pet.prevSpeciesId));
        tpShowToast(m, 4000);
        bagOpen = false; bagFromSettings = false;  // vis utviklingen på hjemskjermen
        return;
      }
      if (r == Pet::ITEM_NONE) snprintf(m, sizeof(m), "No %s", stoneName(s));
      else if (r == Pet::ITEM_BUSY) snprintf(m, sizeof(m), "Not right now");
      else {
        int8_t slot = pet.partySlotForStone(s);
        if (slot >= 0 && slot != pet.active)
          snprintf(m, sizeof(m), "%s can: swap in PARTY", dexName(pet.party[slot].speciesId));
        else
          snprintf(m, sizeof(m), "Can't use on %s", activeName());
      }
      sfxPlay(SFX_DENY);
      bagSay(m);
      return;
    }
    return;
  }
  // Rare Candy
  if (y >= BAG_CANDY_Y && y < BAG_CANDY_Y + 40 && x >= 93 && x < 373) {
    uint16_t lv = pet.level();
    uint8_t r = pet.useCandy();
    if (r == Pet::ITEM_OK) {
      snprintf(m, sizeof(m), "%s grew to Lv %u!", activeName(), (unsigned)pet.level());
      if (pet.evolving() || pet.movePrompt()) {
        tpShowToast(m, 4000);
        bagOpen = false; bagFromSettings = false;  // evolusjon / nytt move vises på hjemskjermen
      } else {
        bagSay(m);
      }
      (void)lv;
      return;
    }
    sfxPlay(SFX_DENY);
    bagSay(r == Pet::ITEM_MAX ? "Already Lv 100" : r == Pet::ITEM_NONE ? "No Rare Candy" : "Not right now");
    return;
  }
  // TM/HM
  if (y >= BAG_TM_Y0 && y < BAG_TM_Y0 + BAG_TM_ROWS * BAG_TM_STEP && x >= 63 && x < 403) {
    uint8_t r0 = (uint8_t)((y - BAG_TM_Y0) / BAG_TM_STEP);
    if ((y - BAG_TM_Y0) % BAG_TM_STEP >= BAG_TM_H) return;
    uint8_t list[40];
    uint8_t n = bagTmList(list, sizeof(list));
    uint8_t idx = (uint8_t)(bagTmPage * BAG_TM_ROWS + r0);
    if (idx >= n) return;
    uint8_t mv = list[idx];
    uint8_t r = pet.teachTmFromBag(mv);
    if (r == Pet::ITEM_OK) {
      sfxPlay(SFX_LEVEL);
      if (pet.movePrompt()) {
        bagOpen = false; bagFromSettings = false;  // velg hvilket move som byttes ut (SKIP beholder TM-en)
        return;
      }
      snprintf(m, sizeof(m), "Learned %s!", moveDef(mv).name);
      bagSay(m);
      return;
    }
    sfxPlay(SFX_DENY);
    if (r == Pet::ITEM_CANT) snprintf(m, sizeof(m), "%s can't learn it", activeName());
    else if (r == Pet::ITEM_KNOWN) snprintf(m, sizeof(m), "Already knows %s", moveDef(mv).name);
    else snprintf(m, sizeof(m), "Not right now");
    bagSay(m);
    return;
  }
  // nav
  if (y >= BAG_NAV_Y && y < BAG_NAV_Y + 40) {
    uint8_t list[40];
    uint8_t n = bagTmList(list, sizeof(list));
    uint8_t pages = n ? (uint8_t)((n + BAG_TM_ROWS - 1) / BAG_TM_ROWS) : 1;
    if (x >= 183 && x < 283) {
      bagOpen = false;
      if (bagFromSettings) { bagFromSettings = false; settingsOpen = true; }
      sfxPlay(SFX_TAP);
      return;
    }
    if (pages > 1 && x >= 93 && x < 173) { bagTmPage = (uint8_t)((bagTmPage + pages - 1) % pages); sfxPlay(SFX_TAP); }
    if (pages > 1 && x >= 293 && x < 373) { bagTmPage = (uint8_t)((bagTmPage + 1) % pages); sfxPlay(SFX_TAP); }
  }
}

// ---------------- ITEM HUNT ----------------
// 9 skjulte bokser, ett item gjemt. 4 forsøk; tomme bokser sier WARM (ved siden av)
// eller COLD. Finner du det: 1 tilfeldig item (maks 1 per norsk kalenderdag).
static uint8_t huntPrize = 0, huntTries = 4, huntState = 0;  // 0 spiller, 1 vant, 2 tapte
static uint16_t huntOpened = 0;
static uint32_t huntEndAt = 0;
static uint8_t huntKind = 0, huntPayload = 0;
#define HUNT_X0 97
#define HUNT_Y0 112
#define HUNT_T 84
#define HUNT_GAP 10

static void huntNewRound() {
  huntPrize = (uint8_t)random(9);
  huntTries = 4;
  huntOpened = 0;
  huntState = 0;
  huntEndAt = 0;
}

void startHunt() {
  if (pet.isEgg() && !pet.isMysteryEgg()) return;
  if (!pet.dailyItemLeft()) { tpShowToast("Come back tomorrow!", 3500); return; }
  huntOpen = true;
  huntNewRound();
  wakeUI();
}

static void lootLabel(uint8_t kind, uint8_t payload, char *b, size_t n) {
  if (kind == Pet::LOOT_STONE) snprintf(b, n, "%s", stoneName(payload));
  else if (kind == Pet::LOOT_TM) tmLabel(payload, b, n);
  else if (kind == Pet::LOOT_CANDY) snprintf(b, n, "Rare Candy");
  else if (kind == Pet::LOOT_EGG) snprintf(b, n, payload == Pet::EGG_BOX ? "Mystery Egg -> Box!" : "Mystery Egg -> Party!");
  else snprintf(b, n, "?");
}

void huntTap(int16_t x, int16_t y) {
  if (huntState == 1) {  // vant: lukk etter et øyeblikk
    if (millis() - huntEndAt > 800) huntOpen = false;
    return;
  }
  if (huntState == 2) {  // tapte: prøv igjen (dagens item er ikke brukt)
    if (millis() - huntEndAt > 600) {
      if (y < 80) huntOpen = false;
      else huntNewRound();
    }
    return;
  }
  if (y < 80) { huntOpen = false; return; }  // toppkanten: avslutt
  int col = (x - HUNT_X0) / (HUNT_T + HUNT_GAP), row = (y - HUNT_Y0) / (HUNT_T + HUNT_GAP);
  if (x < HUNT_X0 || y < HUNT_Y0 || col > 2 || row > 2) return;
  if ((x - HUNT_X0) % (HUNT_T + HUNT_GAP) >= HUNT_T || (y - HUNT_Y0) % (HUNT_T + HUNT_GAP) >= HUNT_T) return;
  uint8_t i = (uint8_t)(row * 3 + col);
  if (huntOpened & (1u << i)) return;
  huntOpened |= (uint16_t)(1u << i);
  if (i == huntPrize) {
    if (pet.claimDailyItem(huntKind, huntPayload)) {
      huntState = 1;
      if (huntKind == Pet::LOOT_EGG)
        tpShowToast(huntPayload == Pet::EGG_BOX ? "Mystery Egg -> Box!" : "Mystery Egg -> Party!", 4500);
      sfxPlay(SFX_MEDAL);
    } else {
      huntState = 1;
      huntKind = 0;  // bagen full / allerede hentet
      sfxPlay(SFX_DENY);
    }
    huntEndAt = millis();
    return;
  }
  sfxPlay(SFX_TAP);
  if (--huntTries == 0) {
    huntState = 2;
    huntEndAt = millis();
    sfxPlay(SFX_DENY);
  }
}

void renderHunt() {
  gfx->fillScreen(RGB565_BLACK);
  fillBackdrop(UI_BG_DAY);
  gfx->setTextColor(RGB565_BLACK);
  setSize(3);
  setCur(centerX("ITEM HUNT", 3), 30);
  printT("ITEM HUNT");
  const char *sub = "Find the hidden item!";
  char sb[40];
  if (huntState == 1) {
    if (huntKind) {
      char l[28];
      lootLabel(huntKind, huntPayload, l, sizeof(l));
      if (huntKind == Pet::LOOT_EGG) snprintf(sb, sizeof(sb), "%s", l);
      else snprintf(sb, sizeof(sb), "You found: %s!", l);
    } else {
      snprintf(sb, sizeof(sb), "Bag is full!");
    }
    sub = sb;
    if (millis() - huntEndAt > 4000) { huntOpen = false; return; }
  } else if (huntState == 2) {
    sub = "So close! Tap to try again";
  }
  int ss = textW(sub, 2) > 330 ? 1 : 2;
  setSize(ss);
  setCur(centerX(sub, ss), ss == 2 ? 74 : 78);
  printT(sub);
  for (uint8_t i = 0; i < 9; i++) {
    int x = HUNT_X0 + (i % 3) * (HUNT_T + HUNT_GAP), y = HUNT_Y0 + (i / 3) * (HUNT_T + HUNT_GAP);
    bool open = (huntOpened & (1u << i)) || (huntState == 2 && i == huntPrize);
    if (!open) {
      gfx->fillRoundRect(x, y, HUNT_T, HUNT_T, 14, UI_WHITE);
      gfx->drawRoundRect(x, y, HUNT_T, HUNT_T, 14, RGB565_BLACK);
      gfx->setTextColor(RGB565_BLACK);
      setSize(4);
      setCur(x + (HUNT_T - textW("?", 4)) / 2, y + 26);
      printT("?");
    } else if (i == huntPrize) {
      gfx->fillRoundRect(x, y, HUNT_T, HUNT_T, 14, UI_BAR_WARN);
      gfx->drawRoundRect(x, y, HUNT_T, HUNT_T, 14, RGB565_BLACK);
      gfx->fillCircle(x + HUNT_T / 2, y + HUNT_T / 2, 22, UI_WHITE);
      gfx->fillArc(x + HUNT_T / 2, y + HUNT_T / 2, 22, 0, 180, 360, UI_BAR_BAD);
      gfx->drawCircle(x + HUNT_T / 2, y + HUNT_T / 2, 22, RGB565_BLACK);
      gfx->drawFastHLine(x + HUNT_T / 2 - 22, y + HUNT_T / 2, 44, RGB565_BLACK);
      gfx->fillCircle(x + HUNT_T / 2, y + HUNT_T / 2, 7, UI_WHITE);
      gfx->drawCircle(x + HUNT_T / 2, y + HUNT_T / 2, 7, RGB565_BLACK);
    } else {
      int pr = huntPrize / 3, pc = huntPrize % 3, r = i / 3, c = i % 3;
      bool warm = abs(pr - r) + abs(pc - c) == 1;
      gfx->fillRoundRect(x, y, HUNT_T, HUNT_T, 14, warm ? C565(0xff, 0xc8, 0x9a) : C565(0xc8, 0xdc, 0xf0));
      gfx->drawRoundRect(x, y, HUNT_T, HUNT_T, 14, RGB565_BLACK);
      const char *t = warm ? "WARM" : "COLD";
      gfx->setTextColor(RGB565_BLACK);
      setSize(2);
      setCur(x + (HUNT_T - textW(t, 2)) / 2, y + 34);
      printT(t);
    }
  }
  char tb[24];
  if (huntState == 0) snprintf(tb, sizeof(tb), "Tries left: %u", huntTries);
  else snprintf(tb, sizeof(tb), "%s", huntState == 1 ? "See you tomorrow!" : "Top edge = leave");
  gfx->setTextColor(RGB565_BLACK);
  setSize(2);
  setCur(centerX(tb, 2), 402);
  printT(tb);
  flushUI();
}

