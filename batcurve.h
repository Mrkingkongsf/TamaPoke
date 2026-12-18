#pragma once
#include <stdint.h>

// Bateria de una celda LiPo/Li-ion (cargada a 4,2 V, como configura el ejemplo de Waveshare): del
// voltaje en reposo al porcentaje, y cuando apagar para no descargarla a fondo. Logica pura, con
// tests en test/test_batcurve.cpp.

#define BAT_CUTOFF_MV 3300     // por debajo de esto (en descarga) el firmware guarda y apaga
#define BAT_CUTOFF_READS 3     // lecturas seguidas por debajo (ademas del tiempo, ver BatMonitor)
#define BAT_HW_CUTOFF_MV 3100  // respaldo en el PMU (AXP2101, de 2600 a 3300 en pasos de 100)

// Utladingskurve for en LiPo-celle under klokkas typiske last (~100 mA, skjerm på),
// (mV, %) fra høy til lav. Des. 2026: 4,15 V ≈ 100 %, 3,90 V ≈ 66 %, 3,75 V ≈ 36 %,
// 3,50 V ≈ 5 %, 3,30 V = 0 %. Den gamle kurven var hvilespenning uten last og
// viste altfor lite midt på (3,75 V = 25 %).
struct BatPoint { int16_t mv; uint8_t pct; };
static const BatPoint BAT_CURVE[] = {
  { 4150, 100 }, { 4100, 93 }, { 4050, 86 }, { 4000, 79 }, { 3950, 72 }, { 3900, 66 },
  { 3860, 58 }, { 3830, 51 }, { 3800, 45 }, { 3775, 40 }, { 3750, 36 }, { 3720, 30 },
  { 3690, 24 }, { 3650, 17 }, { 3600, 11 }, { 3550, 7 }, { 3500, 5 }, { 3400, 2 },
  { BAT_CUTOFF_MV, 0 },
};

// interpolacion lineal entre puntos; 100 por encima de 4,15 V y 0 en el apagado
inline int batPercentFromMv(int mv) {
  const int n = sizeof(BAT_CURVE) / sizeof(BAT_CURVE[0]);
  if (mv >= BAT_CURVE[0].mv) return 100;
  if (mv <= BAT_CURVE[n - 1].mv) return 0;
  for (int i = 1; i < n; i++) {
    if (mv >= BAT_CURVE[i].mv) {
      int dmv = BAT_CURVE[i - 1].mv - BAT_CURVE[i].mv, dp = BAT_CURVE[i - 1].pct - BAT_CURVE[i].pct;
      return BAT_CURVE[i].pct + (mv - BAT_CURVE[i].mv) * dp / dmv;
    }
  }
  return 0;
}

// SpotPear 1.28 AI Ball (no PMU): raw 12-bit ADC on GPIO1 at 12 dB, through a
// divider whose ratio isn't documented. Table and interpolation copied from
// XiaoZhi (78/xiaozhi-esp32 boards/spotpear/sp-esp32-s3-1.28-box/power_manager.h).
struct BatRawPoint { int16_t raw; uint8_t pct; };
static const BatRawPoint BALL_BAT_RAW[] = {
  { 1980, 0 }, { 2081, 20 }, { 2163, 40 }, { 2250, 60 }, { 2340, 80 }, { 2480, 100 },
};
inline int ballBatPercentFromRaw(int raw) {
  const int n = sizeof(BALL_BAT_RAW) / sizeof(BALL_BAT_RAW[0]);
  if (raw <= BALL_BAT_RAW[0].raw) return 0;
  if (raw >= BALL_BAT_RAW[n - 1].raw) return 100;
  for (int i = 1; i < n; i++) {
    if (raw < BALL_BAT_RAW[i].raw) {
      int dr = BALL_BAT_RAW[i].raw - BALL_BAT_RAW[i - 1].raw, dp = BALL_BAT_RAW[i].pct - BALL_BAT_RAW[i - 1].pct;
      return BALL_BAT_RAW[i - 1].pct + (raw - BALL_BAT_RAW[i - 1].raw) * dp / dr;
    }
  }
  return 100;
}

// Suaviza la tension (media movil exponencial, 1/4 por lectura), hace que el porcentaje mostrado solo
// baje mientras dura la descarga (el pico de carga justo tras desenchufar, o un bache por carga, no lo
// suben ni lo hacen bailar) y decide el apagado: la tension suavizada tiene que estar bajo el limite
// durante BAT_CUTOFF_MS seguidos (y al menos BAT_CUTOFF_READS lecturas), no solo unas lecturas.
#define BAT_CUTOFF_MS 30000UL
#define BAT_BOOT_GRACE_MS 30000UL  // tras arrancar no se apaga: la primera tension aun no dice nada

struct BatMonitor {
  int smoothMv = 0;
  int pct = -1;            // ultimo porcentaje mostrado (-1 = aun sin lectura)
  uint32_t lowSince = 0;
  uint8_t lowReads = 0;

  void reset() { smoothMv = 0; pct = -1; lowSince = 0; lowReads = 0; }
  // limite superior del porcentaje al empezar la descarga (el que mostraba el PMU)
  void seed(int p) { if (pct < 0 && p >= 0) pct = p; }
  // Una lectura en descarga (sin USB ni carga). Devuelve el porcentaje, -1 si no hubo lectura.
  int sample(int mv, uint32_t now) {
    if (mv <= 0) { lowReads = 0; lowSince = 0; return -1; }
    smoothMv = smoothMv ? smoothMv + (mv - smoothMv) / 4 : mv;
    if (smoothMv < BAT_CUTOFF_MV) {
      if (!lowReads) lowSince = now ? now : 1;
      if (lowReads < 255) lowReads++;
    } else {
      lowReads = 0;
      lowSince = 0;
    }
    int c = batPercentFromMv(smoothMv);
    if (pct < 0 || c < pct) pct = c;
    return pct;
  }
  bool shutdownNeeded(uint32_t now) const {
    return now >= BAT_BOOT_GRACE_MS && lowReads >= BAT_CUTOFF_READS && now - lowSince >= BAT_CUTOFF_MS;
  }
};

// Key for screens that are only repainted when something visible changes (the
// clock/settings screen): changes with the shown percentage and the charging
// state, and differs for "no battery" (-1). Pure, tested in test_batcurve.cpp.
inline uint32_t batGaugeKey(int pct, bool charging) {
  uint32_t p = pct < 0 ? 0u : (uint32_t)(pct > 100 ? 100 : pct) + 1u;
  return (p << 1) | (charging ? 1u : 0u);
}

// Shown battery percentage for every power state (discharging, USB, charging). The
// voltage is smoothed with an EMA that is never reset by a short USB/charge flicker;
// the shown value only moves once the smoothed value is BAT_GAUGE_HYST points away,
// on battery it only goes down, and on USB/charging it climbs at most one point per
// BAT_GAUGE_RISE_MS. Pure logic, tested in test/test_batcurve.cpp.
#define BAT_GAUGE_HYST 3
#define BAT_GAUGE_RISE_MS 45000UL
// Des. 2026 (Anders: «batteri% dropper veldig når jeg kobler ut laderen»):
// Under aktiv lading ligger terminalspenningen I_lading * R_indre over cellens
// egentlige spenning. Den ble lest gjennom utladingskurven -> for høy % på lader og
// et stup når laderen ble tatt ut. Nå:
//  - aktiv lading: trekk fra BAT_CHARGE_COMP_MV (CC-fasen); i CV-fasen nær 4,2 V faller
//    strømmen, så kompensasjonen avtar mot BAT_CHARGE_COMP_CV_MV ved 4,20 V
//  - under lading vises maks 99 %; 100 % først når PMU-en sier ferdig (USB inne, ikke lading)
//  - nedover går visningen maks 1 % per BAT_GAUGE_FALL_MS (ingen stup ved utplugging
//    eller korte spenningsdipp), unntatt ved virkelig lav spenning (< BAT_GAUGE_LOW_MV)
#define BAT_CHARGE_COMP_MV 160
#define BAT_CHARGE_COMP_CV_MV 60
#define BAT_GAUGE_FALL_MS 25000UL
#define BAT_GAUGE_LOW_MV 3400

inline int batChargeCompMv(int mv) {
  if (mv <= 4100) return BAT_CHARGE_COMP_MV;
  if (mv >= 4200) return BAT_CHARGE_COMP_CV_MV;
  return BAT_CHARGE_COMP_MV - (mv - 4100) * (BAT_CHARGE_COMP_MV - BAT_CHARGE_COMP_CV_MV) / 100;
}

struct BatGauge {
  int32_t smoothMv16 = 0;  // smoothed (compensated) voltage x16 (sub-mV precision for the EMA)
  int shown = -1;          // percentage on screen (-1 = no reading yet)
  uint32_t lastRise = 0, lastFall = 0;

  void reset() { smoothMv16 = 0; shown = -1; lastRise = 0; lastFall = 0; }
  int smoothMv() const { return (int)(smoothMv16 / 16); }
  // mv: measured cell voltage; external: USB present or charging; charging: the PMU
  // reports active charging (CC/CV). USB in and not charging = charge done.
  int sample(int mv, bool external, uint32_t now, bool charging = false) {
    if (mv <= 0) return shown;
    int eff = charging ? mv - batChargeCompMv(mv) : mv;  // ekte cellespenning under lading
    int32_t m16 = (int32_t)eff * 16;
    smoothMv16 = smoothMv16 ? smoothMv16 + (m16 - smoothMv16) / 8 : m16;
    int c = batPercentFromMv(smoothMv());
    if (charging && c > 99) c = 99;  // 100 % først når ladingen er ferdig
    if (shown < 0) { shown = c; lastRise = lastFall = now; return shown; }
    bool reallyLow = !external && smoothMv() < BAT_GAUGE_LOW_MV;
    if (reallyLow && c < shown) {
      shown = c;  // virkelig lavt: vis det med en gang (0 = cutoff)
    } else if (c <= shown - BAT_GAUGE_HYST) {
      if (now - lastFall >= BAT_GAUGE_FALL_MS) { shown--; lastFall = now; }  // mykt nedover
    } else if (external && c >= shown + BAT_GAUGE_HYST && now - lastRise >= BAT_GAUGE_RISE_MS) {
      shown++;
      lastRise = now;
    } else if (external && !charging && c == 100 && shown >= 97 && now - lastRise >= BAT_GAUGE_RISE_MS) {
      shown++;  // ferdigladet: kryp de siste prosentene opp til 100
      if (shown > 100) shown = 100;
      lastRise = now;
    }
    if (charging && shown > 99) shown = 99;
    if (!external) lastRise = now;  // after plugging in, wait a full step before rising
    if (c > shown - BAT_GAUGE_HYST) lastFall = now;  // a fall step only after a sustained gap
    return shown;
  }
};

