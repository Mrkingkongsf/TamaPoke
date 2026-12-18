#pragma once
#include <stdint.h>
#include "battle.h"
#include "trade_proto.h"

void linkBegin();
void linkEnd();
void linkTick(uint32_t now, Pet &p);
bool linkSearching();
bool linkActive();
void linkSendMove(uint8_t choice);   // this turn's action: move 0-3 or switch 6-8
void linkSendSwitch(uint8_t slot);   // forced replacement after a KO
void linkLeave();                    // forfeit/leave: tells the peer, ends the link
void linkStartSearch(Pet &p);

// ---- Link Trade (trade_proto.h: to-fase bekreftelse med journal) ----
void tradeOpen(Pet &p);                  // radio på; fortsetter et uferdig bytte (DOUBT)
void tradeOffer(Pet &p, uint8_t slot);   // tilby party-slot
bool tradeConfirm();                     // bekreft byttet (kan ikke angres etterpå)
bool tradeCancel();                      // avbryt (bare før egen bekreftelse)
void tradeClose();                       // forlat skjermen (radio av, journal beholdes)
bool tradeBusy();
const TradeSession *tradeSession();      // for UI (nullptr når lukket)
// kompatibilitet med eldre kall
void tradeStartSearch(Pet &p);
void tradePickSlot(Pet &p, uint8_t slot);
// hjelpere (brukes også i tester)
void tradeMonToWire(TradeMonWire &w, const Mon &m);
Mon tradeMonFromWire(const TradeMonWire &w);
bool tradeSameMon(const Mon &m, const TradeMonWire &w);
// utfører byttet på Pet (idempotent); brukes av radio-laget
void tradeApplyCommit(Pet &p, uint8_t slot, const TradeMonWire &mine, const TradeMonWire &theirs);

