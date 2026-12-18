#include "framework.h"
#include "../batcurve.h"

TEST(batcurve, extremos) {
  CHECK_EQ(batPercentFromMv(4300), 100);
  CHECK_EQ(batPercentFromMv(4200), 100);
  CHECK_EQ(batPercentFromMv(4150), 100);
  CHECK_EQ(batPercentFromMv(BAT_CUTOFF_MV), 0);
  CHECK_EQ(batPercentFromMv(3000), 0);
  CHECK_EQ(batPercentFromMv(3830), 51);
}

TEST(batcurve, es_monotona_y_cubre_todo_el_rango) {
  int prev = 100;
  for (int mv = 4200; mv >= BAT_CUTOFF_MV; mv--) {
    int p = batPercentFromMv(mv);
    CHECK(p <= prev);
    CHECK(p >= 0 && p <= 100);
    prev = p;
  }
  CHECK_EQ(batPercentFromMv(3670), 20);  // mellom (3650, 17) og (3690, 24)
}

// lecturas cada 2 s desde t0 con la misma tension; devuelve si hay que apagar al final
static bool lowFor(BatMonitor &m, int mv, uint32_t t0, uint32_t ms) {
  bool r = false;
  for (uint32_t t = t0; t <= t0 + ms; t += 2000) { m.sample(mv, t); r = m.shutdownNeeded(t); }
  return r;
}

TEST(batcurve, el_apagado_exige_tension_baja_sostenida) {
  BatMonitor m;
  CHECK(!lowFor(m, 3250, 100000, 20000));  // 20 s no bastan
  CHECK(lowFor(m, 3250, 120000, 12000));   // 30+ s seguidos si
}

TEST(batcurve, un_bache_por_carga_no_apaga) {
  BatMonitor m;
  for (uint32_t t = 100000; t < 130000; t += 2000) m.sample(3700, t);
  // una carga larga (sonido, radio) hunde la tension 20 s por debajo del limite y se recupera
  CHECK(!lowFor(m, 3200, 130000, 20000));
  m.sample(3700, 152000); m.sample(3700, 154000); m.sample(3700, 156000); m.sample(3700, 158000);
  CHECK(!m.shutdownNeeded(160000));
}

TEST(batcurve, tras_arrancar_no_apaga) {
  BatMonitor m;
  for (uint32_t t = 0; t <= 20000; t += 2000) m.sample(3200, t);
  CHECK(!m.shutdownNeeded(20000));
  CHECK(!m.shutdownNeeded(BAT_BOOT_GRACE_MS - 1));
  for (uint32_t t = 22000; t <= 60000; t += 2000) m.sample(3200, t);
  CHECK(m.shutdownNeeded(60000));
}

TEST(batcurve, una_lectura_fallida_corta_la_cuenta) {
  BatMonitor m;
  lowFor(m, 3250, 100000, 24000);
  CHECK_EQ(m.sample(0, 126000), -1);
  CHECK(!m.shutdownNeeded(128000));
  CHECK(!lowFor(m, 3250, 128000, 20000));
}

TEST(batcurve, el_porcentaje_solo_baja_en_descarga) {
  BatMonitor m;
  m.seed(60);                              // el PMU decia 60 al desenchufar
  CHECK_EQ(m.sample(4100, 1000), 60);      // la tension inflada por la carga no lo sube
  int a = 60;
  for (uint32_t t = 3000; t < 23000; t += 2000) a = m.sample(3700, t);  // la tension baja de verdad
  CHECK(a < 60 && a > 10);
  int b = m.sample(4000, 5000);            // un repunte tampoco lo sube
  CHECK_EQ(b, a);
  CHECK_EQ(m.sample(3840, 7000) <= a, true);
}

TEST(batcurve, sin_semilla_arranca_en_la_curva) {
  BatMonitor m;
  CHECK_EQ(m.sample(3830, 1000), 51);
  m.reset();
  CHECK_EQ(m.pct, -1);
}

// SpotPear 1.28 AI Ball: XiaoZhi's raw-ADC table (GPIO1, 12 dB, 12 bit), linear in between
TEST(batcurve, bola_tabla_adc_de_xiaozhi) {
  CHECK_EQ(ballBatPercentFromRaw(0), 0);
  CHECK_EQ(ballBatPercentFromRaw(1979), 0);
  CHECK_EQ(ballBatPercentFromRaw(1980), 0);
  CHECK_EQ(ballBatPercentFromRaw(2081), 20);
  CHECK_EQ(ballBatPercentFromRaw(2163), 40);
  CHECK_EQ(ballBatPercentFromRaw(2250), 60);
  CHECK_EQ(ballBatPercentFromRaw(2340), 80);
  CHECK_EQ(ballBatPercentFromRaw(2385), 86);  // measured on the ball while charging
  CHECK_EQ(ballBatPercentFromRaw(2480), 100);
  CHECK_EQ(ballBatPercentFromRaw(4095), 100);
}

TEST(batcurve, bola_tabla_adc_monotona) {
  int prev = 0;
  for (int raw = 1900; raw <= 2600; raw++) {
    int p = ballBatPercentFromRaw(raw);
    CHECK(p >= prev);
    CHECK(p >= 0 && p <= 100);
    prev = p;
  }
}

TEST(batcurve, clave_del_indicador_cambia_con_porcentaje_y_carga) {
  CHECK_EQ(batGaugeKey(50, false), batGaugeKey(50, false));
  CHECK(batGaugeKey(50, false) != batGaugeKey(51, false));
  CHECK(batGaugeKey(50, false) != batGaugeKey(50, true));
  CHECK(batGaugeKey(-1, false) != batGaugeKey(0, false));  // sin bateria != 0 %
  CHECK_EQ(batGaugeKey(150, true), batGaugeKey(100, true));  // se muestra como maximo 100
  // every shown percentage (with and without charging) has its own key
  for (int a = 0; a <= 100; a++)
    for (int b = a + 1; b <= 100; b++) CHECK(batGaugeKey(a, false) != batGaugeKey(b, false));
}


TEST(batcurve, indicador_no_baila_con_ruido_ni_con_parpadeo_usb) {
  BatGauge g;
  uint32_t t = 1000;
  CHECK_EQ(g.sample(3840, false, t), 53);
  // +-40 mV of load noise on the steep part of the curve does not move it
  for (int i = 0; i < 200; i++) {
    t += 2000;
    int p = g.sample(i % 2 ? 3880 : 3800, false, t);
    CHECK(p >= 50 && p <= 53);
  }
  // a short USB flicker does not reset the filter or make it jump
  t += 2000;
  int before = g.shown;
  CHECK_EQ(g.sample(3845, true, t), before);
  t += 2000;
  CHECK_EQ(g.sample(3840, false, t), before);
}

TEST(batcurve, indicador_sube_despacio_cargando_y_baja_en_descarga) {
  BatGauge g;
  uint32_t t = 1000;
  g.sample(3800, false, t);  // 40 %
  int start = g.shown;
  // charger on: terminal voltage jumps, but the shown value climbs one point per step
  for (int i = 0; i < 30; i++) { t += 2000; g.sample(4000, true, t); }
  CHECK(g.shown <= start + 2);
  for (int i = 0; i < 200; i++) { t += 2000; g.sample(4000, true, t); }
  CHECK(g.shown > start + 5);
  CHECK(g.shown <= 78);
  // on battery it never goes up
  int top = g.shown;
  for (int i = 0; i < 50; i++) { t += 2000; CHECK(g.sample(4150, false, t) <= top); }
  for (int i = 0; i < 1000; i++) { t += 2000; g.sample(3700, false, t); }
  CHECK(g.shown <= 28);
  for (int i = 0; i < 100; i++) { t += 2000; g.sample(3200, false, t); }
  CHECK_EQ(g.shown, 0);
}


// ---- des. 2026: lading, utplugging uten stup, ny kurve ----
TEST(batcurve, kurve_stemmer_med_lipo_under_last) {
  CHECK_EQ(batPercentFromMv(4150), 100);
  int a = batPercentFromMv(3900); CHECK(a >= 65 && a <= 70);
  int b = batPercentFromMv(3750); CHECK(b >= 35 && b <= 40);
  CHECK_EQ(batPercentFromMv(3500), 5);
  CHECK_EQ(batPercentFromMv(3300), 0);
}

TEST(batcurve, ladespenning_kompenseres_under_aktiv_lading) {
  CHECK_EQ(batChargeCompMv(3900), BAT_CHARGE_COMP_MV);
  CHECK_EQ(batChargeCompMv(4200), BAT_CHARGE_COMP_CV_MV);
  BatGauge g;
  // 4,01 V på klemmene mens den lader ~ 3,85 V i cellen: ikke 80 %, men ~56 %
  int p = g.sample(4010, true, 1000, true);
  CHECK(p >= 52 && p <= 60);
  // uten lading (bare USB, ferdig) brukes spenningen som den er
  BatGauge h;
  CHECK(h.sample(4010, true, 1000, false) >= 79);
}

TEST(batcurve, under_lading_maks_99_og_100_naar_ferdig) {
  BatGauge g;
  uint32_t t = 1000;
  for (int i = 0; i < 2000; i++) { t += 2000; g.sample(4200, true, t, true); }
  CHECK(g.shown <= 99);
  // PMU: ferdigladet (USB inne, ikke lading), cellen hviler på ~4,19 V
  for (int i = 0; i < 200; i++) { t += 2000; g.sample(4190, true, t, false); }
  CHECK_EQ(g.shown, 100);
}

TEST(batcurve, utplugging_gir_ikke_stup) {
  BatGauge g;
  uint32_t t = 1000;
  // lang lading i CC-fasen: klemmespenning 4,05 V
  for (int i = 0; i < 600; i++) { t += 2000; g.sample(4050, true, t, true); }
  int before = g.shown;
  CHECK(before >= 60 && before <= 70);
  // laderen ut: cellen viser ~3,90 V, med skjerm/WiFi-dipp ned til 3,82 V
  for (int i = 0; i < 15; i++) {  // 30 s
    t += 2000;
    int p = g.sample(i % 5 == 0 ? 3820 : 3900, false, t);
    CHECK(p >= before - 2);
  }
  // også om spenningen virkelig er lavere, går det mykt: maks 1 % per 25 s
  int start = g.shown;
  for (int i = 0; i < 30; i++) { t += 2000; g.sample(3750, false, t); }  // 60 s
  CHECK(g.shown >= start - 3);
  CHECK(g.shown < start + 1);
}

TEST(batcurve, virkelig_lav_spenning_vises_straks) {
  BatGauge g;
  uint32_t t = 1000;
  g.sample(3700, false, t);
  for (int i = 0; i < 40; i++) { t += 2000; g.sample(3350, false, t); }
  CHECK(g.shown <= 2);
}
