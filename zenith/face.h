// Lo que se ve en la Zenith (240x240). Se dibuja por franjas: el ESP8266 no tiene memoria para la imagen entera.
// No usa Arduino: el simulador y la página compilan este mismo archivo.
#pragma once
#include <stdio.h>
#include "receiver.h"
#include "face_fonts.h"

namespace zenith {

const int side = 240, dots = 72, edge = 9;

constexpr uint16_t rgb(int r, int g, int b) { return (r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3; }
const uint16_t black = 0, white = rgb(232, 236, 232), grey = rgb(146, 149, 146), ghost = rgb(80, 83, 80);
const uint16_t low = rgb(58, 108, 255), even = rgb(204, 255, 62), high = rgb(255, 82, 58);  // Los de la Nadir

static uint16_t mix(uint16_t from, uint16_t to, int k) {  // k: 0-15
  if (k <= 0) return from;
  if (k >= 15) return to;
  int r = from >> 11, g = from >> 5 & 63, b = from & 31;
  r += ((to >> 11) - r) * k / 15;
  g += ((to >> 5 & 63) - g) * k / 15;
  b += ((to & 31) - b) * k / 15;
  return r << 11 | g << 5 | b;
}

// Azul: falta. Verde agua: a medio camino. Lima: justo. Rojo: se pasó
static uint16_t tone(float part) {
  if (part > 1.04f) return high;
  if (part < 0) part = 0;
  if (part > 1) part = 1;
  static const uint8_t stops[3][3] = {{58, 108, 255}, {30, 220, 190}, {204, 255, 62}};
  int i = part < 0.5f ? 0 : 1;
  float k = part * 2 - i;
  auto at = [&](int c) { return (int)(stops[i][c] + (stops[i + 1][c] - stops[i][c]) * k); };
  return rgb(at(0), at(1), at(2));
}

struct View {  // Un cuadro, ya decidido
  enum Kind { SHOT, STOP, TEXT } kind = SHOT;
  uint16_t back = black;
  float lit = 0;                 // Puntos prendidos de la orilla, 0-1
  int comet = -1;                // O una estela que da vueltas
  uint16_t litColor = low, mainColor = white, tempColor = white;
  char main[16] = "", under[48] = "", time[12] = "", temp[12] = "";
  const char *title = "";
  char lines[3][48] = {"", "", ""};
};

struct Strip {  // Franja de la pantalla: de top a top + rows
  uint16_t *px;
  int top, rows;

  void blend(int x, int y, uint16_t color, int k) {
    y -= top;
    if (k && x >= 0 && x < side && y >= 0 && y < rows) px[y * side + x] = mix(px[y * side + x], color, k);
  }

  void dot(int cx, int cy, bool big, uint16_t color) {
    static uint8_t shape[2][9][9];
    static bool made = false;
    if (!made) {
      for (int b = 0; b < 2; b++) for (int y = 0; y < 9; y++) for (int x = 0; x < 9; x++) {
        float k = ((b ? 3.4f : 1.5f) + 0.5f - sqrtf((x - 4) * (x - 4) + (y - 4) * (y - 4))) * 15;
        shape[b][y][x] = k < 0 ? 0 : (k > 15 ? 15 : (int)k);
      }
      made = true;
    }
    if (cy + 4 < top || cy - 4 >= top + rows) return;
    for (int y = 0; y < 9; y++) for (int x = 0; x < 9; x++) blend(cx + x - 4, cy + y - 4, color, shape[big][y][x]);
  }

  static uint16_t next(const char *&p) {
    uint8_t c = *p++;
    if (c < 0x80) return c;
    if ((c & 0xE0) == 0xC0 && *p) return (c & 0x1F) << 6 | (*p++ & 0x3F);
    if ((c & 0xF0) == 0xE0 && p[0] && p[1]) {
      uint16_t code = (c & 0x0F) << 12 | (p[0] & 0x3F) << 6 | (p[1] & 0x3F);
      p += 2;
      return code;
    }
    return '?';
  }

  static const Glyph *find(const Font &font, uint16_t code) {
    for (int lo = 0, hi = font.count - 1; lo <= hi;) {
      int mid = (lo + hi) / 2;
      if (font.glyphs[mid].code == code) return &font.glyphs[mid];
      if (font.glyphs[mid].code < code) lo = mid + 1;
      else hi = mid - 1;
    }
    return nullptr;
  }

  static int width(const Font &font, const char *text) {
    int w = 0;
    while (*text) if (const Glyph *g = find(font, next(text))) w += g->advance;
    return w;
  }

  // align: 0 izquierda, 1 centro, 2 derecha. y: línea base
  void text(int x, int y, const Font &font, const char *text, uint16_t color, int align = 1) {
    if (y + font.size / 2 < top || y - font.size - 4 >= top + rows) return;
    x -= width(font, text) * align / 2;
    while (*text) {
      const Glyph *g = find(font, next(text));
      if (!g) continue;
      int from = top - (y + g->dy), to = from + rows;
      if (from < 0) from = 0;
      if (to > g->h) to = g->h;
      for (int row = from; row < to; row++) for (int col = 0; col < g->w; col++) {
        int i = row * g->w + col;
        uint8_t two = pgm_read_byte(font.alpha + g->offset + i / 2);
        blend(x + g->dx + col, y + g->dy + row, color, i & 1 ? two & 15 : two >> 4);
      }
      x += g->advance;
    }
  }
};

static void weightText(char *out, int size, float w) {
  if (fabsf(w) < 0.05f) w = 0;
  snprintf(out, size, w <= -99.95f || w >= 999.95f ? "%.0f" : "%.1f", (double)w);  // Para que quepa
}

struct Face {
  float shown = 0;  // La orilla se llena suave

  View look(const Receiver &r, unsigned long now, float dt) {
    View v;
    const LinkPacket &p = r.last;
    State state = r.state(now);
    if (state == LIVE) {
      const bool brewing = p.flags & RLINK_FLAG_BREWING, broken = p.flags & RLINK_FLAG_NO_SCALE, stale = r.stale(now);
      // La orilla es el avance del shot: una taza vacía no la llena
      const bool counts = brewing || p.lastShotMs;
      float part = counts && p.target > 0 && !broken && p.weight > 0.5f ? p.weight / p.target : 0;
      float ease = dt * 10;
      shown += (part - shown) * (ease > 1 ? 1 : ease);
      v.lit = shown;
      v.litColor = stale ? ghost : tone(shown);
      if (broken) {
        strcpy(v.main, "--");
        strcpy(v.under, "revisa la báscula");
      } else {
        weightText(v.main, sizeof(v.main), p.weight);
        snprintf(v.under, sizeof(v.under), "▸%.1f g", (double)p.target);
      }
      if (stale || broken || (p.flags & RLINK_FLAG_TARE)) v.mainColor = ghost;
      uint32_t ms = brewing ? p.shotMs : p.lastShotMs;
      snprintf(v.time, sizeof(v.time), "%u s", (unsigned)(ms / 1000 > 999 ? 999 : ms / 1000));
      if (p.flags & RLINK_FLAG_TEMP_ERR) strcpy(v.temp, "--°");
      else snprintf(v.temp, sizeof(v.temp), "%.1f°", (double)p.temp);
      v.tempColor = stale || (p.flags & RLINK_FLAG_TEMP_ERR) ? ghost : (p.temp < p.optTMin ? low : (p.temp > p.optTMax ? high : white));
      if (brewing && (p.flags & RLINK_FLAG_STOP) && !stale && !broken) {  // Se ve del otro lado de la cocina
        v.kind = View::STOP;
        v.back = even;
        v.litColor = v.mainColor = black;
        v.lit = 1;
      }
      return v;
    }
    shown = 0;
    v.kind = View::TEXT;
    v.litColor = even;
    v.comet = now / 45 % dots;
    if (state == LINKED) {
      v.comet = -1;
      v.lit = (now - r.linkedAt) / 900.0f;
      v.title = "enlazada";
      strcpy(v.lines[1], "con tu nadir");
    } else if (state == UNLINKED) {
      v.title = "sin enlazar";
      strcpy(v.lines[0], "en tu nadir abre");
      strcpy(v.lines[1], "el menú, zenith");
      strcpy(v.lines[2], "y elige enlazar");
    } else {
      v.litColor = low;
      v.title = "buscando";
      strcpy(v.lines[1], "tu nadir");
      strcpy(v.lines[2], r.heard ? "" : "¿está encendida?");
    }
    return v;
  }

  // La red para cargarle otro programa. done: 0-1 mientras lo recibe
  static View updating(const char *net, const char *key, const char *address, float done) {
    View v;
    v.kind = View::TEXT;
    v.litColor = even;
    v.lit = done;
    v.title = done > 0 ? "cargando" : "actualizar";
    if (done > 0) strcpy(v.lines[1], "no la desconectes");
    else {
      snprintf(v.lines[0], sizeof(v.lines[0]), "%s", net);
      snprintf(v.lines[1], sizeof(v.lines[1]), "clave %s", key);
      snprintf(v.lines[2], sizeof(v.lines[2]), "%s", address);
    }
    return v;
  }
};

static void draw(const View &v, Strip s) {
  for (int i = 0; i < side * s.rows; i++) s.px[i] = v.back;
  const int run = side - edge * 2;
  for (int i = 0; i < dots; i++) {  // Desde arriba al centro, con el reloj
    float d = i * 4.0f / dots + 0.5f;
    if (d >= 4) d -= 4;
    int k = (int)d, t = (int)((d - k) * run + 0.5f);
    int x = k == 0 ? edge + t : (k == 1 ? edge + run : (k == 2 ? edge + run - t : edge));
    int y = k == 0 ? edge : (k == 1 ? edge + t : (k == 2 ? edge + run : edge + run - t));
    int behind = v.comet < 0 ? dots : (v.comet - i + dots) % dots;
    bool on = v.comet < 0 ? v.lit > 0 && i < v.lit * dots : behind < 12;
    uint16_t color = v.comet < 0 ? v.litColor : mix(v.litColor, ghost, behind * 15 / 12);
    s.dot(x, y, on, on ? color : (v.back ? black : ghost));
  }
  const int middle = side / 2;
  if (v.kind == View::TEXT) {
    s.text(middle, 84, font28, v.title, white);
    for (int i = 0; i < 3; i++) s.text(middle, 126 + i * 28, font20, v.lines[i], grey);
  } else if (v.kind == View::STOP) {
    s.text(middle, 96, font64, v.main, v.mainColor);
    s.text(middle, 160, font56, "corta", v.mainColor);
    s.text(middle, 208, font28, v.time, v.mainColor);
  } else {
    s.text(middle, 102, font64, v.main, v.mainColor);
    s.text(middle, 142, v.under[0] == 'r' ? font20 : font28, v.under, grey);
    s.text(28, 208, font28, v.time, v.mainColor, 0);
    s.text(side - 28, 208, font28, v.temp, v.tempColor, 2);
  }
}

}  // namespace zenith
