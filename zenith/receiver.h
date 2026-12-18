// Con qué Nadir está enlazada, en qué canal escucharla y qué tan fresco es el último dato.
// No toca el radio: así el simulador prueba lo mismo que corre en el cubo.
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "pascale_link.h"

namespace zenith {

const uint32_t savedMagic = 0x315A5350;       // "PSZ1"
const int channels = 13;
const unsigned long staleMs = 1200;           // Sin datos: el número se apaga
const unsigned long lostMs = 3000;            // Y luego se dice que la está buscando
const unsigned long hopMs = 260;              // En cada canal caben dos mensajes
const unsigned long linkedMs = 2200;          // Aviso de que se enlazó
const unsigned long restMs = 10 * 60000UL;    // Sin usarse, baja la luz
const unsigned long darkMs = 2 * 60000UL;     // Sin báscula, la apaga

struct Saved {  // Lo que se guarda al desconectarla
  uint32_t magic;
  uint8_t mac[6];
  uint8_t channel;
  uint8_t linked;
  uint8_t boots;  // Encendidas seguidas: tres abren la actualización
};

enum State { UNLINKED, LINKED, SEARCHING, LIVE };

struct Receiver {
  Saved saved = {};
  bool dirty = false;        // Hay que guardar
  LinkPacket last = {};
  bool heard = false;        // Desde que se encendió
  unsigned long heardAt = 0, linkedAt = 0, activeAt = 0;

  void begin(const Saved &from, unsigned long now) {
    *this = Receiver();
    if (from.magic == savedMagic) saved = from;
    saved.magic = savedMagic;
    if (saved.channel < 1 || saved.channel > channels) saved.channel = 1;
    tuned = saved.channel;
    hopAt = activeAt = now;
  }

  void forget(unsigned long now) {
    uint8_t boots = saved.boots;
    begin(Saved(), now);
    saved.boots = boots;
    dirty = true;
  }

  // Un mensaje del radio. Devuelve true si es el aviso de mi Nadir, que espera respuesta
  bool take(const uint8_t *mac, const uint8_t *data, int size, unsigned long now) {
    bool mine = saved.linked && !memcmp(mac, saved.mac, 6);
    if (size == (int)sizeof(LinkBeacon)) {
      LinkBeacon b;
      memcpy(&b, data, sizeof(b));
      if (b.magic != RLINK_BEACON_MAGIC || b.version != RLINK_VERSION || b.channel < 1 || b.channel > channels) return false;
      // Solo cambia de báscula si no tiene, o si la suya no ha aparecido desde que se encendió
      if (!mine && (b.flags & RLINK_BEACON_PAIR) && (!saved.linked || !heard)) {
        memcpy(saved.mac, mac, 6);
        saved.linked = mine = dirty = true;
        linkedAt = activeAt = now ? now : 1;
      }
      if (!mine) return false;
      if (saved.channel != b.channel) dirty = true;
      saved.channel = tuned = b.channel;
      seen(now);
      return true;
    }
    if (!mine || size != (int)sizeof(LinkPacket)) return false;
    LinkPacket p;
    memcpy(&p, data, sizeof(p));
    if (p.magic != RLINK_MAGIC || p.version != RLINK_VERSION) return false;
    if (!isfinite(p.weight) || !isfinite(p.target) || !isfinite(p.temp) || fabsf(p.weight) > 99999 || fabsf(p.temp) > 999) return false;
    if (fabsf(p.weight - restWeight) > 0.6f || (p.flags & (RLINK_FLAG_BREWING | RLINK_FLAG_TARE))) {
      restWeight = p.weight;
      activeAt = now;
    }
    last = p;
    fresh = true;
    seen(now);
    return false;
  }

  // El canal que toca escuchar. Perdida, alterna el de siempre con los demás: el router pudo cambiarlo
  uint8_t channel(unsigned long now) {
    if (heard && now - heardAt < staleMs) {
      hopAt = now;
      return tuned;
    }
    if (now - hopAt >= hopMs) {
      hopAt = now;
      hops++;
      if (saved.linked && hops % 2 == 0) tuned = saved.channel;
      else tuned = sweep = sweep % channels + 1;
    }
    return tuned;
  }

  State state(unsigned long now) const {
    if (!saved.linked) return UNLINKED;
    if (linkedAt && now - linkedAt < linkedMs) return LINKED;
    return fresh && now - heardAt < lostMs ? LIVE : SEARCHING;
  }

  bool stale(unsigned long now) const { return now - heardAt > staleMs; }

  // Luz de la pantalla, de 0 a 255
  uint8_t light(unsigned long now) const {
    State s = state(now);
    if (s == SEARCHING) return now - (heard ? heardAt : begun()) > darkMs ? 0 : 255;
    return s == LINKED || now - activeAt < restMs ? 255 : 30;
  }

  uint8_t helloFlags(unsigned long now) const { return linkedAt && now - linkedAt < linkedMs ? RLINK_HELLO_NEW : 0; }

 private:
  uint8_t tuned = 1, sweep = 0;
  unsigned hops = 0;
  unsigned long hopAt = 0;
  float restWeight = 0;
  bool fresh = false;  // Ya llegó al menos un peso
  unsigned long begun() const { return activeAt; }
  void seen(unsigned long now) {
    heard = true;
    heardAt = now;
  }
};

}  // namespace zenith
