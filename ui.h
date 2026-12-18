// Interfaz gráfica (ui5): todo lo que se dibuja en la pantalla AMOLED de 536x240.
// Se incluye desde pascale.ino después de las variables globales, y también desde
// simulator/ para ver exactamente lo mismo en la PC. Aquí solo se dibuja: no lee
// sensores ni cambia ajustes.
#pragma once
#include "ui_fonts.h"

// ============================================================================
// COLORES: negro, papel y grises. El color es solo para las figuras y el arco del peso
// ============================================================================
#define UI_RGB(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
const uint16_t uiText1 = UI_RGB(232, 236, 232);   // Datos
const uint16_t uiText2 = UI_RGB(146, 149, 146);   // Etiquetas
const uint16_t uiSteel = UI_RGB(126, 124, 126);   // Líneas de las figuras
const uint16_t uiGhost = UI_RGB(92, 94, 92);      // Shot anterior, triángulos
const uint16_t uiTrack = UI_RGB(48, 50, 48);      // Fondo de medidores y perillas

// Una sola escala para el peso y el ritmo
const uint16_t uiLow = UI_RGB(58, 108, 255);      // Falta, o va lento
const uint16_t uiNear = UI_RGB(30, 220, 190);     // A medio camino: mezclar azul y lima da gris
const uint16_t uiEven = UI_RGB(204, 255, 62);     // Justo
const uint16_t uiHigh = UI_RGB(255, 82, 58);      // Pasado, o va rápido

const int uiLeft = 20;
const int uiRight = WIDTH - 20;

// ============================================================================
// TEXTO (suavizado, posicionado por la línea base)
// ============================================================================
enum UiAlign { UI_LEFT, UI_CENTER, UI_RIGHT };

// Iconos: son caracteres de font14 y font18 (ver tools/make_fonts.py)
#define UI_TIME "\uE000"
#define UI_WEIGHT "\uE001"
#define UI_TEMP "\uE002"
#define UI_UP "\uE003"
#define UI_DOWN "\uE004"
#define UI_FLAT "\uE005"
#define UI_POWER "\uE006"
#define UI_BOX "\uE007"

static uint16_t uiNextCode(const char *&p) {
  uint8_t c = *p++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && *p) return ((c & 0x1F) << 6) | (*p++ & 0x3F);
  if ((c & 0xF0) == 0xE0 && p[0] && p[1]) {
    uint16_t code = ((c & 0x0F) << 12) | ((p[0] & 0x3F) << 6) | (p[1] & 0x3F);
    p += 2;
    return code;
  }
  return '?';
}

static const UiGlyph *uiFindGlyph(const UiFont &font, uint16_t code) {
  int lo = 0, hi = font.count - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    if (font.glyphs[mid].code == code) return &font.glyphs[mid];
    if (font.glyphs[mid].code < code) lo = mid + 1;
    else hi = mid - 1;
  }
  return NULL;
}

static int uiTextWidth(const UiFont &font, const char *text) {
  int width = 0;
  while (*text) {
    const UiGlyph *g = uiFindGlyph(font, uiNextCode(text));
    if (g) width += g->advance;
  }
  return width;
}

static bool uiIsIcon(const char *text) {
  return (uint8_t)text[0] == 0xEE;
}

// Líneas y puntos en posiciones con decimales, para que las figuras se muevan sin brincos.
// Escriben directo en la memoria de la pantalla: son miles por cuadro
static uint16_t *uiFrame = NULL;

// Gris de 0 a 63. Rojo y azul salen del verde: mezclados aparte, los grises se tiñen
static int uiGray(uint16_t color) {
  return color >> 5 & 63;
}

static void uiPut(uint16_t &pixel, int gray) {  // Con los bytes al revés, como los pide la pantalla
  if (gray) gray |= 1;  // Impar = el más neutro: hay el doble de verdes que de rojos y azules
  uint16_t color = gray >> 1 << 11 | gray << 5 | gray >> 1;
  pixel = (color >> 8) | (color << 8);
}

static bool uiIsGray(uint16_t color) {
  return color >> 11 == (color & 31) && (color >> 6 & 31) == (color & 31);
}

// Capa: mientras está puesta, corre y desvanece todo lo que se dibuja
static int uiLayerX = 0, uiLayerY = 0, uiLayerLight = 256;

// in: 0 = fuera, corrido dx, dy; 1 = en su lugar. Sin parámetros, quita la capa
static void uiLayer(float in = 1, int dx = 0, int dy = 0) {
  uiLayerX = lroundf(dx * (1 - in));
  uiLayerY = lroundf(dy * (1 - in));
  uiLayerLight = in * 256;
}

// Lente: mueve, estira y acuesta lo que se dibuja con uiLine y uiSpot, de (x, y) a (toX, toY)
struct UiLens { float x, y, toX, toY, wide, high; };
static const UiLens *uiLens = NULL;

static void uiThroughLens(float &x, float &y) {
  x = uiLens->toX + (x - uiLens->x) * uiLens->wide;
  y = uiLens->toY + (y - uiLens->y) * uiLens->high;
}

// alpha: 0-255. Mezcla con lo que ya está dibujado
static void uiMix(int x, int y, uint16_t color, int alpha) {
  x += uiLayerX;
  y += uiLayerY;
  alpha = alpha * uiLayerLight >> 8;
  if (alpha <= 0 || x < 0 || y < 0 || x >= WIDTH || y >= HEIGHT) return;
  uint16_t &pixel = uiFrame[y * WIDTH + x];
  uint16_t under = (pixel >> 8) | (pixel << 8);
  if (uiIsGray(color) && uiIsGray(under)) {
    uiPut(pixel, uiGray(under) + (((uiGray(color) - uiGray(under)) * min(256, alpha + (alpha >> 7)) + 128) >> 8));
    return;
  }
  uint16_t mixed = alpha >= 255 ? color : sprite.alphaBlend(alpha, color, under);
  pixel = (mixed >> 8) | (mixed << 8);
}

// -1 = uiLow, 0 = uiEven, 1 = uiHigh
static uint16_t uiTone(float value) {
  value = constrain(value, -1.0f, 1.0f);
  if (value >= 0) return sprite.alphaBlend(value * 255, uiHigh, uiEven);
  if (value > -0.5f) return sprite.alphaBlend(-value * 2 * 255, uiNear, uiEven);
  return sprite.alphaBlend((-value * 2 - 1) * 255, uiLow, uiNear);
}

static void uiFill(int x, int y, int w, int h, uint16_t color) {
  for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) uiMix(x + i, y + j, color, 255);
}

static void uiLine(float x0, float y0, float x1, float y1, uint16_t color, int alpha) {
  if (uiLens) {
    uiThroughLens(x0, y0);
    uiThroughLens(x1, y1);
  }
  bool steep = fabsf(y1 - y0) > fabsf(x1 - x0);
  if (steep) { std::swap(x0, y0); std::swap(x1, y1); }
  if (x0 > x1) { std::swap(x0, x1); std::swap(y0, y1); }
  int from = lroundf(x0), to = lroundf(x1);
  float slope = to > from ? (y1 - y0) / (x1 - x0) : 0;
  float y = y0 + slope * (from - x0);
  for (int x = from; x < to; x++, y += slope) {
    int row = floorf(y), below = (y - row) * alpha;
    if (steep) { uiMix(row, x, color, alpha - below); uiMix(row + 1, x, color, below); }
    else { uiMix(x, row, color, alpha - below); uiMix(x, row + 1, color, below); }
  }
}

static void uiSpot(float x, float y, float radius, uint16_t color, int alpha) {
  if (uiLens) uiThroughLens(x, y);
  float reach = radius + 0.5f;
  for (int yy = ceilf(y - reach); yy <= y + reach; yy++) {
    for (int xx = ceilf(x - reach); xx <= x + reach; xx++) {
      float away = sqrtf((xx - x) * (xx - x) + (yy - y) * (yy - y));
      uiMix(xx, yy, color, min(1.0f, max(0.0f, reach - away)) * alpha);
    }
  }
}

// Seno de tabla: las figuras piden miles por cuadro
static float uiSin(float angle) {
  const int size = 512;
  static float table[size + 1];
  static bool ready = false;
  if (!ready) {
    for (int i = 0; i <= size; i++) table[i] = sinf(i * TWO_PI / size);
    ready = true;
  }
  float at = angle * (size / TWO_PI);
  int i = floorf(at);
  float rest = at - i;
  i &= size - 1;
  return table[i] + (table[i + 1] - table[i]) * rest;
}

static float uiCos(float angle) {
  return uiSin(angle + HALF_PI);
}

// Devuelve la x donde termina el texto
static int uiDrawText(int x, int y, const UiFont &font, const char *text, uint16_t color,
                      UiAlign align = UI_LEFT) {
  if (align != UI_LEFT) x -= uiTextWidth(font, text) / (align == UI_CENTER ? 2 : 1);
  while (*text) {
    const UiGlyph *g = uiFindGlyph(font, uiNextCode(text));
    if (!g) continue;
    const uint8_t *alpha = font.alpha + g->offset;
    int i = 0;
    for (int row = 0; row < g->h; row++) {
      for (int col = 0; col < g->w; col++, i++) {
        int a = (i & 1) ? (alpha[i >> 1] & 0x0F) : (alpha[i >> 1] >> 4);
        uiMix(x + g->dx + col, y + g->dy + row, color, a * 17);
      }
    }
    x += g->advance;
  }
  return x;
}

static int uiDrawText(int x, int y, const UiFont &font, const String &text, uint16_t color,
                      UiAlign align = UI_LEFT) {
  return uiDrawText(x, y, font, text.c_str(), color, align);
}

// Recorta con "…" lo que no quepa en maxWidth
static String uiFit(const UiFont &font, const String &text, int maxWidth) {
  if (uiTextWidth(font, text.c_str()) <= maxWidth) return text;
  String out;
  int room = maxWidth - uiTextWidth(font, "…");
  for (const char *p = text.c_str(); *p;) {
    const char *start = p;
    const UiGlyph *g = uiFindGlyph(font, uiNextCode(p));
    room -= g ? g->advance : 0;
    if (room < 0) break;
    while (start < p) out += *start++;
  }
  return out + "…";
}

// Fila "etiqueta ........ valor" entre x0 y x1
static void uiRow(int x0, int x1, int y, const char *label, const String &value, const UiFont &font = font18) {
  int labelEnd = uiDrawText(x0, y, font14, label, uiText2);
  uiDrawText(x1, y, font, uiFit(font, value, x1 - labelEnd - 8), uiText1, UI_RIGHT);
}

// Los textos del sketch empiezan con mayúscula; la pantalla va toda en minúsculas
static String uiLower(const char *text) {
  String out;
  for (; *text; text++) out += (char)(*text >= 'A' && *text <= 'Z' ? *text + 32 : *text);
  return out;
}

// ============================================================================
// PIEZAS
// ============================================================================
// Curva suavizada y = yAt(x) con el color de toneAt(x), una columna a la vez. Se salta las
// columnas donde yAt es NAN
template <typename F, typename C>
static void uiToneCurve(int x0, int x1, int yMin, int yMax, float width, F yAt, C toneAt) {
  float yPrev = NAN, y = yAt(x0);
  for (int x = x0; x <= x1; x++) {
    float yNext = x < x1 ? yAt(x + 1) : NAN;
    if (!isnan(y)) {
      uint16_t color = toneAt(x);
      float a = isnan(yPrev) ? y : yPrev, b = isnan(yNext) ? y : yNext;
      float slope = (b - a) / ((isnan(yPrev) || isnan(yNext)) ? 1.0f : 2.0f);
      float stretch = sqrtf(1 + slope * slope);
      float reach = (width / 2 + 0.5f) * stretch;
      // En un salto brusco el trazo no pasa de los puntos vecinos
      int top = max(yMin, (int)floorf(max(y - reach, min(y, min(a, b)) - width / 2)));
      int bottom = min(yMax, (int)ceilf(min(y + reach, max(y, max(a, b)) + width / 2)));
      for (int yy = top; yy <= bottom; yy++) {
        float cover = width / 2 + 0.5f - fabsf(yy - y) / stretch;
        uiMix(x, yy, color, (int)(constrain(cover, 0.0f, 1.0f) * 255));
      }
    }
    yPrev = y;
    y = yNext;
  }
}

template <typename F>
static void uiCurve(int x0, int x1, int yMin, int yMax, float width, uint16_t color, F yAt) {
  uiToneCurve(x0, x1, yMin, yMax, width, yAt, [=](int) { return color; });
}

// Caja de número: triángulo y valor
static int uiNumber(int x, int y, const String &value, const UiFont &font = font18, UiAlign align = UI_LEFT,
                    uint16_t color = uiText1) {
  if (align == UI_RIGHT) x -= uiTextWidth(font, UI_BOX) + uiTextWidth(font, value.c_str());
  x = uiDrawText(x, y, font, UI_BOX, uiGhost);
  return uiDrawText(x, y, font, value, color);
}

// Casilla: llena = se cumple
static void uiToggle(int x, int y, int side, bool on) {
  uint16_t edge = on ? uiText1 : uiSteel;
  uiFill(x, y, side, 1, edge);
  uiFill(x, y + side - 1, side, 1, edge);
  uiFill(x, y + 1, 1, side - 2, edge);
  uiFill(x + side - 1, y + 1, 1, side - 2, edge);
  if (on) uiFill(x + 3, y + 3, side - 6, side - 6, uiText1);
}

static void uiPointer(int x, int y, int direction, uint16_t color) {  // Triángulo acostado con la punta en x
  for (int row = -5; row <= 5; row++) {
    int length = 8 * (5 - abs(row)) / 5;
    uiFill(direction > 0 ? x - 8 : x + 8 - length, y + row, length + 1, 1, color);
  }
}

// Medidor vertical
static void uiMeter(int x, int y0, int y1, float fraction, uint16_t color = uiText1) {
  const int w = 12;
  int top = y1 - lroundf(constrain(fraction, 0.0f, 1.0f) * (y1 - y0));
  uiFill(x, y0, w, top - y0, uiTrack);
  uiFill(x, top, w, y1 - top, color);
}

static float uiHash(uint32_t n);  // En art.h

// Onda de radio: más alta y más lima con mejor señal. Sin red queda plana, con chispazos de ruido
static void uiWifi(int x, int y) {
  const int width = 38;
  float now = millis() / 1000.0f, strength = constrain((wifiStrength + 92) / 45.0f, 0.0f, 1.0f);
  uint16_t tone = uiTone(strength - 1);
  bool crackle = fmodf(now, 1.3f) < 0.25f;
  float before = 0;
  for (int i = 0; i <= width; i++) {
    float body = uiSin(i * PI / width), v = 0;  // Se apaga hacia las puntas
    if (wifiConnected) v = (2 + 9 * strength) * body * uiSin(i * 0.62f - now * 7) * (0.65f + 0.35f * uiSin(i * 0.16f - now * 2.3f));
    else if (crackle) v = (uiHash(i + (int)(now * 16) * 97) - 0.5f) * 9 * body;
    uint16_t ink = wifiConnected ? sprite.alphaBlend(min(255.0f, fabsf(v) * 24), tone, uiText2) : uiSteel;
    if (i) uiLine(x + i - 1, y + before, x + i, y + v, ink, 255);
    before = v;
  }
}

// ============================================================================
// DATOS
// ============================================================================
// Contra la meta: -1 = falta, 0 = justo (de -1 g a +4 g), 1 = pasado
static int uiWeightState(float grams, float target) {
  return grams > target + 4 ? 1 : (grams > target - 1 ? 0 : -1);
}

// El color de ese peso: se va acercando a uiEven conforme llega a la meta
static uint16_t uiWeightTone(float grams, float target) {
  if (grams > target + 4) return uiTone((grams - target - 4) / (target * 0.1f));
  return uiTone(min(0.0f, (grams - target + 1) / (target - 1)));
}

// El color de esa temperatura: uiEven en el rango para café
static uint16_t uiTempTone(float t) {
  return uiTone(t > optimalMax ? (t - optimalMax) / 12 : min(0.0f, (t - optimalMin) / 60));
}

static String uiSigned(float value, int decimals) {
  String text(fabsf(value), decimals);
  if (atof(text.c_str()) == 0) return text;  // Evita "-0"
  return (value < 0 ? "-" : "+") + text;
}

static String uiTemp(float t) {
  return tempSensorOk ? String(t, 1) + "°" : String("--");
}

// Oscilación de la temperatura en los últimos stabilitySeconds; false si aún no hay datos
static bool uiTempSwing(float &swing) {
  if (startupTime < (unsigned long)stabilitySeconds || !tempSensorOk) return false;
  float lo = 1000, hi = -1000;
  for (int i = 1; i <= stabilitySeconds; i++) {
    float t = records[(recordIndex - i + maxRecords) % maxRecords];
    lo = min(lo, t);
    hi = max(hi, t);
  }
  swing = hi - lo;
  return true;
}

// Grados que cambió en 10 s
static float uiTempChange() {
  return temp - records[(recordIndex - 10 + maxRecords) % maxRecords];
}

// Un triángulo si cambia despacio, dos si cambia rápido
static String uiTempStatus() {
  if (!tempSensorOk) return "sin sensor";
  if (boilerOff) return "apagada";
  if (temp > steamTemp) return "vapor";
  if (startupTime < 10) return "midiendo";
  float change = uiTempChange();
  const char *arrow = change > 0.15f ? UI_UP : (change < -0.15f ? UI_DOWN : UI_FLAT);
  return String(arrow) + (fabsf(change) >= 1 ? arrow : "");
}

// Icono, tendencia (verde = sube, rojo = baja, blanco = estable) y casilla: llena si la temperatura
// sirve para café
static void uiTempHead(int x, int y) {
  int end = uiDrawText(x, y, font18, UI_TEMP, uiText2);
  String status = uiTempStatus();
  bool up = !strncmp(status.c_str(), UI_UP, strlen(UI_UP)), down = !strncmp(status.c_str(), UI_DOWN, strlen(UI_DOWN));
  end = uiDrawText(end + 4, y, uiIsIcon(status.c_str()) ? font18 : font14, status, up ? uiEven : (down ? uiHigh : uiText1));
  if (tempSensorOk) uiToggle(end + 8, y - 12, 12, temp >= optimalMin && temp <= optimalMax);
}

static float uiShotSeconds(const ShotData &shot) {
  return shot.samples * shotSampleMs / 1000.0f;
}

static String uiDuration(unsigned long seconds) {
  char text[12];
  snprintf(text, sizeof(text), "%d:%02d h", (int)(seconds / 3600), (int)(seconds / 60 % 60));
  return text;
}

static float uiShotGrams(const ShotData &shot) {
  if (shot.finalWeight > 0) return shot.finalWeight;
  return shot.samples > 0 ? shot.weights[shot.samples - 1] : 0;
}

#include "art.h"

// Cómo se llama cada botón en pantalla: los de la placa y la tara, o los cuatro táctiles
#ifdef PASCALE_HORIZON  // Sin botones: un toque, deslizar hacia arriba o abajo, y deslizar de lado
static const char *keyOk() { return "toca"; }
static const char *keyNext() { return UI_UP UI_DOWN; }
static const char *keyMenu() { return "desliza"; }
static const char *keyLeft() { return "izquierda"; }
static const char *keyRight() { return "derecha"; }
#else
static const char *keyOk() { return touchKeys ? "tara" : "boot"; }
static const char *keyNext() { return touchKeys ? "- +" : "tara"; }
static const char *keyMenu() { return touchKeys ? "modo" : "menú"; }
static const char *keyLeft() { return touchKeys ? "-" : "boot"; }   // En los juegos
static const char *keyRight() { return touchKeys ? "+" : "menú"; }
#endif

#include "cup3d.h"

// ============================================================================
// GRÁFICAS
// ============================================================================
struct UiPlot {
  int x0, y0, x1, y1;          // Área de dibujo, sin las etiquetas
  float maxSeconds, maxGrams;
};

static int uiPlotX(const UiPlot &p, float seconds) {
  return p.x0 + lroundf(seconds / p.maxSeconds * (p.x1 - p.x0));
}

static float uiPlotY(const UiPlot &p, float fraction) {
  return p.y1 - constrain(fraction, 0.0f, 1.0f) * (p.y1 - p.y0);
}

static void uiShotAxes(const UiPlot &p) {
  int gramStep = p.maxGrams > 90 ? 40 : 20;
  for (int g = 0; g < p.maxGrams; g += gramStep) {
    uiDrawText(p.x0 - 8, lroundf(uiPlotY(p, g / p.maxGrams)) + 5, font14, String(g), uiText2, UI_RIGHT);
  }
  int secondStep = p.maxSeconds > 60 ? 20 : 10;
  for (int s = 0; s <= p.maxSeconds; s += secondStep) {
    uiDrawText(uiPlotX(p, s), p.y1 + 22, font14, String(s), uiText2, s == 0 ? UI_LEFT : UI_CENTER);
  }
}

// Valor interpolado de una serie de muestras en la columna x, o NAN fuera de ella
static float uiSampleAt(const UiPlot &p, const float *values, int samples, int x) {
  float i = (x - p.x0) / (float)(p.x1 - p.x0) * p.maxSeconds * 1000 / shotSampleMs;
  if (samples < 2 || i > samples - 1) return NAN;
  int a = (int)i, b = min(a + 1, samples - 1);
  return values[a] + (values[b] - values[a]) * (i - a);
}

static void uiFlowCurve(const UiPlot &p, const float *weights, int samples, int shown) {
  uiCurve(p.x0, p.x1, p.y0, p.y1 + 1, 1.8f, uiText2, [&](int x) -> float {
    int i = (x - p.x0) / (float)(p.x1 - p.x0) * p.maxSeconds * 1000 / shotSampleMs;
    if (i >= shown || samples < 3 || x / 5 % 2) return NAN;
    return uiPlotY(p, shotSmoothFlowAt(weights, samples, i) / shotGraphFlow);
  });
}

static void uiTempCurve(const UiPlot &p, const float *temps, int samples) {
  uiCurve(p.x0, p.x1, p.y0, p.y1 + 1, 1, uiText2, [&](int x) {
    float t = uiSampleAt(p, temps, samples, x);
    return isnan(t) ? NAN : uiPlotY(p, (t - minTemp) / (float)(maxTemp - minTemp));
  });
}

// Un shot como relieve. La cresta es la curva del peso, del color del ritmo que llevaba; por
// atrás la tela llega al shot anterior y por adelante cae al piso. La línea punteada es el
// ritmo ideal y termina en el aro: ahí debe caer el último punto
static void uiShotCurves(const UiPlot &p, const ShotData &shot, const ShotData &compare, int shown, float target) {
  const int back = 5, front = 5, most = 40;  // Renglones detrás y delante de la cresta
  const float backX = 12, backY = -26, frontY = 7;
  int drawn = min(shot.samples, shown), before = min(compare.samples, shown);
  target = max(1.0f, target);
  uiShotAxes(p);

  // Altura en pixeles; al acabarse las muestras cae al piso
  auto heightAt = [&](const float *weights, int samples, float x) -> float {
    if (samples < 2) return 0;
    float end = p.x0 + (samples - 1) * shotSampleMs / 1000.0f / p.maxSeconds * (p.x1 - p.x0);
    float grams = x < end ? uiSampleAt(p, weights, samples, x) : weights[samples - 1];
    return (p.y1 - uiPlotY(p, grams / p.maxGrams)) * (x < end ? 1 : expf((end - x) / 6));
  };
  auto toneAt = [&](float x) -> uint16_t {
    float seconds = min((x - p.x0) / (p.x1 - p.x0) * p.maxSeconds, max(0, drawn - 1) * shotSampleMs / 1000.0f);
    float part = drawn ? max(0.0f, shot.weights[min(drawn - 1, (int)(seconds * 1000 / shotSampleMs))] / target) : 0;
    float time = seconds / optimalShotSeconds;
    return uiTone(uiPaceAhead((uiPaceTime(part) - time) * optimalShotSeconds) * uiPaceSure(part, time));
  };

  int columns = min(most, (p.x1 - p.x0) / 8 + 1);
  float high[most], past[most], px[most], py[most];
  uint16_t tone[most];
  for (int k = 0; k < columns; k++) {
    float x = p.x0 + (p.x1 - p.x0) * k / (columns - 1.0f);
    high[k] = heightAt(shot.weights, drawn, x);
    past[k] = heightAt(compare.weights, before, x);
    tone[k] = toneAt(x);
  }
  for (int r = -back; r <= front; r++) {  // De atrás hacia el frente
    float z = r < 0 ? -r / (float)back : r / (float)front;
    float pull = (1 / (1 + z * z * 9) - 0.1f) / 0.9f;
    int light = r < 0 ? 170 - 80 * z : 170;
    for (int k = 0; k < columns; k++) {
      float h = r < 0 ? high[k] + (past[k] - high[k]) * z : high[k] * pull;
      float x = p.x0 + (p.x1 - p.x0) * k / (columns - 1.0f) + (r < 0 ? backX * z : 0);
      float y = p.y1 + (r < 0 ? backY : frontY) * z - h;
      uint16_t ink = sprite.alphaBlend(min(1.0f, h / 14) * (r < 0 ? 1 - z : 0.35f + 0.65f * pull) * 255, tone[k], uiGhost);
      if (k && r) uiLine(px[k - 1], py[k - 1], x, y, ink, light);
      // px, py: el punto anterior del renglón y, adelante, los del renglón de atrás
      if (r > -back) uiLine(px[k], py[k], x, y, ink, light * 0.55f);
      px[k] = x;
      py[k] = y;
    }
  }
  if (before > 1) {  // El shot anterior, en la orilla de atrás
    uiCurve(p.x0 + backX, p.x1, 0, p.y1, 1.6f, uiText2, [&](int x) -> float {
      float grams = uiSampleAt(p, compare.weights, before, x - backX);
      return isnan(grams) || x / 2 % 2 ? NAN : uiPlotY(p, grams / p.maxGrams) + backY;
    });
  }

  for (float s = 0; s < optimalShotSeconds - 1; s += 0.8f) {
    uiSpot(uiPlotX(p, s), uiPlotY(p, uiPaceWeight(s / optimalShotSeconds) * target / p.maxGrams), 0.9f, uiEven, 190);
  }
  uiTempCurve(p, shot.temps, drawn);
  uiFlowCurve(p, shot.weights, shot.samples, drawn);
  uiToneCurve(p.x0, p.x1, p.y0, p.y1 + 1, 2.4f, [&](int x) {
    float grams = uiSampleAt(p, shot.weights, drawn, x);
    return isnan(grams) ? NAN : uiPlotY(p, grams / p.maxGrams);
  }, toneAt);
  for (int i = 50; i < drawn - 8; i += 50) {  // Un punto cada 5 s
    uiSpot(uiPlotX(p, i * shotSampleMs / 1000.0f), uiPlotY(p, shot.weights[i] / p.maxGrams), 2.8f, uiText1, 255);
  }

  bool whole = drawn == shot.samples && !(coffeeBtnState && &shot == &currentShot);
  float grams = drawn < 2 ? 0 : (whole ? uiShotGrams(shot) : shot.weights[drawn - 1]);
  bool there = whole && uiWeightState(grams, target) == 0 && fabsf(uiShotSeconds(shot) - optimalShotSeconds) <= shotTimeTolerance;
  uiGoalRing(uiPlotX(p, optimalShotSeconds), uiPlotY(p, (target + 1.5f) / p.maxGrams), there);
  if (drawn < 2) return;
  int x = uiPlotX(p, (drawn - 1) * shotSampleMs / 1000.0f);
  float y = uiPlotY(p, grams / p.maxGrams);
  // Termina en el peso final: lo que goteó con la bomba apagada
  uiLine(x, uiPlotY(p, shot.weights[drawn - 1] / p.maxGrams), x, y, uiText1, 200);
  uiSpot(x, y, 4.5f, whole ? uiWeightTone(grams, target) : toneAt(x), 255);
}

// Temperatura de la caldera: la misma tela del pozo, extendida en el tiempo. El plano es la
// temperatura ideal; el frío la hunde y el vapor la levanta. La cresta es la curva exacta, con
// un punto por minuto y más gruesa con la bomba andando. Recién encendida avanza desde el
// minuto 0; después son los últimos 10 minutos
static void uiTempHistory(int x0, int y0, int x1, int y1) {
  float lo = optimalMin - 5, hi = optimalMax + 5;
  int first = maxRecords;  // Primer registro con datos: recién encendida hay huecos en 0
  // Precalentando, la gráfica empieza cuando la caldera empezó a calentar
  int window = preheating() ? min((unsigned long)maxRecords, startupTime - heatingSince) : maxRecords;
  for (int i = maxRecords - 1; i >= maxRecords - window; i--) {
    float t = records[(recordIndex + i) % maxRecords];
    if (t <= 0) break;
    lo = min(lo, t);
    hi = max(hi, t);
    first = i;
  }
  int filled = maxRecords - first;
  bool warmingUp = filled < maxRecords;
  int step = hi - lo > 120 ? 40 : (hi - lo > 30 ? 20 : 10);
  lo = floorf(lo / 5) * 5;
  hi = ceilf(hi / 5) * 5;
  auto yAt = [&](float t) { return y1 - (t - lo) / (hi - lo) * (y1 - y0); };
  auto recordAt = [&](int i) { return records[(recordIndex + first + i) % maxRecords]; };
  auto xOf = [&](int i) { return x0 + (x1 - x0) * (float)i / maxRecords; };
  float now = millis() / 1000.0f;
  float plane = yAt((optimalMin + optimalMax) / 2), xNow = xOf(filled);

  for (int t = ceilf(lo / step) * step; t <= hi; t += step) {
    uiDrawText(x0 - 8, lroundf(yAt(t)) + 5, font14, String(t), uiText2, UI_RIGHT);
  }
  uiDrawText(x0, y1 + 18, font14, warmingUp ? "0" : "-10 min", uiText2);
  if (warmingUp || x1 - x0 > 300) uiDrawText((x0 + x1) / 2, y1 + 18, font14, warmingUp ? "5" : "-5", uiText2, UI_CENTER);
  uiDrawText(x1, y1 + 18, font14, warmingUp ? "10 min" : "0", uiText2, UI_RIGHT);

  // La tela: renglones de atrás hacia el frente; la cresta es el de en medio
  const int rows = 11, most = 48;
  int columns = min(most, (x1 - x0) / 8 + 1);
  float lift[most], px[most], py[most];
  uint16_t tone[most];
  for (int k = 0; k < columns; k++) {
    int i = k * maxRecords / (columns - 1);
    float t = filled ? recordAt(min(i, filled - 1)) : 0;
    lift[k] = filled ? yAt(t) - plane : 0;
    tone[k] = filled ? uiTempTone(t) : uiGhost;
    if (i >= filled) {  // Lo que falta por medir regresa al plano
      float calm = filled ? expf((xNow - xOf(i)) / 14) : 0;
      lift[k] *= calm;
      tone[k] = sprite.alphaBlend(calm * 255, tone[k], uiGhost);
    }
  }
  for (int r = 0; r < rows; r++) {
    float z = r / (rows - 1.0f) * 2 - 1;  // -1 = atrás, 1 = al frente
    float pull = (1 / (1 + z * z * 14) - 0.0667f) / 0.9333f;
    float wide = 1 + z * (z < 0 ? 0.17f : 0.03f);
    int light = 130 + 60 * z;
    for (int k = 0; k < columns; k++) {
      float along = x0 + (x1 - x0) * k / (columns - 1.0f);
      float x = (x0 + x1) / 2.0f + (along - (x0 + x1) / 2.0f) * wide;
      float y = plane + z * (z < 0 ? 28 : 22) + lift[k] * pull + 1.6f * (1 - pull) * uiSin(along * 0.045f + now * 1.6f + z * 2);
      uint16_t ink = sprite.alphaBlend(60 + 195 * pull, tone[k], uiSteel);
      if (k && r != rows / 2) uiLine(px[k - 1], py[k - 1], x, y, ink, light);
      // px, py: el punto anterior del renglón y, adelante, los del renglón de atrás
      if (r) uiLine(px[k], py[k], x, y, ink, light * 0.6f);
      px[k] = x;
      py[k] = y;
    }
  }

  // Rango para café
  for (int x = x0; x <= x1; x += 7) {
    uiSpot(x, yAt(optimalMin), 0.8f, uiEven, 150);
    uiSpot(x, yAt(optimalMax), 0.8f, uiEven, 150);
  }

  auto indexAt = [&](int x) { return min(maxRecords - 1, (x - x0) * maxRecords / (x1 - x0)); };
  for (int pass = 0; pass < 2; pass++) {  // Segunda pasada: solo los tramos con la bomba andando
    uiToneCurve(x0, x1, y0 - 2, y1 + 2, pass ? 5 : 2, [&](int x) -> float {
      int i = indexAt(x);
      if (i >= filled || (pass && !brewRecords[(recordIndex + first + i) % maxRecords])) return NAN;
      return yAt(recordAt(i));
    }, [&](int x) { return uiTempTone(recordAt(indexAt(x))); });
  }
  // Los puntos caminan con la curva: cada uno es un registro fijo
  for (int i = warmingUp ? 0 : 60 - startupTime % 60; i < filled - 8; i += 60) {
    if (i > 0) uiSpot(xOf(i), yAt(recordAt(i)), 2.8f, uiText1, 255);
  }
  if (!filled) return;
  float t = recordAt(filled - 1);
  uiGoalRing(max(xNow, x0 + 22.0f), plane, tempSensorOk && t >= optimalMin && t <= optimalMax);
  uiSpot(xNow, yAt(t), 4.5f, uiTempTone(t), 255);
}

// ============================================================================
// VISTA PRINCIPAL: peso a la izquierda; a la derecha, la caldera. En un shot, la figura
// ============================================================================
// El peso hunde una malla, como un pozo de gravedad. La punta llega al aro en la meta; si se
// pasa, lo atraviesa. Al apoyar o quitar algo, la onda viaja del centro a la orilla
const int wellX = 112;
const int wellY = UI_AT(116, 94);
const int wellRings = 14;
const float wellGoal = UI_AT(74, 56);  // Pixeles que baja la punta con el peso ideal
enum UiWellMode { WELL_WEIGHT, WELL_TARE, WELL_STEAM, WELL_OFF, WELL_PLAIN };  // PLAIN: progress es el uiTone
static float uiWellKick = 0;  // Golpe pendiente en el centro de la malla

static void uiWell(float grams, float target, UiWellMode mode, float progress) {
  static UiMembrane<wellRings> mesh;
  const float *depth = mesh.depth;
  static unsigned long last = 0;
  const int spokes = 24;
  float now = millis() / 1000.0f;
  float elapsed = min(0.1f, (millis() - last) / 1000.0f);
  last = millis();

  // Más allá de la meta se va frenando, para que una taza pesada no se salga de la pantalla
  float part = grams / target;
  if (part > 1.12f) part = 1.12f + 0.13f * (1 - expf((1.12f - part) * 2));
  part = max(part, -0.35f);  // Sin la taza con que se taró, la malla se levanta
  float radius[wellRings], rest[wellRings];
  for (int i = 0; i < wellRings; i++) {
    float out = i / (wellRings - 1.0f);
    radius[i] = 3 + 97 * powf(out, 1.25f);
    float pull = 1 / (1 + radius[i] * radius[i] / 420);
    rest[i] = part * wellGoal * max(0.0f, (pull - 0.04f) / 0.94f);
  }
  mesh.speed[0] += uiWellKick;
  uiWellKick = 0;
  mesh.move(rest, elapsed, [&](int i) {
    return mode == WELL_STEAM ? 1500 * uiSin(now * (7 + i % 3) + i * 2.4f) : 0.0f;  // Hierve
  });

  if (mode == WELL_WEIGHT && part > -0.35f) uiGoalRing(wellX, wellY + wellGoal, uiWeightState(grams, target) == 0);

  float px[spokes], py[spokes];
  for (int i = wellRings - 1; i >= 0; i--) {  // De la orilla al centro
    float sunk = depth[i] / wellGoal;
    uint16_t ink;
    if (mode == WELL_TARE) ink = 1 - i / (float)wellRings <= progress ? uiEven : uiGhost;
    else if (mode == WELL_STEAM) ink = sprite.alphaBlend(min(255.0f, 110 + fabsf(depth[i]) * 14), uiHigh, uiGhost);
    else if (mode == WELL_OFF) ink = uiGhost;
    else if (mode == WELL_PLAIN) ink = sprite.alphaBlend(min(1.0f, fabsf(sunk) * 7) * 255, uiTone(progress), uiSteel);
    else ink = sprite.alphaBlend(min(1.0f, fabsf(sunk) * 7) * 255, uiWeightTone(sunk * target, target), uiSteel);
    float x[spokes], y[spokes];
    for (int k = 0; k < spokes; k++) {
      float t = TWO_PI * k / spokes + now * 0.1f;
      x[k] = wellX + radius[i] * uiCos(t);
      y[k] = wellY + depth[i] + radius[i] * 0.25f * uiSin(t) + 1.1f * uiSin(radius[i] * 0.11f - now * 1.6f);
    }
    for (int k = 0; k < spokes; k++) {
      int next = (k + 1) % spokes;
      int light = 180 + 75 * uiSin(TWO_PI * k / spokes + now * 0.1f);  // Más clara al frente
      if (mode != WELL_OFF || k % 2) uiLine(x[k], y[k], x[next], y[next], ink, light);
      if (i < wellRings - 1 && (mode != WELL_OFF || (i + k) % 3 == 0)) uiLine(px[k], py[k], x[k], y[k], ink, light * 0.6f);
    }
    memcpy(px, x, sizeof(px));
    memcpy(py, y, sizeof(py));
  }

  if (mode == WELL_STEAM) {  // Burbujas que se desprenden
    for (int k = 0; k < 26; k++) {
      float life = fmodf(now * (0.35f + 0.3f * uiHash(k)) + uiHash(k + 50), 1);
      float x = wellX + (uiHash(k + 100) - 0.5f) * 150 + 6 * uiSin(now * 3 + k);
      uiSpot(x, wellY - life * 62, 2.4f - 1.6f * life, uiHigh, 255 * (1 - life));
    }
  } else if (mode != WELL_OFF) {  // La masa, en el fondo
    float mass = 2.5f + 2.5f * constrain(part, 0.0f, 1.2f);
    uiSpot(wellX, wellY + depth[0] - mass * 0.4f, mass, mode == WELL_TARE ? uiEven : (mode == WELL_PLAIN ? uiTone(progress) : uiWeightTone(grams, target)), 255);
  }
}

// ============================================================================
// PASO DE LA VISTA PRINCIPAL AL SHOT: la malla viaja al centro y se levanta de frente hasta que
// su orilla es la órbita, y el peso se muda a su lugar. Lo demás sale y entra por las orillas.
// Todo depende de uiTurn, así que de regreso es la misma animación al revés
// ============================================================================
const float turnMs = 900;
static float uiTurn = 0;     // 0 = principal, 1 = shot
static float uiPanelIn = 1;  // Panel derecho de la principal, al cambiar entre la caldera y la taza

// Avance de un elemento que se mueve entre esos dos momentos del paso, con arranque y freno suaves
static float uiPhase(float from, float to) {
  float t = constrain((uiTurn - from) / (to - from), 0.0f, 1.0f);
  return t * t * (3 - 2 * t);
}

// El disco que comparten las dos vistas: plano a la izquierda o de frente al centro. x, y, radius y
// flat describen cómo lo dibuja cada una
static UiLens uiTurnLens(float x, float y, float radius, float flat) {
  float t = uiPhase(0.05f, 0.85f);
  return {x, y, wellX + (artX - wellX) * t, wellY + (artY - wellY) * t - 10 * uiSin(t * PI),
          (100 + (artOrbit - 100) * t) / radius, (0.25f + 0.75f * t) / flat};
}

static String uiWeightText() {
  bool taring = tare || tareRequested;
  if (!scaleConnected || weight < -20) return "--";        // -20: se taró con la taza puesta y ya la quitaron
  return String(taring || fabsf(weight) < 0.05f ? 0 : weight, 1);  // Evita "-0.0"
}

static void uiGauge(int cupProgress) {
  float target = targetWeight();
  bool taring = tare || tareRequested, noCup = weight < -20;
  UiLens lens = uiTurnLens(wellX, wellY, 100, 0.25f);
  if (uiTurn > 0) uiLens = &lens;
  uiLayer(1 - uiPhase(0.35f, 0.85f));
  bool steam = temp > steamTemp && tempSensorOk;
  if (steam) {
    uiWell(0, target, WELL_STEAM, 0);
  } else {
    uiWell(scaleConnected && !taring ? weight * (1 - uiPhase(0, 0.6f)) : 0, target,
           !scaleConnected ? WELL_OFF : (cupProgress >= 0 ? WELL_TARE : WELL_WEIGHT), cupProgress / 100.0f);
  }
  uiLens = NULL;
  uiLayer(1 - uiPhase(0, 0.35f), 0, 14);
  if (steam) {
    uiDrawText(wellX, UI_AT(190, 160), font18, "vapor", uiText1, UI_CENTER);
    return;
  }
  uiDrawText(wellX, UI_AT(24, 14), font14, String(coffeeShotCounter), uiText2, UI_CENTER);
  if (uiTurn <= 0) uiDrawText(wellX, UI_AT(68, 52), font44, uiWeightText(), taring ? uiText2 : uiText1, UI_CENTER);
  const char *state = taring ? "tara" : !scaleConnected ? "sin báscula" : noCup ? "sin taza" : "";
  uiDrawText(wellX, UI_AT(176, 160), font14, state, uiText1, UI_CENTER);
  if (!*state && cupProgress < 0) uiNumber(wellX + 28, wellY + wellGoal + 6, String(target, 1), font18);

  String note;
  if (idleSeconds >= idleReminderSeconds) note = uiDuration(idleSeconds) + " sin uso";
  else if (descaleDue()) note = "toca descalcificar";
  else if (backflushDue()) note = "toca backflush";
  if (note.length()) {  // Pendiente: en negativo
    int w = uiTextWidth(font14, note.c_str()) + 12;
    uiFill(wellX - w / 2, UI_AT(216, 163), w, UI_AT(20, 17), uiText1);
    uiDrawText(wellX, UI_AT(231, 176), font14, note, TFT_BLACK, UI_CENTER);
  }
}

// Regla con un cursor: en medio = en ritmo, izquierda = lento, derecha = rápido
static void uiPaceSlider(int x0, int x1, int y, float secondsAhead) {
  int center = (x0 + x1) / 2, x = center + lroundf(constrain(secondsAhead / 10, -1.0f, 1.0f) * (x1 - x0 - 8) / 2);
  uiFill(x0, y, x1 - x0, 1, uiGhost);
  uiFill(center, y - 8, 1, 17, uiGhost);
  uiFill(x - 3, y - 7, 7, 15, uiText1);
}

// Durante el shot, y hasta shotHoldMs después: la figura al centro, el peso y el tiempo a los lados
static void uiShotScene() {
  const UiArt &art = uiArt;
  const int left = 54, right = WIDTH - 54, top = UI_AT(16, 12), bottom = UI_AT(224, 170);
  const int iconY = UI_AT(30, 22), bigY = UI_AT(78, 60), goalRow = UI_AT(104, 82), boxY = UI_AT(117, 91), lowY = UI_AT(202, 154), lastY = UI_AT(222, 174);
  bool ended = !coffeeBtnState, noScale = !scaleConnected && !ended;
  float target = currentShot.dose * currentShot.ratio, grams = ended ? uiShotGrams(currentShot) : (noScale ? 0 : weight);
  float seconds = ended ? art.seconds : timer;
  // Cada elemento entra un poco después que el anterior
  auto enter = [](int order, int dx) { uiLayer(uiPhase(0.4f + order * 0.06f, 0.7f + order * 0.06f), dx); };
  const int fromLeft = -70, fromRight = 70;

  UiLens lens = uiTurnLens(artX, artY, artOrbit, 1);
  if (uiTurn < 1) uiLens = &lens;
  uiLayer(uiPhase(0.3f, 0.8f));
  if (uiLayerLight) uiDrawArt(art);
  uiLens = NULL;
  uiLayer();

  const int goalY = bottom - (bottom - top) * 0.8f;
  const int meterTop = bottom - (bottom - top) * uiPhase(0.35f, 0.9f);  // Crecen desde abajo
  uiMeter(uiLeft - 4, meterTop, bottom, grams / target * 0.8f, uiWeightTone(grams, target));
  uiMeter(uiRight - 8, meterTop, bottom, art.seconds / optimalShotSeconds * 0.8f);
  enter(5, fromLeft);
  uiPointer(uiLeft + 11, goalY, -1, uiText1);
  enter(5, fromRight);
  uiPointer(uiRight - 11, goalY, 1, uiText1);

  int n = currentShot.samples;
  float flow = ended ? (art.seconds > 0 ? max(0.0f, grams) / art.seconds : 0) : (n ? shotFlowAt(currentShot.weights, n - 1) : 0);
  enter(0, fromLeft);
  uiDrawText(left, iconY, font18, UI_WEIGHT, uiText2);
  enter(1, fromLeft);
  uiNumber(left - 3, goalRow, String(target, 1), font18, UI_LEFT, uiText2);
  enter(2, fromLeft);  // Casilla llena = en la meta; al lado, lo que falta o sobra
  if (noScale) {
    uiDrawText(left, boxY + 12, font14, "sin báscula", uiText1);
  } else {
    uiToggle(left, boxY, 13, uiWeightState(grams, target) == 0);
    uiDrawText(left + 20, boxY + 12, font14, uiSigned(grams - target, 1), uiText2);
  }
  enter(3, fromLeft);
  uiNumber(uiDrawText(left, lowY, font14, "flujo", uiText2), lowY, String(flow, 1), font14);
  enter(4, fromLeft);
  uiNumber(uiDrawText(left, lastY, font14, "ratio", uiText2), lastY, String(max(0.0f, grams) / max(1.0f, currentShot.dose), 1), font14);

  enter(0, fromRight);
  uiDrawText(right, iconY, font18, UI_TIME, uiText2, UI_RIGHT);
  uiDrawText(right + 3, bigY, font44, String((int)seconds), uiText1, UI_RIGHT);
  enter(1, fromRight);
  uiNumber(right, goalRow, String((int)optimalShotSeconds), font18, UI_RIGHT, uiText2);
  enter(2, fromRight);
  float late = art.seconds - optimalShotSeconds;
  uiToggle(right - 13, boxY, 13, fabsf(late) <= shotTimeTolerance);
  uiDrawText(right - 20, boxY + 12, font14, uiSigned(late, 0), uiText2, UI_RIGHT);
  enter(3, fromRight);
  if (!noScale) {
    uiDrawText(right, UI_AT(160, 122), font14, "ritmo", uiText2, UI_RIGHT);
    uiPaceSlider(right - 84, right, UI_AT(174, 133), art.part > 0.08f || art.seconds > 10 ? art.secondsAhead : 0);
  }
  enter(4, fromRight);
  uiNumber(right, lowY, uiTemp(temp), font14, UI_RIGHT);
  enter(5, fromRight);
  uiNumber(right, lastY, String(coffeeShotCounter), font14, UI_RIGHT);
  uiLayer();

  if (uiTurn >= 1) {
    float shown = fabsf(grams) < 0.05f ? 0 : grams;
    uiDrawText(left - 3, bigY, font44, noScale ? String("--") : String(shown, fabsf(shown) >= 100 ? 0 : 1), uiText1);
  } else {  // El peso viaja desde su lugar en la vista principal
    float t = uiPhase(0.05f, 0.75f);
    String text = uiWeightText();
    int from = wellX - uiTextWidth(font44, text.c_str()) / 2;
    uiDrawText(lroundf(from + (left - 3 - from) * t), lroundf(UI_AT(68, 52) + (bigY - UI_AT(68, 52)) * t), font44, text, uiText1);
  }
}

// La gráfica de la caldera sale por abajo; el resto del panel, por la derecha
const int panelHeadY = UI_AT(26, 20), panelBigY = UI_AT(74, 60);
const int panelStart = 224;  // Hasta aquí llega el pozo del peso
const int panelEnd = 404;    // Horizon: donde acaban los datos del panel y empieza su gráfica
static void uiPanelGraph() {
  uiLayer(min(uiPanelIn, 1 - uiPhase(0.05f, 0.5f)), 0, 60);
  if (uiLayerLight) uiTempHistory(UI_AT(266, 452), UI_AT(94, 36), uiRight - 12, UI_AT(208, 140));
  uiLayer();
}

// Máquina lista: lo que importa es si la caldera está estable. El shot completo está en Historial
static void uiReadyPanel() {
  // En Horizon el último shot va debajo de la temperatura, y la gráfica a la derecha
  const int x = 236, tableX = UI_AT(404, x), tableEnd = UI_AT(uiRight, panelEnd);
  uiTempHead(x, panelHeadY);
  uiDrawText(x - 3, panelBigY, font44, uiTemp(temp), uiText1);
  bool hasShot = lastShot.samples > 0;
  uiDrawText(tableEnd, UI_AT(24, 98), font14, "último shot", uiText2, UI_RIGHT);
  uiRow(tableX, tableEnd, UI_AT(50, 124), UI_TIME, hasShot ? String((int)uiShotSeconds(lastShot)) + " s" : String("--"));
  uiRow(tableX, tableEnd, UI_AT(74, 150), UI_WEIGHT, hasShot ? String(uiShotGrams(lastShot), 1) + " g" : String("--"));
  uiPanelGraph();
}

static void uiPreheatPanel() {
  const int x = 236;
  int left = min(preheatSeconds - 1, preheatSeconds - (int)(startupTime - heatingSince));
  char clock[8];
  snprintf(clock, sizeof(clock), "%d:%02d", left / 60, left % 60);
  const int end = UI_AT(uiRight, panelEnd), labelY = UI_AT(26, 100);
  uiTempHead(x, panelHeadY);
  uiDrawText(x - 3, panelBigY, font44, uiTemp(temp), uiText1);
  int width = uiTextWidth(font18, UI_TIME);
  uiDrawText(end - width - 4, labelY - 2, font14, "lista en", uiText2, UI_RIGHT);
  uiDrawText(end, labelY, font18, UI_TIME, uiText2, UI_RIGHT);
  uiDrawText(end + 3, UI_AT(74, 146), font44, clock, uiText1, UI_RIGHT);
  uiPanelGraph();
}

static void uiSteamPanel() {
  uiTempHead(236, panelHeadY);
  uiDrawText(233, panelBigY, font44, uiTemp(temp), uiText1);
  uiPanelGraph();
}

// La taza reconocida, girando mientras se tara
static void uiCupPanel(int cupIndex, float progress) {
  const int cx = UI_AT(384, 400), textX = UI_AT(cx, 564), textY = UI_AT(196, 88);  // En Horizon, los textos a su derecha
  uiCup3d(cups[cupIndex].model, cx, UI_AT(87, 90), progress);
  uiDrawText(textX, textY, font18, "taza", uiText1, UI_CENTER);
  String part = String((int)(min(1.0f, progress) * 100)) + " %";
  int w = uiTextWidth(font14, "tara") + uiTextWidth(font14, UI_BOX) + uiTextWidth(font14, part.c_str());
  uiNumber(uiDrawText(textX - w / 2, textY + 24, font14, "tara", uiText2), textY + 24, part, font14);
}

// keep: 0-1, cuánta luz conserva lo que ya está dibujado de x0 a la derecha
static void uiDim(int x0, float keep) {
  uint32_t light = constrain(keep, 0.0f, 1.0f) * 256;
  if (light >= 256) return;
  for (int y = 0; y < HEIGHT; y++) {
    uint16_t *row = uiFrame + y * WIDTH;
    for (int x = x0; x < WIDTH; x++) {
      if (!row[x]) continue;
      uint16_t c = row[x] >> 8 | row[x] << 8;
      c = ((c >> 11) * light >> 8) << 11 | ((c >> 5 & 63) * light >> 8) << 5 | ((c & 31) * light >> 8);
      row[x] = c >> 8 | c << 8;
    }
  }
}

static void uiMainScene() {
  static unsigned long last = 0;
  static int cupShown = -1;       // Taza en el panel derecho, -1 = la caldera
  static float cupProgress = 0;
  bool cup = autoTareCup >= 0 && !coffeeBtnState, shot = !cup && showingShotGraph();
  int cupWanted = cup ? autoTareCup : -1;
  unsigned long gap = millis() - last;
  last = millis();
  if (gap > 400) {  // Viene de otra vista: sin animación, ya trae el cambio de canal
    uiTurn = shot;
    uiPanelIn = 1;
    cupShown = cupWanted;
  }
  // Al apagar la bomba, el shot tarda un instante en quedar registrado: que no empiece a salir
  static unsigned long shotAt = 0;
  if (shot) shotAt = millis();
  bool leaving = cup || millis() - shotAt > 250;
  uiTurn = constrain(uiTurn + (shot ? gap : (leaving ? -(float)gap : 0)) / turnMs, 0.0f, 1.0f);
  if (cupShown == cupWanted) {
    uiPanelIn = min(1.0f, uiPanelIn + gap / 250.0f);
  } else if ((uiPanelIn -= gap / 200.0f) <= 0) {
    uiPanelIn = 0;
    cupShown = cupWanted;
  }
  if (cup) cupProgress = (millis() - autoTareSince) / (float)autoTareMs;

  if (uiTurn < 1) {
    float in = min(uiPanelIn, 1 - uiPhase(0, 0.4f));
    if (cupShown >= 0 && in > 0) {
      uiCupPanel(cupShown, cupProgress);
      uiDim(220, in);
    } else if (in > 0) {
      uiLayer(in, 80);
      if (temp > steamTemp && tempSensorOk) uiSteamPanel();
      else if (preheating()) uiPreheatPanel();
      else uiReadyPanel();
    } else if (cupShown < 0) {
      uiPanelGraph();
    }
    uiLayer(1 - uiPhase(0, 0.35f), 0, -30);
    uiWifi(8, 19);
    uiGauge(cup ? autoTare : -1);
    uiLayer();
  }
  if (uiTurn > 0) uiShotScene();
}

// ============================================================================
// TEMPERATURA: en reposo los últimos 10 min; durante un shot, sus tres curvas en grande
// ============================================================================
static void uiTempScene(const ShotData &compare) {
  if (showingShotGraph()) {
    const int tableX = 384, headY = UI_AT(26, 20), bigY = UI_AT(74, 60);
    float grams = uiShotGrams(currentShot), target = currentShot.dose * currentShot.ratio;
    float flow = currentShot.samples ? shotFlowAt(currentShot.weights, currentShot.samples - 1) : 0;
    uiDrawText(uiLeft, headY, font18, UI_TIME, uiText2);
    uiDrawText(uiLeft - 3, bigY, font44, String(coffeeBtnState ? timer : (int)uiShotSeconds(currentShot)), uiText1);
    uiDrawText(112, headY, font18, UI_WEIGHT, uiText2);
    uiToggle(142, headY - 12, 12, uiWeightState(grams, target) == 0);
    uiDrawText(109, bigY, font44, String(fabsf(grams) < 0.05f ? 0 : grams, 1), uiText1);
#ifdef PASCALE_HORIZON  // Los datos en una columna y la gráfica a su derecha, con todo el alto
    uiRow(uiLeft, 222, 92, UI_TEMP, uiTemp(temp));
    uiRow(uiLeft, 222, 114, "flujo", String(flow, 1));
    uiRow(uiLeft, 222, 136, "ratio", String(max(0.0f, grams) / max(1.0f, currentShot.dose), 1));
    uiRow(uiLeft, 222, 158, "meta", String(target, 1));
    UiPlot p = {278, 16, uiRight - 12, 146, 0, 0};
#else
    uiRow(tableX - 120, tableX - 20, 26, "flujo", String(flow, 1));
    uiRow(tableX - 120, tableX - 20, 50, "ratio", String(max(0.0f, grams) / max(1.0f, currentShot.dose), 1));
    uiRow(tableX - 120, tableX - 20, 74, "meta", String(target, 1));
    uiDrawText(tableX, 26, font18, UI_TEMP, uiText2);
    uiDrawText(tableX - 3, 74, font44, uiTemp(temp), uiText1);
    UiPlot p = {48, 92, uiRight - 12, 202, 0, 0};
#endif
    getShotAxes(currentShot.weights, currentShot.samples, compare.weights, compare.samples, target, p.maxSeconds, p.maxGrams);
    uiShotCurves(p, currentShot, compare, maxShotSamples, target);
    return;
  }

  // En Horizon los datos van debajo de la temperatura y la gráfica a su derecha
  const int tableX = UI_AT(296, uiLeft), tableEnd = UI_AT(uiRight, 222), rowY = UI_AT(26, 98), rowStep = UI_AT(26, 24);
  uiTempHead(uiLeft, UI_AT(26, 20));
  uiDrawText(uiLeft - 3, UI_AT(78, 60), font44, uiTemp(temp), uiText1);
  float swing;
  uiRow(tableX, tableEnd, rowY, "cambio", startupTime < 10 || !tempSensorOk ? String("--") : uiSigned(uiTempChange() * 6, 1) + "°/min");
  uiRow(tableX, tableEnd, rowY + rowStep, "variación", uiTempSwing(swing) ? "±" + String(swing / 2, 1) + "°" : String("--"));
  uiRow(tableX, tableEnd, rowY + rowStep * 2, "para café", String((int)optimalMin) + "–" + String((int)optimalMax) + "°");
  uiTempHistory(UI_AT(48, 286), UI_AT(98, 36), uiRight - 12, UI_AT(208, 140));
}

// ============================================================================
// CONSUMO: electricidad estimada y café molido, de hoy y de las últimas dos semanas
// ============================================================================
static String uiPesos(float kwh, int decimals) {
  return "$" + String(kwh * tariffs[tariff].pesosPerKwh, decimals);
}

static String uiGrams(float grams) {
  return grams >= 1000 ? String(grams / 1000, 1) + " kg" : String(grams, 0) + " g";
}

// Los días de antes de guardar los gramos se estiman con la dosis de ahora
static float uiCoffee(const EnergyDay &day) {
  return day.coffee ? day.coffee / 10.0f : day.shots * dose;
}

static void uiEnergyScene() {
  const EnergyDay &today = energy[0];
  const bool coffee = energyUnit == UNIT_COFFEE;
  auto amount = [&](const EnergyDay &day) { return coffee ? uiCoffee(day) : day.kwh; };
  auto text = [&](float value) {
    return coffee ? uiGrams(value) : energyUnit == UNIT_PESOS ? uiPesos(value, 0) : String(value, value < 10 ? 1 : 0) + " kWh";
  };
  // En Horizon la tabla va a la derecha y los días, debajo del total, llegan hasta ella
  const int headY = UI_AT(26, 20), unitY = UI_AT(98, 80), daysEnd = UI_AT(uiRight, panelEnd - 16), daysMiddle = (uiLeft + daysEnd) / 2;
  uiDrawText(uiDrawText(uiLeft, headY, font18, coffee ? UI_WEIGHT : UI_POWER, uiText2) + 4, headY - 2, font14, coffee ? "café hoy" : "hoy, estimado", uiText2);
  uiDrawText(uiLeft - 3, UI_AT(74, 58), font44, coffee ? uiGrams(uiCoffee(today)) : energyUnit == UNIT_PESOS ? uiPesos(today.kwh, 2) : String(today.kwh, 2), uiText1);
  uiNumber(uiLeft - 3, unitY, energyUnit == UNIT_PESOS ? String(today.kwh, 2) + " kWh" : uiPesos(today.kwh, 2), font14, UI_LEFT, uiText2);
  const char *units[] = {"$", "kWh", "café"};
  const int unitX[] = {118, 154, 206};
  for (int i = 0; i < UNIT_COUNT; i++) {
    uiToggle(unitX[i], unitY - 11, 12, energyUnit == i);
    uiDrawText(unitX[i] + 17, unitY, font14, units[i], uiText2);
  }

  // Los días se buscan por fecha: con la báscula apagada quedan huecos
  float total = 0, top = coffee ? 36 : 0.5f;
  int oldest = 0;
  const EnergyDay *days[energyDays] = {};
  for (int i = 0; i < energyDays; i++) {
    uint32_t date = localDate(i);
    for (const EnergyDay &day : energy) {
      if (date && day.date == date) days[i] = &day;
    }
    if (!days[i]) continue;
    total += amount(*days[i]);
    oldest = i;
    top = max(top, amount(*days[i]));
  }
  // Al ritmo de los días completos que ya hay, sin contar hoy
  float usual = oldest ? (total - amount(today)) / oldest : 0;
  int y = UI_AT(20, 22);
  auto row = [&](const char *label, const String &value) {
    uiRow(UI_AT(284, panelEnd + 8), uiRight, y, label, value);
    y += UI_AT(20, 24);
  };
  if (coffee) {
    row("cafeína estimada", String((int)lroundf(uiCoffee(today) * caffeinePerGram / 10) * 10) + " mg");
    row("shots hoy", String(today.shots));
    row("dosis", String(dose, 1) + " g");
  } else {
    row("café hoy", uiGrams(uiCoffee(today)));
    row("encendida hoy", uiDuration(today.hotSeconds));
  }
  row("últimos 14 días", text(total));
  row("al mes", oldest ? text(usual * 30) : String("--"));
  if (energyUnit == UNIT_PESOS) row(uiLower(tariffs[tariff].name).c_str(), uiPesos(1, 2) + "/kWh");
  else if (energyUnit == UNIT_KWH) row("shots hoy", String(today.shots));

  if (localDate(0) == 0) {
    uiDrawText(daysMiddle, UI_AT(168, 136), font14, "conecta el wifi para ver cada día", uiText2, UI_CENTER);
    return;
  }
  // Cada día levanta un pico en la tela. El color lo compara con el promedio, la línea punteada
  const int floorY = UI_AT(198, 152), rows = 9, perDay = 6, columns = energyDays * perDay + 1;
  const float most = UI_AT(62, 40), slot = (daysEnd - uiLeft) / (float)energyDays;
  static unsigned long openedAt = 0, last = 0;
  if (millis() - last > 300) openedAt = millis();  // Pasada la nieve, los picos brotan y rebotan
  last = millis();
  float now = millis() / 1000.0f, open = max(0.0f, (millis() - openedAt) / 1000.0f - 0.3f);
  float grow = 1 - expf(-5 * open) * uiCos(open * 11);

  float high[energyDays];
  uint16_t tone[energyDays];
  for (int i = 0; i < energyDays; i++) {
    high[i] = days[i] ? amount(*days[i]) / top * most * grow : 0;
    float extra = days[i] && usual > 0 ? amount(*days[i]) / usual - 1 : 0;
    tone[i] = uiTone(max(0.0f, fabsf(extra) - 0.15f) / 0.6f * (extra < 0 ? -1 : 1));
  }
  float px[columns], py[columns];
  for (int r = 0; r < rows; r++) {
    float z = r / (rows - 1.0f) * 2 - 1;  // -1 = atrás, 1 = al frente
    float pullZ = (1 / (1 + z * z * 10) - 0.0909f) / 0.9091f;
    int light = 135 + 55 * z;
    for (int k = 0; k < columns; k++) {
      int i = energyDays - 1 - min(energyDays - 1, k / perDay);  // Hoy está a la derecha
      float d = k / (float)perDay - (energyDays - 1 - i) - 0.5f;
      float pull = pullZ * (1 / (1 + d * d * 14) - 0.2222f) / 0.7778f;
      float along = uiLeft + k * slot / perDay;
      float x = daysMiddle + (along - daysMiddle) * (1 + z * (z < 0 ? 0.08f : 0.02f));
      float y = floorY + z * (z < 0 ? UI_AT(20, 14) : UI_AT(10, 7)) - high[i] * pull + 1.3f * (1 - pull) * uiSin(along * 0.04f - now * 1.8f + z * 2);
      uint16_t ink = sprite.alphaBlend(min(1.0f, high[i] * pull / 12) * 255, tone[i], uiGhost);
      if (k) uiLine(px[k - 1], py[k - 1], x, y, ink, light);
      // px, py: el punto anterior del renglón y, adelante, los del renglón de atrás
      if (r) uiLine(px[k], py[k], x, y, ink, light * 0.55f);
      px[k] = x;
      py[k] = y;
    }
  }
  float usualY = floorY - usual / top * most;
  if (oldest) {
    for (int x = uiLeft; x <= daysEnd; x += 7) uiSpot(x, usualY, 0.8f, uiEven, 130);
    uiGoalRing(daysEnd - slot / 2, usualY, false);
  }

  for (int i = 0; i < energyDays; i++) {
    int center = lroundf(daysEnd - (i + 0.5f) * slot);
    uint32_t date = localDate(i);
    struct tm day = {};
    day.tm_year = date / 10000 - 1900;
    day.tm_mon = date / 100 % 100 - 1;
    day.tm_mday = date % 100;
    day.tm_hour = 12;
    mktime(&day);
    const char *names[] = {"d", "l", "m", "m", "j", "v", "s"};
    uint16_t color = i == 0 ? uiText1 : uiText2;
    uiDrawText(center, UI_AT(228, 176), font14, names[day.tm_wday], color, UI_CENTER);
    if (!days[i]) continue;
    float y = floorY - high[i];
    uiSpot(center, y, i == 0 ? 4.5f : 2.4f, tone[i], 255);
    float shown = amount(*days[i]) * (energyUnit == UNIT_PESOS ? tariffs[tariff].pesosPerKwh : 1);
    uiDrawText(center, lroundf(y) - 8, font14, String(shown, coffee || shown >= 10 ? 0 : 1), color, UI_CENTER);
  }
}

// ============================================================================
// AJUSTES: ratio a la izquierda, estado del equipo a la derecha
// ============================================================================
// Calibrar: la pesa hunde el pozo y el aro es lo que debería marcar
const int calWeightsX = UI_AT(240, 420), calWeightsY = UI_AT(100, 40), calWeightsStep = 46;  // Las pesas conocidas. En Horizon, a un lado del peso
static void uiCalibrationScene() {
  const int x = 240;
  const char *steps[] = {"vacía", "pesa", "lista"};
  bool taring = tare || tareRequested, measuring = calStep == CAL_MEASURING, done = calStep == CAL_DONE;
  int step = done ? 2 : (calStep == CAL_EMPTY || taring ? 0 : 1);

  uiWell(taring ? 0 : weight, calWeight, taring || calStep == CAL_EMPTY ? WELL_OFF : WELL_WEIGHT, 0);
  const int headY = UI_AT(24, 16), bigY = UI_AT(74, 58);
  uiDrawText(wellX, UI_AT(24, 14), font14, "la báscula dice", uiText2, UI_CENTER);
  uiDrawText(wellX, UI_AT(68, 52), font44, String(taring || fabsf(weight) < 0.05f ? 0 : weight, 1), measuring ? uiText2 : uiText1, UI_CENTER);
  if (step > 0) uiNumber(wellX + 28, wellY + wellGoal + 6, String(calWeight), font18);

  uiDrawText(x, headY, font14, "calibrar", uiText2);
  for (int i = 0, at = uiRight; i < 3; i++) {  // De derecha a izquierda
    at -= uiTextWidth(font14, steps[2 - i]);
    uiDrawText(at, headY, font14, steps[2 - i], step == 2 - i ? uiText1 : uiText2);
    uiToggle(at -= 16, headY - 11, 12, step >= 2 - i);
    at -= 12;
  }

  const char *both = "", *boot = "", *button = "";  // Qué hace cada botón
  if (step == 0) {
    uiDrawText(x - 3, bigY, font44, "0 g", uiText1);
    uiDrawText(x, UI_AT(108, 88), font18, taring ? "tarando, no la toques" : "quita todo de la báscula", uiText1);
    both = taring ? "" : "ya está vacía";
  } else if (step == 1) {
    uiDrawText(x - 3, bigY, font44, String(calWeight) + " g", uiText1);
    const int weightsX = calWeightsX, weightsY = calWeightsY, messageY = UI_AT(154, 100);
    for (int i = 0; i < calWeightCount; i++) {
      int at = weightsX + i * calWeightsStep;
      uiDrawText(at, weightsY, font14, String(calWeights[i]), uiText2);
      uiToggle(at, weightsY + 6, 18, calWeights[i] == calWeight);
    }
    if (measuring) {
      uiDrawText(x, messageY, font18, "midiendo, no la toques", uiText1);
    } else if (weight < calWeights[0] * 0.5f) {
      uiDrawText(x, messageY, font18, "pon una pesa conocida", uiText1);
    } else {
      float fix = (calWeight / weight - 1) * 100;  // Un cambio grande casi siempre es la pesa equivocada
      uiRow(x, uiRight, messageY, fabsf(fix) > 8 ? "¿es esa la pesa?" : "corrección", uiSigned(fix, 1) + " %");
      boot = "calibrar";
    }
    button = measuring ? "" : "otra pesa";
  } else {
    uiDrawText(x - 3, bigY, font44, String(calWeight) + " g", uiText1);
    uiRow(x, uiRight, UI_AT(104, 82), "antes decía", String(calShown, 1) + " g");
    uiRow(x, uiRight, UI_AT(128, 102), "ahora", String(weight, 1) + " g");
    uiRow(x, uiRight, UI_AT(152, 122), "corrección", uiSigned((calWeight / calShown - 1) * 100, 1) + " %");
    both = "terminar";
  }
  const int hintY = UI_AT(228, 174), hintStep = UI_AT(19, 18);
  if (*both) uiRow(x, uiRight, hintY - hintStep, UI_AT(touchKeys ? "tara" : "boot o tara", keyOk()), both, font14);
  if (*boot) uiRow(x, uiRight, hintY - hintStep * 2, keyOk(), boot, font14);
  if (*button) uiRow(x, uiRight, hintY - hintStep, keyNext(), button, font14);
  uiRow(x, uiRight, hintY, keyMenu(), "salir", font14);
}

// ============================================================================
// HISTORIAL: resumen y curvas de un shot guardado
// ============================================================================
// Muestra de la línea y su nombre
static int uiLegend(int x, int y, const char *label, float width, uint16_t color, int dash) {
  for (int i = 0; i < 18; i++) {
    if (!dash || (x + i) / dash % 2 == 0) sprite.fillRect(x + i, y - 5 - (int)width / 2, 1, (int)width, color);
  }
  return uiDrawText(x + 22, y, font14, label, uiText2) + 10;
}

static void uiHistoryScene() {
  const ShotData &shot = historyView == 0 ? lastShot : viewShot;
  const ShotData &compare = historyView == 0 ? previousShot : viewCompare;
  int count = historyCount(), samples = shot.samples;
  if (samples < 2) {
    uiDrawText(WIDTH / 2, HEIGHT / 2 - 4, font18, count == 0 ? "todavía no hay shots" : "no se pudo leer este shot", uiText1, UI_CENTER);
    uiDrawText(WIDTH / 2, HEIGHT / 2 + 24, font14, count == 0 ? "se guardan los de más de 10 segundos" : UI_AT(touchKeys ? "- o +: ver otro" : "tara: ver otro", "desliza hacia arriba o abajo: ver otro"), uiText2, UI_CENTER);
    return;
  }

  const int x1 = UI_AT(186, 200), rowStep = UI_AT(24, 19);
  float target = shot.dose * shot.ratio, seconds = uiShotSeconds(shot), grams = uiShotGrams(shot);
  float preinfusion = shotPreinfusionSeconds(shot.weights, samples);
  float tempSum = 0;
  for (int i = 0; i < samples; i++) tempSum += shot.temps[i];

  uiDrawText(uiLeft, UI_AT(26, 18), font18, historyView > 0 ? "shot " + String(historyView + 1) + "/" + String(count) : String("último shot"), uiText1);
  uiDrawText(uiLeft, UI_AT(46, 36), font14, shotDate(shot.startedAt), uiText2);
  int y = UI_AT(78, 60);
  auto row = [&](const char *label, const String &value) {
    uiRow(uiLeft, x1, y, label, value);
    y += rowStep;
  };
  uiToggle(uiLeft + 26, y - 12, 12, uiWeightState(grams, target) == 0);
  row(UI_WEIGHT, String(grams, 1) + " g");
  uiToggle(uiLeft + 26, y - 12, 12, fabsf(seconds - optimalShotSeconds) <= shotTimeTolerance);
  row(UI_TIME, String(seconds, 1) + " s");
  row(UI_TEMP, String(tempSum / samples, 1) + "°");
  row("preinfusión", preinfusion < 0 ? String("--") : String(preinfusion, 1) + " s");
  row("dosis", String(shot.dose, 1) + " g");
  row("ratio", "1:" + String(grams / shot.dose, 1));
  row("flujo", String(grams / seconds, 1) + " g/s");

  const int legendY = UI_AT(24, 16);
  int x = UI_AT(236, 262);
  x = uiLegend(x, legendY, UI_WEIGHT, 3, uiEven, 0);
  x = uiLegend(x, legendY, "flujo", 2, uiText2, 5);
  x = uiLegend(x, legendY, UI_TEMP, 1, uiText2, 0);
  if (compare.samples > 1) uiLegend(x, legendY, "anterior", 2, uiText2, 2);

  UiPlot p = {UI_AT(240, 266), UI_AT(42, 32), uiRight - 12, UI_AT(202, 146), 0, 0};
  getShotAxes(shot.weights, samples, compare.weights, compare.samples, target, p.maxSeconds, p.maxGrams);
  // Las curvas se dibujan solas al abrir: 1 s de animación = historyAnimSpeed s de shot
  int shown = min((float)maxShotSamples, (millis() - historyAnimAt) * historyAnimSpeed / shotSampleMs);
  uiShotCurves(p, shot, compare, shown, target);
}

// ============================================================================
// AVISOS Y ARRANQUE
// ============================================================================
#ifdef PASCALE_HORIZON
// Donde cae el dedo se abre un aro: así se nota que la pantalla lo sintió
const unsigned long touchRingMs = 320;
static int uiTouchX = 0, uiTouchY = 0;
static unsigned long uiTouchAt = 0;
static bool uiTouchShown = false;

static void uiTouched(int x, int y) {
  uiTouchX = x;
  uiTouchY = y;
  uiTouchAt = millis();
  uiTouchShown = true;
}

static void uiTouchRing() {
  unsigned long age = millis() - uiTouchAt;
  if (!uiTouchShown || age >= touchRingMs) return;
  float t = age / (float)touchRingMs, radius = 7 + 20 * t;
  for (int k = 0; k < 40; k++) uiSpot(uiTouchX + radius * uiCos(k * TWO_PI / 40), uiTouchY + radius * uiSin(k * TWO_PI / 40), 1.2f, uiText1, 255 * (1 - t));
}
#endif

// Franja en negativo al pie, sin tapar los datos
static void uiNotice(const char *text) {
  sprite.fillRect(0, HEIGHT - 28, WIDTH, 28, uiText1);
  uiDrawText(uiDrawText(uiLeft - 4, HEIGHT - 8, font18, UI_BOX, uiGhost) + 2, HEIGHT - 8, font18, uiLower(text), TFT_BLACK);
}

// Aviso para cortar, en todas las vistas: un disco de color que nace unos segundos antes,
// llena la órbita justo cuando hay que apagar la bomba y, si no, se come la pantalla
static void uiEclipse(float size) {
  if (size < 0.02f) return;
  uint16_t disc = uiTone(max(0.0f, size - 1)), shades[64];  // Al desbordarse pasa de uiEven a uiHigh
  for (int i = 0; i < 64; i++) shades[i] = sprite.alphaBlend(i * 4, TFT_BLACK, disc);
  float radius = size <= 1 ? size * artOrbit : artOrbit + (size - 1) * 190;
  for (int y = max(0, (int)(artY - radius)); y <= min(HEIGHT - 1, (int)(artY + radius)); y++) {
    float half = sqrtf(max(0.0f, radius * radius - (y - artY) * (y - artY)));
    uint16_t *row = uiFrame + y * WIDTH;
    for (int x = max(0, (int)(artX - half)); x <= min(WIDTH - 1, (int)(artX + half) + 1); x++) {
      uint16_t c = (row[x] >> 8) | (row[x] << 8);
      int light = max(uiGray(c), max(c >> 10 & 62, c << 1 & 62));  // Lo claro se vuelve negro
      float cover = min(1.0f, half + 0.5f - abs(x - artX));          // Borde suave
      if (cover <= 0) continue;
      c = cover < 1 ? sprite.alphaBlend(cover * 255, shades[light], c) : shades[light];
      row[x] = (c >> 8) | (c << 8);
    }
  }
}

// ============================================================================
// TELEVISOR: encendido de tubo y cambio de canal entre vistas
// ============================================================================
const unsigned long bootMs = 1600;      // Encendido completo
const unsigned long tuneBreakMs = 120;  // Al cambiar de vista: se rompe la imagen vieja...
const unsigned long tuneMs = 480;       // ...y entra la nueva
static int uiTuned = -1;                // Vista en pantalla
static unsigned long uiTunedAt = 0;

// Señal mala: renglones corridos, colores separados y un renglón oscuro sí y otro no
static void uiTear(float amount) {
  static uint16_t line[WIDTH];
  uint32_t tick = millis() / 33;
  int split = lroundf(amount * 7);
  auto wrap = [](int x) { return x < 0 ? x + WIDTH : (x >= WIDTH ? x - WIDTH : x); };
  for (int y = 0; y < HEIGHT; y++) {
    uint16_t *row = uiFrame + y * WIDTH;
    uint32_t band = y / 7 + tick * 131;
    int shift = uiSin(y * 0.035f + tick * 0.9f) * amount * 10;
    if (uiHash(band) < amount * 0.35f) shift += (uiHash(band + 7919) - 0.5f) * amount * 240;
    memcpy(line, row, sizeof(line));
    for (int x = 0; x < WIDTH; x++) {
      int from = wrap(x - shift);
      // Máscaras de rojo, verde y azul con los bytes al revés
      uint16_t pixel = (line[wrap(from - split)] & 0x00F8) | (line[from] & 0xE007) | (line[wrap(from + split)] & 0x1F00);
      if (y & 1 && amount > 0.15f) {
        pixel = (pixel >> 8) | (pixel << 8);
        pixel = amount > 0.5f ? pixel >> 1 & 0x7BEF : pixel - (pixel >> 2 & 0x39E7);
        pixel = (pixel >> 8) | (pixel << 8);
      }
      row[x] = pixel;
    }
  }
}

// Nieve: amount = parte de la pantalla que tapa
static void uiSnow(float amount) {
  static uint32_t seed = 2463534242u;
  uint32_t limit = constrain(amount, 0.0f, 1.0f) * 256;
  for (int i = 0; i < WIDTH * HEIGHT; i += 2) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    if ((seed & 255) >= limit) continue;
    int gray = (seed >> 8 & 63) * (seed >> 14 & 63) / 63;  // Más oscuros que claros
    uiPut(uiFrame[i], gray);
    uiPut(uiFrame[i + 1], gray);
  }
}

// La imagen pierde la sincronía vertical y rueda
static void uiRoll(int rows) {
  if (rows > 0 && rows < HEIGHT) std::rotate(uiFrame, uiFrame + rows * WIDTH, uiFrame + HEIGHT * WIDTH);
}

static void uiSplash() {
  for (int i = 70; i < 900; i++) {  // Las semillas de una de las figuras, por toda la pantalla
    float r = 9.4f * sqrtf(i), phi = i * 2.399963f;
    uiSpot(artX + r * uiCos(phi), artY + r * uiSin(phi), 0.8f + r / 160, i % 8 ? uiSteel : uiTone(1 - r / 140), i % 8 ? 60 + r * 0.45f : 255);
  }
  uiDrawText(artX, artY + 10, font44, String(coffeeShotCounter), uiText1, UI_CENTER);
  uiDrawText(artX, artY + 34, font14, coffeeShotCounter == 1 ? "shot" : "shots", uiText2, UI_CENTER);
}

// Encendido de tubo, ms desde que empezó: un punto, una línea, se abre la imagen y se acomoda.
// false = terminó
bool uiBoot(unsigned long ms) {
  const unsigned long lineAt = 160, openAt = 340, openMs = 240;
  uiFrame = (uint16_t *)sprite.getPointer();
  sprite.fillSprite(TFT_BLACK);
  if (ms < openAt) {
    float wide = ms < lineAt ? 0 : (ms - lineAt) / (float)(openAt - lineAt);
    int half = 3 + wide * wide * (WIDTH / 2);
    float glow = ms < lineAt ? 2 + ms * 5.0f / lineAt : 5 - wide * 2;
    for (int y = -14; y <= 14; y++) {
      int light = 255 * min(1.0f, glow * glow / (y * y * 2 + 1.0f));
      for (int x = -half - 14; x <= half + 14; x++) {
        int out = max(0, abs(x) - half);
        uiMix(artX + x, artY + y, uiText1, light * max(0, 14 - out) / 14);
      }
    }
    return true;
  }
  uiSplash();
  float open = min(1.0f, (ms - openAt) / (float)openMs);
  float left = max(0.0f, 1 - (ms - openAt) / (float)(bootMs - openAt - 200));  // Al final, quieta
  if (left > 0) {
    uiRoll(left * left * HEIGHT * 0.6f);
    uiSnow(left * left);
    uiTear(left);
  }
  if (open < 1) {  // Del centro hacia afuera, para no pisar los renglones que faltan por leer
    float height = max(0.02f, 1 - (1 - open) * (1 - open));
    for (int i = 0; i < HEIGHT / 2; i++) {
      int from = i / height;
      for (int side = 0; side < 2; side++) {
        int y = side ? artY + i : artY - 1 - i, source = side ? artY + from : artY - 1 - from;
        if (from < HEIGHT / 2) memmove(uiFrame + y * WIDTH, uiFrame + source * WIDTH, WIDTH * 2);
        else memset(uiFrame + y * WIDTH, 0, WIDTH * 2);
        if (from < HEIGHT / 2) for (int x = 0; x < WIDTH; x++) uiMix(x, y, uiText1, (1 - open) * 230);
      }
    }
  }
  return ms < bootMs;
}

// ============================================================================
// REPOSO: las figuras de los shots, a media luz. Cada rato cambian de figura y de lado, y nunca
// se quedan quietas, para que la pantalla no se marque
// ============================================================================
const unsigned long saverFigureMs = 45000;

// Recorre la imagen a la derecha (o a la izquierda); lo que sale por un lado entra por el otro
static void uiShift(int dx) {
  for (int y = 0; y < HEIGHT; y++) {
    uint16_t *row = uiFrame + y * WIDTH;
    std::rotate(row, row + (WIDTH - dx) % WIDTH, row + WIDTH);
  }
}

static void uiSaverScene() {
  static UiArt a;
  static unsigned long last = 0;
  float dt = min(0.1f, (millis() - last) / 1000.0f), now = millis() / 1000.0f;
  last = millis();
  unsigned long turn = millis() / saverFigureMs;
  int side = turn % 2 ? 1 : -1;
  float age = (millis() % saverFigureMs) / (float)saverFigureMs;

  a.kind = figureAt(turn);
  if (a.kind == ART_SUN && !lastShot.samples) a.kind = ART_SPHERE;  // El sol es el último shot
  a.part = a.grow = 0.15f + 0.85f * min(1.0f, age * 1.3f);  // Se va armando sola
  uiFreeArt(a, dt);
  uiDrawFigure(a);

  // Alrededor todo es negro: se puede correr dando la vuelta
  int dx = side * (UI_AT(128, 170) + 14 * uiSin(now * 0.07f)), dy = 10 * uiSin(now * 0.11f);
  uiRoll((HEIGHT - dy) % HEIGHT);
  uiShift(dx);

  int x = artX - side * (UI_AT(158, 180) + 10 * uiSin(now * 0.05f)), y = artY + 8 + UI_AT(46, 30) * uiSin(now * 0.09f);
  time_t clock = clockNow();
  if (clock) {
    struct tm day;
    char text[8];
    localtime_r(&clock, &day);
    strftime(text, sizeof(text), "%H:%M", &day);
    uiDrawText(x, y, font44, text, uiText1, UI_CENTER);
  }
  if (tempSensorOk) uiDrawText(x, y + 28, font18, boilerOff ? String("apagada") : uiTemp(temp), uiText2, UI_CENTER);
}

#include "games.h"
#include "menu.h"

// Qué hay en pantalla: una vista o, en reposo, cada una de las figuras
static int uiView() {
  return saver ? -2 - (int)(millis() / saverFigureMs) : scene;
}

// compare: el shot que se dibuja en gris detrás del que está en curso
static void uiRender(const ShotData &compare) {
  uiFrame = (uint16_t *)sprite.getPointer();
  if (uiView() != uiTuned) {
    uiTuned = uiView();
    uiTunedAt = millis();
  }
  unsigned long since = millis() - uiTunedAt;
  uiArtTick();
  if (since < tuneBreakMs) {  // Lo que sigue en pantalla es la vista anterior: cada cuadro la rompe más
    uiTear(0.4f + since / 200.0f);
    return;
  }
  sprite.fillSprite(TFT_BLACK);
  if (saver) uiSaverScene();
  else if (scene == 1) uiTempScene(compare);
  else if (scene == 3 && calStep) uiCalibrationScene();
  else if (scene == 3 && netOpen) uiNetScene();
  else if (scene == 3) uiMenuScene();
  else if (scene == 4) uiHistoryScene();
  else if (scene == 5) uiEnergyScene();
  else uiMainScene();
  uiEclipse(uiArt.eclipse);

  if ((tare || tareRequested) && scene != 2 && !calStep && !netOpen) uiNotice("Tarando");
  else if ((long)(millis() - toastUntil) < 0) uiNotice(toastText);

  if (since < tuneMs) {
    float left = 1 - (since - tuneBreakMs) / (float)(tuneMs - tuneBreakMs);
    uiRoll(left * left * HEIGHT * 0.9f);
    uiSnow(left > 0.75f ? 0.9f : left * 0.4f);
    uiTear(left);
  }
#ifdef PASCALE_HORIZON
  uiTouchRing();
#endif
}
