#include "trade_proto.h"

uint32_t tradeKey(uint32_t a, uint32_t b) {
  uint32_t lo = a < b ? a : b, hi = a < b ? b : a;
  uint32_t h = 2166136261u;
  for (int i = 0; i < 4; i++) { h ^= (lo >> (8 * i)) & 0xFF; h *= 16777619u; }
  for (int i = 0; i < 4; i++) { h ^= (hi >> (8 * i)) & 0xFF; h *= 16777619u; }
  return h ? h : 1u;
}

uint8_t tradeSum(const uint8_t *p, int n) {
  uint8_t s = 0xA7;
  for (int i = 0; i < n; i++) s = (uint8_t)((s << 1 | s >> 7) ^ p[i]);
  return s;
}

bool TradeSession::committedKey(uint32_t k) const {
  if (!k) return false;
  for (int i = 0; i < TRADE_LOG; i++)
    if (j_.committed[i] == k) return true;
  return false;
}

void TradeSession::open(uint32_t now) {
  TradeJournal j;
  memset(&j, 0, sizeof(j));
  if (io_.loadJournal(j) && j.ver == TRADE_VER) j_ = j;
  else { memset(&j_, 0, sizeof(j_)); j_.ver = TRADE_VER; }
  reason_ = TR_NONE;
  havePeerMon_ = peerEcho_ = peerConfirmed_ = false;
  havePeer_ = false;
  lastHeard_ = now;
  if (j_.inDoubt) {
    myNonce_ = j_.myNonce;
    peerNonce_ = j_.peerNonce;
    key_ = j_.key;
    slot_ = j_.slot;
    myMon_ = j_.myMon;
    peerMon_ = j_.peerMon;
    havePeerMon_ = true;
    memcpy(peer_, j_.peerMac, 6);
    havePeer_ = true;
    enter(TS_DOUBT, now);
  } else {
    myNonce_ = peerNonce_ = key_ = 0;
    enter(TS_PICK, now);
  }
}

void TradeSession::close() {
  // trygt å forlate: før CONFIRM avbrytes byttet; etter CONFIRM ligger journalen
  // igjen og byttet fullføres neste gang Trade åpnes
  if (st_ == TS_OFFER || st_ == TS_REVIEW) abortLocal(TR_USER, true);
  st_ = TS_IDLE;
}

void TradeSession::sendPkt(uint8_t cmd, uint32_t mine, uint32_t theirs, uint32_t key,
                           const uint8_t *mac) {
  TradePkt p;
  memset(&p, 0, sizeof(p));
  p.magic = TRADE_MAGIC;
  p.cmd = cmd;
  p.ver = TRADE_VER;
  p.slot = slot_;
  p.myNonce = mine;
  p.peerNonce = theirs;
  p.key = key;
  if (cmd == TC_OFFER) p.mon = myMon_;
  p.sum = tradeSum((const uint8_t *)&p, (int)sizeof(p) - 1);
  io_.send(mac, (const uint8_t *)&p, (int)sizeof(p));
}

void TradeSession::sendOffer() {
  sendPkt(TC_OFFER, myNonce_, havePeerMon_ ? peerNonce_ : 0, 0, havePeer_ ? peer_ : nullptr);
}

void TradeSession::sendConfirm(uint32_t mine, uint32_t theirs, uint32_t key) {
  sendPkt(TC_CONFIRM, mine, theirs, key, havePeer_ ? peer_ : nullptr);
}

bool TradeSession::offer(uint8_t slot, const TradeMonWire &mon, uint32_t nonce, uint32_t now) {
  if (st_ != TS_PICK && st_ != TS_OFFER && st_ != TS_REVIEW && st_ != TS_ABORTED) return false;
  if (mon.species < 1) return false;
  if (st_ == TS_ABORTED) { havePeerMon_ = false; havePeer_ = false; }
  myNonce_ = nonce ? nonce : 0x5EED1234u;
  slot_ = slot;
  myMon_ = mon;
  peerEcho_ = false;      // motparten må se det nye tilbudet før noen kan bekrefte
  peerConfirmed_ = false;
  reason_ = TR_NONE;
  lastHeard_ = now;
  enter(TS_OFFER, now);
  sendOffer();
  nextSend_ = now + TRADE_RESEND_MS;
  return true;
}

bool TradeSession::confirm(uint32_t now) {
  if (st_ != TS_REVIEW || !havePeerMon_ || !peerEcho_) return false;
  key_ = tradeKey(myNonce_, peerNonce_);
  // journal FØR første CONFIRM: ellers kunne et strømbrudd etterlate motparten
  // med et fullført bytte mens vi fortsatt har vår Pokémon (duplikat)
  j_.ver = TRADE_VER;
  j_.inDoubt = 1;
  j_.slot = slot_;
  memcpy(j_.peerMac, peer_, 6);
  j_.key = key_;
  j_.myNonce = myNonce_;
  j_.peerNonce = peerNonce_;
  j_.myMon = myMon_;
  j_.peerMon = peerMon_;
  io_.saveJournal(j_);
  enter(TS_CONFIRM, now);
  sendConfirm(myNonce_, peerNonce_, key_);
  nextSend_ = now + TRADE_RESEND_MS;
  return true;
}

bool TradeSession::cancel(uint32_t now) {
  (void)now;
  if (!canCancel()) return false;
  abortLocal(TR_USER, st_ != TS_PICK);
  return true;
}

void TradeSession::abortLocal(TradeReason r, bool tellPeer) {
  if (tellPeer && myNonce_) {
    for (int i = 0; i < 3; i++) sendPkt(TC_ABORT, myNonce_, peerNonce_, 0, havePeer_ ? peer_ : nullptr);
  }
  if (j_.inDoubt) {       // bare lov når motparten selv har avbrutt (se regel 4)
    j_.inDoubt = 0;
    io_.saveJournal(j_);
  }
  myNonce_ = 0;           // noncen kastes: denne K kan aldri bli bekreftet
  key_ = 0;
  peerConfirmed_ = false;
  peerEcho_ = false;
  reason_ = r;
  st_ = TS_ABORTED;
}

void TradeSession::doCommit(uint32_t now, uint8_t slot, const TradeMonWire &mine,
                            const TradeMonWire &theirs, uint32_t key) {
  io_.commit(slot, mine, theirs);
  if (!committedKey(key)) {
    j_.committed[j_.logPos % TRADE_LOG] = key;
    j_.logPos = (uint8_t)((j_.logPos + 1) % TRADE_LOG);
  }
  j_.inDoubt = 0;
  io_.saveJournal(j_);
  key_ = key;
  enter(TS_DONE, now);
  lingerUntil_ = now + TRADE_LINGER_MS;
}

void TradeSession::onPacket(const uint8_t *mac, const uint8_t *data, int len, uint32_t now) {
  if (st_ == TS_IDLE || !data || len < (int)sizeof(TradePkt)) return;
  TradePkt p;
  memcpy(&p, data, sizeof(p));
  if (p.magic != TRADE_MAGIC || p.ver != TRADE_VER) return;
  if (p.sum != tradeSum((const uint8_t *)&p, (int)sizeof(p) - 1)) return;
  bool fromPeer = havePeer_ && mac && memcmp(mac, peer_, 6) == 0;

  if (p.cmd == TC_CONFIRM) {
    uint32_t k = tradeKey(p.myNonce, p.peerNonce);
    if (p.key != k || !p.myNonce || !p.peerNonce) return;
    if (fromPeer) lastHeard_ = now;
    // a) allerede fullført: bekreft igjen (motparten committer da også)
    if (committedKey(k)) {
      if (st_ == TS_DOUBT && k == key_) { doCommit(now, slot_, myMon_, peerMon_, k); return; }
      if (st_ == TS_DONE && k == key_) return;  // sender CONFIRM periodisk uansett
      if ((int32_t)(now - lastReply_) >= (int32_t)TRADE_RESEND_MS) {  // ingen ping-pong-flom
        lastReply_ = now;
        sendPkt(TC_CONFIRM, p.peerNonce, p.myNonce, k, mac);
      }
      return;
    }
    // b) vi har også bekreftet K: begge har bekreftet -> commit
    if ((st_ == TS_CONFIRM || st_ == TS_DOUBT) && k == key_) {
      doCommit(now, slot_, myMon_, peerMon_, k);
      sendConfirm(myNonce_ ? myNonce_ : j_.myNonce, peerNonce_, k);
      return;
    }
    // c) motparten bekreftet vårt nåværende tilbud mens vi fortsatt vurderer
    if ((st_ == TS_REVIEW || st_ == TS_OFFER) && p.peerNonce == myNonce_ && myNonce_ &&
        havePeerMon_ && p.myNonce == peerNonce_) {
      peerConfirmed_ = true;
      peerEcho_ = true;
      if (st_ == TS_OFFER) enter(TS_REVIEW, now);
      return;
    }
    // d) ukjent K. Svar ABORT bare når K bygger på en nonce vi har kastet: da
    //    kan vi aldri bekrefte K. Bygger K på vår levende nonce, svarer vi ikke
    //    (ingen løfter gis), og motparten prøver igjen.
    if (myNonce_ && p.peerNonce == myNonce_) return;
    if ((int32_t)(now - lastReply_) >= (int32_t)TRADE_RESEND_MS / 2) {
      lastReply_ = now;
      sendPkt(TC_ABORT, p.peerNonce, p.myNonce, k, mac);
    }
    return;
  }

  if (p.cmd == TC_ABORT) {
    // p.myNonce = avsenders nonce, p.peerNonce = vår nonce (slik avsenderen kjente den)
    if (st_ == TS_DOUBT || st_ == TS_CONFIRM) {
      bool match = p.myNonce == peerNonce_ && (p.peerNonce == myNonce_ || p.peerNonce == 0);
      if (match) abortLocal(st_ == TS_DOUBT ? TR_OLD_CANCELLED : TR_PEER_CANCEL, false);
      return;
    }
    if ((st_ == TS_OFFER || st_ == TS_REVIEW) && havePeerMon_ && p.myNonce == peerNonce_) {
      abortLocal(TR_PEER_CANCEL, false);
    }
    return;
  }

  if (p.cmd == TC_OFFER) {
    if (p.mon.species < 1 || !p.myNonce) return;
    if (st_ != TS_OFFER && st_ != TS_REVIEW && st_ != TS_CONFIRM) return;
    if (!havePeer_) {
      if (st_ == TS_CONFIRM) return;
      memcpy(peer_, mac, 6);
      havePeer_ = true;
      fromPeer = true;
    }
    if (!fromPeer) return;  // en tredje klokke: ignorer
    lastHeard_ = now;
    bool newOffer = !havePeerMon_ || p.myNonce != peerNonce_;
    // Etter egen CONFIRM trekkes den aldri tilbake på grunn av et OFFER (det kan
    // vere en forsinket, gammel pakke). Har motparten valgt på nytt, svarer den
    // ABORT på vår CONFIRM, og først da avbryter vi.
    if (st_ == TS_CONFIRM) return;
    if (newOffer) {
      peerNonce_ = p.myNonce;
      peerMon_ = p.mon;
      peerMon_.nick[sizeof(peerMon_.nick) - 1] = 0;
      havePeerMon_ = true;
      peerConfirmed_ = false;
      nextSend_ = now;  // svar med en gang så motparten får ekko
    }
    peerEcho_ = (p.peerNonce == myNonce_);
    if (st_ == TS_OFFER && peerEcho_) enter(TS_REVIEW, now);
    else if (st_ == TS_REVIEW && !peerEcho_) st_ = TS_OFFER;
    return;
  }
}

void TradeSession::tick(uint32_t now) {
  switch (st_) {
    case TS_OFFER:
    case TS_REVIEW:
      if ((int32_t)(now - lastHeard_) > (int32_t)TRADE_PEER_LOST_MS) {
        abortLocal(TR_PEER_LOST, true);
        return;
      }
      if ((int32_t)(now - nextSend_) >= 0) {
        sendOffer();
        nextSend_ = now + TRADE_RESEND_MS;
      }
      break;
    case TS_CONFIRM:
      if ((int32_t)(now - nextSend_) >= 0) {
        sendConfirm(myNonce_, peerNonce_, key_);
        nextSend_ = now + TRADE_RESEND_MS;
      }
      if ((int32_t)(now - since_) > (int32_t)TRADE_CONFIRM_WAIT_MS &&
          (int32_t)(now - lastHeard_) > 5000) {
        st_ = TS_DOUBT;  // journalen ligger allerede i flash
        reason_ = TR_PAUSED;
      }
      break;
    case TS_DOUBT:
      if ((int32_t)(now - nextSend_) >= 0) {
        sendConfirm(myNonce_, peerNonce_, key_);
        nextSend_ = now + 2 * TRADE_RESEND_MS;
      }
      break;
    case TS_DONE:
      if ((int32_t)(now - nextSend_) >= 0 && (int32_t)(now - lingerUntil_) < 0) {
        sendConfirm(myNonce_ ? myNonce_ : j_.myNonce, peerNonce_, key_);
        nextSend_ = now + TRADE_RESEND_MS;
      }
      break;
    default:
      break;
  }
}

