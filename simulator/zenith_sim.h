// La Zenith dentro del simulador: el mismo zenith/receiver.h y zenith/face.h del cubo, con un radio de mentira
// que le entrega lo que manda la báscula simulada. Se incluye desde sim.cpp.
#pragma once
#include "zenith/face.h"

void advance(int ms);
void machine(const std::string &name);
void action(const std::string &a, const std::string &v);
void shoot(const std::string &dir, const char *name);

const uint8_t nadirAddress[6] = {0x34, 0x85, 0x18, 0, 0, 1}, otherAddress[6] = {0x34, 0x85, 0x18, 0, 0, 2};
zenith::Receiver zen;
zenith::Face zenFace;
uint16_t zenPixels[zenith::side * zenith::side];
int nadirChannel = 6;
bool nadirOn = true, zenOn = true;
bool otherPairing = false;  // La báscula del vecino, buscando pantalla

void zenithStart(bool linked) {
  zenith::Saved s = {};
  if (linked) {
    s.magic = zenith::savedMagic;
    memcpy(s.mac, nadirAddress, 6);
    s.channel = nadirChannel;
    s.linked = true;
  }
  zen.begin(s, millis());
}

// Como desconectarla y volverla a conectar: conserva lo guardado
void zenithReplug() {
  zenith::Saved s = zen.saved;
  zen.begin(s, millis());
}

// Cada 50 ms: lo que saldría por el radio de la báscula y lo que contesta la pantalla
void stepZenith() {
  static unsigned long sent = 0, announced = 0;
  unsigned long now = millis();
  LinkPacket pkt = linkPacket();
  updateZenith();
  if (!zenOn) return;
  bool tuned = zen.channel(now) == nadirChannel;
  if (nadirOn && now - sent >= 100) {
    sent = now;
    if (tuned) zen.take(nadirAddress, (uint8_t *)&pkt, sizeof pkt, now);
  }
  if (now - announced >= (zenithPairing() ? 200 : 1000)) {
    announced = now;
    LinkBeacon b = {RLINK_BEACON_MAGIC, RLINK_VERSION, (uint8_t)(zenithPairing() ? RLINK_BEACON_PAIR : 0), (uint8_t)nadirChannel};
    if (nadirOn && tuned && zen.take(nadirAddress, (uint8_t *)&b, sizeof b, now)) {
      zenithHeardAt = max(1UL, now);
      if (zen.helloFlags(now) & RLINK_HELLO_NEW) zenithNew = true;
    }
    b.flags = otherPairing ? RLINK_BEACON_PAIR : 0;
    if (tuned) zen.take(otherAddress, (uint8_t *)&b, sizeof b, now);
  }
}

// Dibuja en zenPixels y devuelve la luz, de 0 a 255
int drawZenith() {
  static unsigned long last = 0;
  unsigned long now = millis();
  float dt = min(0.25f, (now - last) / 1000.0f);
  last = now;
  int light = zenOn ? zen.light(now) : 0;
  if (light) zenith::draw(zenFace.look(zen, now, dt), {zenPixels, 0, zenith::side});
  return light;
}

void saveZenith(const std::string &dir, const char *name) {
  int light = drawZenith();
  std::ofstream f(dir + "/" + name + ".ppm", std::ios::binary);
  f << "P6\n240 240\n255\n";
  for (uint16_t c : zenPixels) f.put((c >> 11) * light / 31).put((c >> 5 & 63) * light / 63).put((c & 31) * light / 31);
}

// `just test-zenith`
int zenithTest(const std::string &d) {
  int fails = 0;
  auto expect = [&](bool ok, const char *what) { printf("%s  %s\n", ok ? "bien " : "FALLA", what); fails += !ok; };
  auto hold = [&](int ms) { for (; ms > 0; ms -= 50) { advance(50); render(); drawZenith(); } };
  auto state = [&] { return zen.state(millis()); };
  using namespace zenith;

  zenithStart(false);
  hold(4000);
  expect(state() == UNLINKED && !zenithConnected(), "nueva: no escucha a ninguna báscula aunque la tenga al lado");
  saveZenith(d, "1_sin_enlazar");
  uint8_t junk[40] = {1, 2, 3};
  float bad = NAN;
  LinkPacket nan = linkPacket();
  nan.weight = bad;
  zen.take(nadirAddress, junk, 5, millis()); zen.take(nadirAddress, junk, sizeof(LinkPacket), millis()); zen.take(nadirAddress, junk, sizeof(LinkBeacon), millis());
  expect(state() == UNLINKED, "mensajes que no son de una Nadir: los ignora");

  scene = 3; menuItem = MENU_ZENITH; hold(1500); shoot(d, "nadir_menu_sin_zenith");
  bootClick(); hold(100); bool asking = zenithPairing(); shoot(d, "nadir_menu_enlazando");
  hold(600);
  expect(asking && state() == LINKED && !zenithPairing() && zenithConnected() && zen.dirty, "menú > zenith > enlazar: se enlaza en menos de un segundo y la Nadir deja de buscar");
  saveZenith(d, "2_enlazada");
  zen.dirty = false;
  hold(2500); shoot(d, "nadir_menu_conectada");
  expect(state() == zenith::LIVE, "enlazada: muestra el peso");
  zen.take(nadirAddress, (uint8_t *)&nan, sizeof nan, millis());
  expect(isfinite(zen.last.weight), "un peso imposible: no lo muestra");

  scene = 2; machine("lista"); hold(1000); saveZenith(d, "3_lista");
  cupLoad = 54.1; hold(1500); saveZenith(d, "3_taza"); clearScale(); hold(300);
  action("shot", ""); hold(14000); saveZenith(d, "4_shot");
  bool told = false;
  View v;
  for (int i = 0; i < 600 && coffeeBtnState; i++) {
    hold(50);
    v = zenFace.look(zen, millis(), 0.05f);
    if (v.kind == View::STOP && !told) { told = true; saveZenith(d, "5_corta"); shoot(d, "nadir_corta"); expect(stopAlert, "corta: la Zenith lo dice en cuanto la Nadir avisa"); }
  }
  expect(told, "el shot llegó al aviso de corte");
  hold(6000); saveZenith(d, "6_despues");
  v = zenFace.look(zen, millis(), 0.05f);
  expect(v.kind == View::SHOT && !strcmp(v.time, (std::to_string(zen.last.lastShotMs / 1000) + " s").c_str()) && zen.last.lastShotMs > 20000, "al cortar: quita el aviso y deja lo que duró el shot");

  // Franjas de 20 renglones, como en el cubo: debe salir la misma imagen
  static uint16_t whole[side * side], strip[side * 20];
  bool same = true;
  for (View::Kind kind : {View::SHOT, View::STOP, View::TEXT}) {
    View w = v;
    w.kind = kind; w.title = "sin enlazar"; strcpy(w.lines[0], "ajustes, zenith");
    draw(w, {whole, 0, side});
    for (int top = 0; top < side; top += 20) { draw(w, {strip, top, 20}); same = same && !memcmp(strip, whole + top * side, sizeof strip); }
  }
  expect(same, "dibujada por franjas sale igual que entera");

  otherPairing = true; hold(3000);
  expect(!memcmp(zen.saved.mac, nadirAddress, 6), "la báscula del vecino busca pantalla: no se va con ella");
  otherPairing = false;

  scaleConnected = false; hold(500); saveZenith(d, "7_sin_bascula"); scaleConnected = true;
  tempSensorOk = false; hold(3000); saveZenith(d, "7_sin_sensor"); tempSensorOk = true;
  clearScale(); extra = -291; hold(1500); saveZenith(d, "7_quitaron_la_taza"); extra = 0;
  machine("fria"); hold(3000); saveZenith(d, "7_fria"); machine("vapor"); hold(2000); saveZenith(d, "7_vapor"); machine("lista"); hold(1000);
  extra = 20; hold(1000);

  nadirChannel = 11;  // El router cambió de canal
  unsigned long from = millis();
  hold(1500); saveZenith(d, "8_dato_viejo");
  expect(zen.stale(millis()) && zenFace.look(zen, millis(), 0.05f).mainColor == ghost, "sin datos por un segundo: apaga el número en vez de dejarlo como si fuera actual");
  while (zen.stale(millis()) && millis() - from < 30000) hold(50);
  printf("       cambio de canal: la encontró en %.1f s\n", (millis() - from) / 1000.0);
  expect(millis() - from < 9000 && zen.saved.channel == 11, "el router cambia de canal: la vuelve a encontrar y lo recuerda");

  nadirOn = false; hold(4000);
  expect(state() == SEARCHING && zen.light(millis()) == 255, "báscula apagada: dice que la busca");
  saveZenith(d, "9_buscando");
  hold(125000);
  expect(zen.light(millis()) == 0, "dos minutos sin báscula: apaga la pantalla");
  nadirOn = true; hold(8000);
  expect(state() == zenith::LIVE && zen.light(millis()) == 255, "la báscula vuelve: se prende sola");
  hold(11 * 60000);
  expect(zen.light(millis()) == 30, "diez minutos sin usarse: baja la luz");
  extra = 0; hold(500);
  expect(zen.light(millis()) == 255, "cambia el peso: sube la luz");

  zenithReplug(); otherPairing = true; hold(3000);
  expect(!memcmp(zen.saved.mac, nadirAddress, 6), "desconectada y vuelta a conectar: sigue con su Nadir");
  nadirOn = false; zenithReplug(); hold(3000);
  expect(!memcmp(zen.saved.mac, otherAddress, 6), "sin su Nadir cerca desde que se conectó: acepta enlazarse con otra");
  otherPairing = false; nadirOn = true;
  zenithStart(true);

  static uint16_t page[side * side];
  draw(Face::updating("pascale-zenith", "k7m2p9xw", "192.168.4.1", 0), {zenPixels, 0, side});
  std::ofstream f(d + "/10_actualizar.ppm", std::ios::binary);
  f << "P6\n240 240\n255\n";
  for (uint16_t c : zenPixels) f.put((c >> 11) * 255 / 31).put((c >> 5 & 63) * 255 / 63).put((c & 31) * 255 / 31);
  printf(fails ? "\n%d fallas\n" : "\nTodo bien\n", fails);
  return fails;
}
