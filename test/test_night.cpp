// Døgnrytme: Pokémon-en sover automatisk KUN 23:00-07:59 norsk tid (Europe/Oslo).
#include "framework.h"
#include "shim/Arduino.h"
#include "../pet.h"
#include "../clockzone.h"

static void hatch(Pet &p) {
  mockNvsReset();
  mockSetMillis(0);
  p.begin();
  p.chooseStarter(4);
  p.eggTap(); p.eggTap(); p.eggTap();
  p.energy = 90; p.joy = 90; p.fullness = 90; p.hygiene = 90;
}

// desember: Oslo = UTC+1
static uint32_t oslo(int h, int m) { return clockCivilEpoch(2026, 12, 17, h - 1, m, 0); }

TEST(night, vinduet_er_23_til_08) {
  CHECK(!isNightHour(22));
  CHECK(isNightHour(23));
  CHECK(isNightHour(0));
  CHECK(isNightHour(7));
  CHECK(!isNightHour(8));
  CHECK(!isNightHour(12));
}

TEST(night, sovner_ikke_automatisk_pa_dagtid) {
  CHECK(clockZoneSet("CET-1CEST,M3.5.0,M10.5.0/3"));
  Pet p;
  hatch(p);
  for (int h : { 8, 12, 17, 22 }) {
    p.setClock(oslo(h, 30));
    p.nightCheck(true);
    CHECK_MSG(!p.sleeping, "ingen automatisk søvn på dagtid");
  }
}

TEST(night, sovner_kl_23_og_vakner_kl_08) {
  CHECK(clockZoneSet("CET-1CEST,M3.5.0,M10.5.0/3"));
  Pet p;
  hatch(p);
  p.setClock(oslo(22, 59));
  p.nightCheck(true);
  CHECK(!p.sleeping);
  p.setClock(oslo(23, 1));
  p.nightCheck(false);
  CHECK_MSG(!p.sleeping, "venter til ingen meny er åpen");
  p.nightCheck(true);
  CHECK_MSG(p.sleeping && p.nightSleep, "sover om natta");
  p.syncClock(oslo(23, 1) + 9 * 3600);  // 08:01 neste morgen
  p.nightCheck(true);
  CHECK_MSG(!p.sleeping, "våkner av seg selv kl. 08");
}
