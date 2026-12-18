// Tazas en 3D. Se incluye desde ui.h. Los modelos están en cups.h.
// Se dibujan al doble de resolución y se promedian, por franjas: así los bordes salen lisos y
// la memoria de trabajo cabe en la RAM interna, que es la rápida. O3 en lo que va pixel por
// pixel: el sketch se compila para ocupar poco, no para ir rápido.
#pragma once

const int cupW = 240, cupH = 168;        // Recuadro en la pantalla
const int cupBand = 4;                   // Renglones de pantalla por franja
const int cupSlices = 32;                // Lados de cada vuelta
const int cupMaxVertices = 1100;
const int cupMaxStrips = 48;
const float cupPitch = 0.42f;            // Inclinación de la cámara al terminar, en radianes

// x, y en dieciseisavos de muestra; z crece hacia la cámara; light: 0-4095
struct CupVertex { int16_t x, y, z, light; };
// Dos renglones seguidos de la malla
struct CupStrip { int16_t a, b, quads, top, bottom; uint8_t ink; };

static CupVertex cupVertices[cupMaxVertices];
static CupStrip cupStrips[cupMaxStrips];
static int cupVertexCount, cupStripCount;
static uint16_t cupDepth[cupW * 2 * cupBand * 2];
static uint16_t cupSamples[cupW * 2 * cupBand * 2];  // 2 bits de color y 12 de luz; 0 = vacío

struct CupView {
  float size, cy, cs, py, ps;  // Coseno y seno del giro y de la inclinación
  float middle;                // Altura que queda al centro del recuadro
  bool glass;

  // Posición en el recuadro, en pixeles de pantalla. Devuelve la cercanía a la cámara
  float place(float x, float y, float z, float &sx, float &sy) const {
    float rx = x * cy - z * cs, rz = x * cs + z * cy;
    y -= middle;
    float depth = y * ps + rz * py, zoom = size * 9 / (9 - depth);
    sx = cupW / 2 + rx * zoom;
    sy = cupH / 2 - (y * py - rz * ps) * zoom;
    return depth;
  }

  void turn(float &x, float &y, float &z) const {
    float rx = x * cy - z * cs, rz = x * cs + z * cy, ry = y;
    x = rx;
    y = ry * py - rz * ps;
    z = ry * ps + rz * py;
  }
};

// Luz de 0 a 1: hasta 0.62 es el color de la taza, de ahí en adelante se va a blanco
static float cupShade(const CupView &view, float nx, float ny, float nz, float shadow) {
  float size = 1 / sqrtf(nx * nx + ny * ny + nz * nz + 1e-9f);
  nx *= size;
  ny *= size;
  nz *= size;
  float edge = 1 - min(1.0f, fabsf(nz));
  float shine = max(0.0f, -0.33f * nx + 0.42f * ny + 0.845f * nz);  // Ventana arriba a la izquierda
  shine *= shine;
  shine *= shine;
  shine *= shine;
  shine *= shine;
  if (view.glass) return 0.03f + 0.5f * edge * edge * edge + 0.4f * shine * shine;
  float key = max(0.0f, -0.5f * nx + 0.45f * ny + 0.74f * nz);
  float flat = sqrtf(nx * nx + nz * nz + 1e-6f), strip = max(0.0f, (-0.6f * nx + 0.8f * nz) / flat);  // Reflejo alargado
  strip *= strip;
  strip *= strip;
  strip *= strip;
  strip *= strip;
  strip *= strip * max(0.0f, 1 - 1.6f * ny * ny);
  float side = max(0.0f, 0.9f * nx + 0.1f * ny - 0.1f * nz);  // Contraluz a la derecha: separa la taza negra del fondo
  return (0.2f + 0.42f * key + 0.3f * shine * shine + 0.16f * strip + 0.2f * side * side * side + 0.1f * edge * edge) * shadow;
}

static void cupVertex(const CupView &view, float x, float y, float z, float nx, float ny, float nz, float shadow) {
  if (cupVertexCount >= cupMaxVertices) return;
  CupVertex &v = cupVertices[cupVertexCount++];
  float sx, sy, depth = view.place(x, y, z, sx, sy);
  view.turn(nx, ny, nz);
  v.x = lroundf(sx * 32);
  v.y = lroundf(sy * 32);
  v.z = constrain((depth + 2.6f) * 6200, 1.0f, 32000.0f);
  v.light = constrain(cupShade(view, nx, ny, nz, shadow) * 4095, 8.0f, 4095.0f);
}

// Une los dos últimos renglones de `quads` + 1 vértices
static void cupStrip(int quads, int ink) {
  if (cupStripCount >= cupMaxStrips || cupVertexCount >= cupMaxVertices) return;
  CupStrip &s = cupStrips[cupStripCount++];
  s.b = cupVertexCount - quads - 1;
  s.a = s.b - quads - 1;
  s.quads = quads;
  s.ink = ink;
  s.top = 32767;
  s.bottom = -32768;
  for (int i = s.a; i < cupVertexCount; i++) {
    s.top = min(s.top, cupVertices[i].y);
    s.bottom = max(s.bottom, cupVertices[i].y);
  }
}

// Vuelta completa de un perfil. Lo que es redondo no gira: se vería igual, y así la luz no tiembla
static void cupLathe(const CupView &view, const CupModel &model) {
  const CupPoint *p = model.profile;
  const int points = model.points, inside = model.inside;
  const float spout = model.spout;
  float tall = 0;
  for (int i = 0; i < points; i++) tall = max(tall, p[i].y);
  CupView still = view;
  if (!spout) {
    still.cy = 1;
    still.cs = 0;
  }
  for (int i = 0; i < points; i++) {
    const CupPoint &before = p[max(0, i - 1)], &after = p[min(points - 1, i + 1)];
    float dr = after.x - before.x, dy = after.y - before.y;
    if (p[i].x == 0) dy = 0;
    float shadow = i < inside ? 1 : 0.72f + 0.28f * p[i].y / tall;  // Más oscuro hacia el fondo
    float high = spout ? constrain((p[i].y / tall - 0.5f) / 0.5f, 0.0f, 1.0f) : 0;
    for (int k = 0; k <= cupSlices; k++) {
      float t = -TWO_PI * k / cupSlices, c = uiCos(t), s = uiSin(t);
      float r = p[i].x, skew = 0, lift = 0;
      if (high > 0 && c < 0) {  // Pico, del lado contrario al asa
        float c2 = c * c, beak = c2 * c2 * c2 * c2 * c2;
        r *= 1 + spout * beak * high * high;
        skew = -p[i].x * spout * high * high * 10 * beak / c * s;
        lift = 0.05f * beak * high;
      }
      float side = r > 0.01f ? -skew * dy / r : 0;
      cupVertex(still, r * c, p[i].y + lift, r * s, dy * c - side * s, -dr, dy * s + side * c, shadow);
    }
    if (i) cupStrip(cupSlices, i > inside ? 2 : 1);
  }
}

static float cupSpline(float a, float b, float c, float d, float t) {
  return 0.5f * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t * t * t);
}

// Tubo aplanado que sigue los puntos del asa
static void cupHandle(const CupView &view, const CupPoint *p, int points) {
  const int sides = 10, each = 3;
  int steps = (points - 1) * each;
  auto at = [&](float u) {
    int i = min(points - 2, (int)u);
    const CupPoint &a = p[max(0, i - 1)], &b = p[i], &c = p[i + 1], &d = p[min(points - 1, i + 2)];
    return CupPoint{cupSpline(a.x, b.x, c.x, d.x, u - i), cupSpline(a.y, b.y, c.y, d.y, u - i)};
  };
  for (int i = 0; i <= steps; i++) {
    float u = i / (float)each;
    CupPoint o = at(u), a = at(max(0.0f, u - 0.1f)), b = at(min(points - 1.0f, u + 0.1f));
    float dx = b.x - a.x, dy = b.y - a.y, size = 1 / sqrtf(dx * dx + dy * dy);
    dx *= size;
    dy *= size;
    float ends = fabsf(2.0f * i / steps - 1);
    float thick = 0.055f + 0.025f * ends * ends, wide = 0.1f + 0.05f * ends * ends * ends;
    for (int k = 0; k <= sides; k++) {
      float t = TWO_PI * k / sides, c = uiCos(t), s = uiSin(t);
      float out = c * thick;  // (-dy, dx) apunta hacia afuera del asa
      cupVertex(view, o.x - dy * out, o.y + dx * out, s * wide, -dy * c * wide, dx * c * wide, s * thick, 1);
    }
    if (i) cupStrip(sides, 1);
  }
}

// Rellena un triángulo dentro de la franja que empieza en el renglón `from` de muestras
__attribute__((optimize("O3"))) static void cupTriangle(const CupVertex &a, const CupVertex &b, const CupVertex &c, int ink, bool glass, int from) {
  float abx = b.x - a.x, aby = b.y - a.y, acx = c.x - a.x, acy = c.y - a.y;
  float area = abx * acy - acx * aby;
  if (glass ? fabsf(area) < 1 : area < 1) return;  // De espaldas
  int top = min(a.y, min(b.y, c.y)), bottom = max(a.y, max(b.y, c.y));
  int y0 = max(from, (top + 7) >> 4), y1 = min(from + cupBand * 2, (bottom + 7) >> 4);
  if (y0 >= y1) return;

  // Cada lado, siempre de arriba a abajo para que dos triángulos vecinos no dejen rendijas
  const CupVertex *ends[3][2] = {{&a, &b}, {&b, &c}, {&c, &a}};
  float slope[3];
  for (int i = 0; i < 3; i++) {
    const CupVertex *&p = ends[i][0], *&q = ends[i][1];
    if (p->y > q->y || (p->y == q->y && p->x > q->x)) std::swap(p, q);
    slope[i] = q->y > p->y ? (q->x - p->x) / (float)(q->y - p->y) : 0;
  }
  float invert = 16 / area;
  float abz = b.z - a.z, acz = c.z - a.z, abl = b.light - a.light, acl = c.light - a.light;
  float zx = (abz * acy - acz * aby) * invert, zy = (acz * abx - abz * acx) * invert;
  float lx = (abl * acy - acl * aby) * invert, ly = (acl * abx - abl * acx) * invert;
  int stepZ = zx * 256, stepL = lx * 256;

  for (int y = y0; y < y1; y++) {
    int fine = y * 16 + 8;
    float left = 1e6f, right = -1e6f;
    for (int i = 0; i < 3; i++) {
      const CupVertex *p = ends[i][0], *q = ends[i][1];
      if (fine < p->y || fine >= q->y) continue;
      float x = p->x + slope[i] * (fine - p->y);
      left = min(left, x);
      right = max(right, x);
    }
    if (left > right) continue;
    int x0 = max(0, ((int)ceilf(left) + 7) >> 4), x1 = min(cupW * 2, ((int)ceilf(right) + 7) >> 4);
    if (x0 >= x1) continue;
    float dx = x0 + 0.5f - a.x / 16.0f, dy = y + 0.5f - a.y / 16.0f;
    int z = (a.z + zx * dx + zy * dy) * 256, light = (a.light + lx * dx + ly * dy) * 256;
    int row = (y - from) * cupW * 2;
    uint16_t *sample = cupSamples + row, *depth = cupDepth + row;
    if (glass) {  // El vidrio no tapa: cada capa suma su luz
      for (int x = x0; x < x1; x++, light += stepL) {
        int sum = (sample[x] & 4095) + max(1, light >> 8);
        sample[x] = ink << 12 | min(4095, sum);
      }
      continue;
    }
    for (int x = x0; x < x1; x++, z += stepZ, light += stepL) {
      int near = z >> 8;
      if (near <= depth[x]) continue;
      depth[x] = near;
      sample[x] = ink << 12 | constrain(light >> 8, 1, 4095);
    }
  }
}

// Colores ya calculados para cada luz, con los tres canales separados para sumar cuatro de un jalón
static uint32_t cupRamp[3][256];

static void cupMakeRamp(uint32_t *ramp, uint32_t color) {
  for (int i = 0; i < 256; i++) {
    float light = i / 255.0f;
    uint32_t mixed = 0;
    for (int shift = 16; shift >= 0; shift -= 8) {
      float value = color >> shift & 255;
      value = light < 0.62f ? value * light / 0.62f : value + (255 - value) * (light - 0.62f) / 0.38f;
      mixed = mixed << 10 | (uint32_t)value;
    }
    ramp[i] = mixed;
  }
}

__attribute__((optimize("O3"))) static void cupResolve(int left, int top, int band) {
  const uint8_t screen[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
  for (int j = 0; j < cupBand; j++) {
    const uint16_t *s = cupSamples + j * cupW * 4;
    uint16_t *pixel = uiFrame + (top + band + j) * WIDTH + left;
    for (int i = 0; i < cupW; i++, s += 2, pixel++) {
      const uint16_t four[4] = {s[0], s[1], s[cupW * 2], s[cupW * 2 + 1]};
      if (!(four[0] | four[1] | four[2] | four[3])) continue;
      uint32_t sum = 0;
      int empty = 0;
      for (int k = 0; k < 4; k++) {
        if (four[k]) sum += cupRamp[four[k] >> 12][four[k] >> 4 & 255];
        else empty++;
      }
      int r = sum >> 20, g = sum >> 10 & 1023, b = sum & 1023;
      if (empty && *pixel) {  // Orilla: deja ver lo de atrás
        uint16_t under = (*pixel >> 8) | (*pixel << 8);
        r += (under >> 11) * 8 * empty;
        g += (under >> 5 & 63) * 4 * empty;
        b += (under & 31) * 8 * empty;
      }
      // Tramado: 16 bits no alcanzan para un degradado liso
      int dither = screen[((top + band + j) & 3) * 4 + (i & 3)];
      uint16_t color = min(31, (r + dither * 2) >> 5) << 11 | min(63, (g + dither) >> 4) << 5 | min(31, (b + dither * 2) >> 5);
      *pixel = (color >> 8) | (color << 8);
    }
  }
}

// Cada punto de la calcomanía es un rectángulo que embona con sus vecinos. Primero se suma cuánto
// cubren de cada pixel y al final se pinta: mezclarlos uno por uno dejaría rayas entre ellos
static void cupDrawDecal(const CupView &view, const CupModel &model, int left, int top) {
  const CupDecal &d = *model.decal;
  uint16_t ink = UI_RGB(d.color >> 16 & 255, d.color >> 8 & 255, d.color & 255);
  uint8_t *cover = (uint8_t *)cupSamples;  // Ya se usó: aquí cabe el recuadro de la calcomanía
  auto point = [&](float row, float col, float &sx, float &sy) {
    float y = d.top + (d.bottom - d.top) * row / d.rows, t = HALF_PI - d.left - (d.right - d.left) * col / d.cols;
    int i = 0;  // Radio de la taza a esa altura, por fuera
    while (i < model.inside - 1 && model.profile[i + 1].y < y) i++;
    const CupPoint &a = model.profile[i], &b = model.profile[i + 1];
    float r = a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y);
    float nx = uiCos(t), ny = 0, nz = uiSin(t);
    view.place(nx * r, y, nz * r, sx, sy);
    view.turn(nx, ny, nz);
    if (model.glass && nz < 0) return 0.3f;  // Se ve a través del vidrio
    return constrain(nz * 4, 0.0f, 1.0f);
  };

  float x0 = cupW, x1 = 0, y0 = cupH, y1 = 0, sx, sy;
  for (int i = 0; i <= 16; i++) {
    point(i & 1 ? d.rows : 0, d.cols * (i >> 1) / 8.0f, sx, sy);
    x0 = min(x0, sx);
    x1 = max(x1, sx);
    y0 = min(y0, sy);
    y1 = max(y1, sy);
  }
  int boxX = max(0, (int)x0 - 2), boxY = max(0, (int)y0 - 2);
  int boxW = min(cupW, (int)x1 + 4) - boxX;
  if (boxW <= 0) return;
  int boxH = min(min(cupH, (int)y1 + 4) - boxY, (int)sizeof(cupSamples) / boxW);
  memset(cover, 0, sizeof(cupSamples));

  for (int j = 0; j < d.rows; j++) {
    for (int k = 0; k < d.cols; k++) {
      if (!(d.bits[j * ((d.cols + 7) / 8) + k / 8] >> (k & 7) & 1)) continue;
      float skip;
      float facing = point(j + 0.5f, k, x0, skip);
      if (facing <= 0) continue;
      point(j + 0.5f, k + 1, x1, skip);
      point(j, k + 0.5f, skip, y0);
      point(j + 1, k + 0.5f, skip, y1);
      if (x0 > x1) std::swap(x0, x1);
      for (int y = max(boxY, (int)y0); y < min(boxY + boxH, (int)ceilf(y1)); y++) {
        float high = min(y + 1.0f, y1) - max((float)y, y0);
        for (int x = max(boxX, (int)x0); x < min(boxX + boxW, (int)ceilf(x1)); x++) {
          uint8_t &c = cover[(y - boxY) * boxW + x - boxX];
          c = min(255.0f, c + high * (min(x + 1.0f, x1) - max((float)x, x0)) * facing * 250);
        }
      }
    }
  }
  for (int y = 0; y < boxH; y++) {
    for (int x = 0; x < boxW; x++) uiMix(left + boxX + x, top + boxY + y, ink, cover[y * boxW + x]);
  }
}

// progress: 0-1 de la tara. La taza llega girando desde arriba y termina de lado, con el asa
// a la derecha; el aro donde está parada se llena a la par
static void uiCup3d(const CupModel &model, int cx, int cy, float progress) {
  static const CupModel *ready = NULL;
  if (ready != &model) {
    ready = &model;
    cupMakeRamp(cupRamp[1], model.color);
    cupMakeRamp(cupRamp[2], model.lining);
  }
  const int left = cx - cupW / 2, top = cy - cupH / 2;
  float rest = 1 - constrain(progress, 0.0f, 1.0f);
  float yaw = -TWO_PI * rest * rest * 1.15f, pitch = cupPitch + 0.6f * rest * rest * rest * rest;
  float tall = 0;
  for (int i = 0; i < model.points; i++) tall = max(tall, model.profile[i].y);
  CupView view = {model.size * (1 - 0.12f * rest * rest * rest), uiCos(yaw), uiSin(yaw), uiCos(pitch), uiSin(pitch),
                  tall * 0.5f, model.glass};

  const int marks = 60;
  for (int i = 0; i < marks; i++) {
    float t = TWO_PI * i / marks - HALF_PI, sx, sy;
    CupView still = view;
    still.cy = 1;
    still.cs = 0;
    still.place(1.2f * uiCos(t), 0, -1.2f * uiSin(t), sx, sy);
    bool done = i < progress * marks;
    uiSpot(left + sx, top + sy, done ? 1.3f : 0.8f, done ? uiEven : uiSteel, done ? 255 : 110);
  }

  cupVertexCount = cupStripCount = 0;
  cupLathe(view, model);
  if (model.handle) cupHandle(view, model.handle, model.handlePoints);

  for (int band = 0; band < cupH; band += cupBand) {
    int from = band * 2;
    bool used = false;
    for (int n = 0; n < cupStripCount; n++) {
      const CupStrip &s = cupStrips[n];
      if (s.bottom < from * 16 || s.top >= (from + cupBand * 2) * 16) continue;
      if (!used) {
        memset(cupSamples, 0, sizeof(cupSamples));
        memset(cupDepth, 0, sizeof(cupDepth));
        used = true;
      }
      const CupVertex *a = cupVertices + s.a, *b = cupVertices + s.b;
      for (int k = 0; k < s.quads; k++) {
        int high = min(min(a[k].y, a[k + 1].y), min(b[k].y, b[k + 1].y));
        int low = max(max(a[k].y, a[k + 1].y), max(b[k].y, b[k + 1].y));
        if (low < from * 16 || high >= (from + cupBand * 2) * 16) continue;
        cupTriangle(a[k], b[k], b[k + 1], s.ink, model.glass, from);
        cupTriangle(a[k], b[k + 1], a[k + 1], s.ink, model.glass, from);
      }
    }
    if (used) cupResolve(left, top, band);
  }
  if (model.decal) cupDrawDecal(view, model, left, top);
}
