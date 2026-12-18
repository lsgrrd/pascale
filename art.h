// Figuras del shot (ui5): líneas y puntos que el café va construyendo.
// Se incluye desde ui.h. El peso las completa, el flujo las mueve y el ritmo las deforma:
// solo quedan perfectas si llegas al peso ideal en el tiempo ideal.
#pragma once

// ============================================================================
// RITMO
// ============================================================================
// Parte del peso que debería haber en cada décimo del tiempo ideal: la curva típica de los
// shots reales de esta cafetera, lenta hasta la mitad y rápida al final
const float uiPaceCurve[] = {0, 0.02, 0.045, 0.09, 0.13, 0.185, 0.265, 0.38, 0.57, 0.775, 1};
const int uiPaceSteps = 10;

static float uiPaceWeight(float time) {
  if (time <= 0) return 0;
  int i = min(uiPaceSteps - 1, (int)(time * uiPaceSteps));  // Después del final sigue derecho
  return uiPaceCurve[i] + (uiPaceCurve[i + 1] - uiPaceCurve[i]) * (time * uiPaceSteps - i);
}

// Al revés: en qué parte del tiempo ideal debería ir este peso
static float uiPaceTime(float part) {
  if (part <= 0) return 0;
  int i = 0;
  while (i < uiPaceSteps - 1 && part > uiPaceCurve[i + 1]) i++;
  return (i + (part - uiPaceCurve[i]) / (uiPaceCurve[i + 1] - uiPaceCurve[i])) / uiPaceSteps;
}

// Con las primeras gotas todavía no se sabe qué ritmo lleva. 0 = nada, 1 = seguro
static float uiPaceSure(float part, float time) {
  return constrain(max(part / 0.15f, (time - 0.25f) * 4), 0.0f, 1.0f);
}

// Segundos de ventaja -> -1 muy lento, 0 en ritmo, 1 muy rápido
static float uiPaceAhead(float seconds) {
  float extra = max(0.0f, fabsf(seconds) - shotTimeTolerance) / 7;
  return min(1.0f, extra) * (seconds < 0 ? -1 : 1);
}

// ============================================================================
// ESTADO
// ============================================================================
enum UiArtKind { ART_SPHERE, ART_SEEDS, ART_TORUS, ART_WAVES, ART_CRYSTAL, ART_SUN, ART_WELL,
                 ART_TUNNEL, ART_KNOT, ART_GALAXY, ART_HELIX, ART_TESSERACT, ART_ATTRACTOR, ART_MOUNTAIN, ART_COUNT };

struct UiArt {
  int kind;
  float part;         // Peso / meta, suavizado
  float grow;         // 0-1: cuánto de la figura está hecho
  float over;         // 0-1: cuánto se pasó de la meta; la figura se rompe
  float ahead;        // -1 = muy lento, 0 = en ritmo, 1 = muy rápido
  float seconds;      // Duración del shot
  float flow;         // g/s; 0 al terminar
  bool perfect;       // Terminó con el peso y el tiempo ideales
  float secondsAhead; // Lo mismo que ahead, en segundos
  float eclipse;      // Aviso para cortar: 1 = apaga la bomba ya, más = se te está pasando
  float spin;         // Giro acumulado: avanza con el flujo
  uint16_t line, accent;
  float paint[48];    // Ritmo que llevaba al hacer cada parte: así se queda pintada
};
static UiArt uiArt;
int uiArtForced = -1;  // El simulador puede fijar una figura; -1 = al azar

const int artPaints = sizeof(UiArt::paint) / sizeof(float);
const float artScale = HEIGHT / 240.0f;  // Las figuras se dibujaron para 240 de alto (Nadir); en Horizon son 180
const int artX = WIDTH / 2;
const int artY = HEIGHT / 2;
const float artR = 98 * artScale;
const float artOrbit = 111 * artScale;
const float eclipseSeconds = 3;  // Cuánto antes empieza a crecer el disco del aviso

// Número fijo entre 0 y 1 para cada n
static float uiHash(uint32_t n) {
  n = (n ^ 61) ^ (n >> 16);
  n *= 9;
  n ^= n >> 4;
  n *= 0x27d4eb2d;
  n ^= n >> 15;
  return (n & 0xFFFF) / 65535.0f;
}

static void uiArtTick() {
  static unsigned long last = 0;
  static bool brewing = false;
  UiArt &a = uiArt;
  float dt = min(0.1f, (millis() - last) / 1000.0f);
  last = millis();

  if (coffeeBtnState && !brewing) {  // Empieza un shot: otra figura que la anterior
    a.kind = pickFigure(a.kind, uiHash(millis()));
    a.part = a.ahead = a.eclipse = 0;
  }
  brewing = coffeeBtnState;
  if (uiArtForced >= 0) a.kind = uiArtForced;
  if (!showingShotGraph()) {
    a.eclipse = 0;
    return;
  }

  bool ended = !coffeeBtnState;
  float target = max(1.0f, currentShot.dose * currentShot.ratio);
  float grams = ended ? uiShotGrams(currentShot) : (scaleConnected ? weight : 0);
  int n = currentShot.samples;
  float flow = !ended && n ? constrain(shotFlowAt(currentShot.weights, n - 1), 0.0f, 5.0f) : 0;
  a.seconds = uiShotSeconds(currentShot);
  a.flow = flow;
  a.part += (max(0.0f, grams) / target - a.part) * min(1.0f, dt * 7);
  a.grow = min(1.0f, a.part * target / (target - 1));  // La zona verde empieza 1 g antes
  a.over = constrain((a.part * target - target - 4) / 8, 0.0f, 1.0f);

  float time = a.seconds / optimalShotSeconds;
  a.secondsAhead = ended ? optimalShotSeconds - a.seconds : (uiPaceTime(a.part) - time) * optimalShotSeconds;
  float goal = uiPaceAhead(a.secondsAhead) * (ended ? 1 : uiPaceSure(a.part, time));
  a.ahead += (goal - a.ahead) * min(1.0f, dt * 2.5f);
  a.spin += dt * (0.12f + flow * 0.45f);

  int state = uiWeightState(grams, target);
  a.perfect = ended && state == 0 && fabsf(a.secondsAhead) <= shotTimeTolerance;
  a.accent = state > 0 ? uiHigh : (state == 0 ? uiEven : uiTone(a.ahead));
  a.line = state == 0 ? uiText1 : uiSteel;
  // De aquí en adelante, con el ritmo de ahora; lo ya hecho conserva el suyo
  if (!ended) for (int i = a.grow * (artPaints - 1); i < artPaints; i++) a.paint[i] = a.ahead;

  // El disco crece con los segundos que faltan para el aviso. Después espera un momento y se
  // desborda. Al apagar la bomba se cierra
  float size = 0;
  if (!ended && stopAlert) {
    size = 1 + max(0.0f, (millis() - stopAlertAt) / 1000.0f - 0.7f);
  } else if (!ended && a.part > 0.5f) {
    float rate, now;
    shotTrend(currentShot.weights, n, 0, rate, now);
    float left = (target - now) / max(0.3f, rate) - dripSeconds - reactionSeconds;
    size = constrain(1 - left / eclipseSeconds, 0.0f, 0.95f);
  }
  a.eclipse += (size - a.eclipse) * min(1.0f, dt * (size > a.eclipse || ended ? 9 : 1.5f));
}

// Color de la parte hecha en ese punto del shot (0-1). strong: 0-255, qué tanto color lleva
static uint16_t uiArtInk(const UiArt &a, float part, int strong) {
  uint16_t tone = a.over > 0 ? uiHigh : uiTone(a.paint[constrain((int)(part * (artPaints - 1)), 0, artPaints - 1)]);
  return sprite.alphaBlend(strong, tone, a.line);
}

// Al pasarse, cada punto sale disparado hacia afuera
static float uiArtBurst(const UiArt &a, int i) {
  return 1 + a.over * 0.35f * uiHash(i);
}

// ============================================================================
// FIGURAS
// ============================================================================
// Esfera enrollada con un solo hilo, de abajo hacia arriba. Rápido: se eriza; lento: se escurre
static void uiArtSphere(const UiArt &a) {
  const int steps = 460, turns = 12;
  const float ct = 0.89f, st = 0.46f, cr = 0.94f, sr = 0.34f;  // Inclinación del eje
  float px = 0, py = 0;
  int end = a.grow * steps;
  for (int i = 0; i <= end; i++) {
    float s = i / (float)steps, theta = PI * s, phi = TWO_PI * turns * s + a.spin;
    float ring = uiSin(theta), up = uiCos(theta);
    float r = artR * uiArtBurst(a, i / 6);
    if (a.ahead > 0) r *= 1 + a.ahead * 0.16f * uiSin(phi * 7) * ring;
    else ring *= 1 - a.ahead * 0.45f * (up - 0.25f);
    float x = ring * uiCos(phi), z = ring * uiSin(phi);
    float y = up * ct - z * st, depth = up * st + z * ct;
    float sx = artX + r * (x * cr - y * sr), sy = artY + r * (x * sr + y * cr);
    uint16_t ink = uiArtInk(a, s, 70 + depth * 70);
    if (i) uiLine(px, py, sx, sy, ink, 130 + depth * 110);
    if (i && depth > 0) uiLine(px, py + 0.7f, sx, sy + 0.7f, ink, depth * 200);  // Más gruesa al frente
    if (i % 41 == 20 && depth > 0.1f) uiSpot(sx, sy, 2.6f, uiArtInk(a, s, 255), 255);
    px = sx;
    py = sy;
  }
  uiSpot(px, py, 4, a.accent, 255);
}

// Semillas de girasol: con el ángulo áureo llenan el disco parejo; fuera de ritmo se abren brazos
static void uiArtSeeds(const UiArt &a) {
  const int seeds = 400;
  int end = a.grow * seeds;
  float angle = 2.399963f + a.ahead * (a.ahead > 0 ? 0.019f : 0.035f);  // 13 brazos rápido, 8 lento
  for (int i = 0; i < end; i++) {
    float part = sqrtf((i + 0.5f) / seeds);
    float r = artR * part * uiArtBurst(a, i), phi = i * angle + a.spin * 0.35f;
    int age = end - i;  // Las que acaban de caer, encendidas
    bool fresh = age < 14 && a.grow < 1;
    uiSpot(artX + r * uiCos(phi), artY + r * uiSin(phi), 0.8f + part * 1.5f + (fresh ? 0.6f : 0),
           fresh ? a.accent : uiArtInk(a, i / (float)seeds, i % 7 ? 40 : 255), fresh ? 255 : 110 + 130 * part);
  }
}

// Toro de elipses punteadas, una tras otra. Fuera de ritmo se inclinan y se vuelve remolino
static void uiArtTorus(const UiArt &a) {
  const int loops = 44, dots = 50;
  float count = a.grow * loops;
  for (int k = 0; k < count; k++) {
    bool newest = k + 1 >= count && a.grow < 1;
    float phi = TWO_PI * k / loops - HALF_PI + a.spin * 0.25f;
    float c = uiCos(phi), s = uiSin(phi), tilt = a.ahead * 1.1f;
    float tc = uiCos(phi + tilt), ts = uiSin(phi + tilt);
    float r = artR * uiArtBurst(a, k);
    uint16_t ink = uiArtInk(a, k / (float)loops, k % 4 ? 50 : 230);
    for (int i = 0; i < dots; i++) {
      float t = TWO_PI * i / dots + a.spin * 0.5f;
      float u = 0.47f * uiCos(t) * r, v = 0.27f * uiSin(t) * r;
      uiSpot(artX + c * 0.52f * r + u * tc - v * ts, artY + s * 0.52f * r + u * ts + v * tc,
             newest ? 1.5f : 0.9f, newest ? a.accent : ink, newest ? 255 : 130 + 90 * uiSin(t));
    }
  }
}

// Dos haces de ondas: en ritmo coinciden y brillan; fuera de ritmo se desfasan
static void uiArtWaves(const UiArt &a) {
  const int lines = 13;
  const float step = 4;
  float edge = -artR + 2 * artR * a.grow;
  for (int beam = 0; beam < 2; beam++) {
    float shift = beam ? a.ahead * 1.9f : 0;
    for (int k = 0; k < lines; k++) {
      float high = (k / (lines - 1.0f) * 2 - 1) * uiArtBurst(a, k);
      float px = 0, py = 0;
      for (float x = -artR; x < edge; x += step) {
        float envelope = sqrtf(max(0.0f, artR * artR - x * x));
        float y = envelope * high * uiCos(x * 0.075f - a.spin * 1.6f + shift);
        if (x > -artR) uiLine(artX + px, artY + py, artX + x, artY + y, beam ? uiArtInk(a, (x + artR) / (2 * artR), 255) : a.line, beam ? 130 : 185);
        px = x;
        py = y;
      }
      if (!beam && k % 2 == 0 && a.grow > 0.02f && a.grow < 1) uiSpot(artX + px, artY + py, 2, a.accent, 255);
    }
  }
}

// Nodos sueltos que se acomodan en un cristal, del centro hacia afuera. Fuera de ritmo ondula
static void uiArtCrystal(const UiArt &a) {
  const int nodes = 61;
  const float gap = artR / 4.15f;
  static float homeX[nodes], homeY[nodes];
  static bool ready = false;
  if (!ready) {
    int n = 0;
    homeX[n] = homeY[n] = 0;
    n++;
    for (int ring = 1; ring <= 4; ring++) {
      for (int side = 0; side < 6; side++) {
        for (int i = 0; i < ring; i++, n++) {
          float from = side * PI / 3, to = from + PI / 3, t = i / (float)ring;
          homeX[n] = gap * ring * (cosf(from) * (1 - t) + cosf(to) * t);
          homeY[n] = gap * ring * (sinf(from) * (1 - t) + sinf(to) * t);
        }
      }
    }
    ready = true;
  }
  float x[nodes], y[nodes], here[nodes];
  float c = uiCos(a.spin * 0.12f), s = uiSin(a.spin * 0.12f);
  for (int i = 0; i < nodes; i++) {
    float t = constrain((a.grow * (nodes + 3) - i) / 3, 0.0f, 1.0f);
    t = t * t * (3 - 2 * t);
    float hx = homeX[i] * c - homeY[i] * s, hy = homeX[i] * s + homeY[i] * c;
    hx += a.ahead * 13 * uiSin(hy * 0.07f + a.spin * 2.5f);
    hy += a.ahead * 13 * uiSin(hx * 0.06f - a.spin * 2);
    float phi = uiHash(i) * TWO_PI + a.spin * (0.2f + 0.3f * uiHash(i + 99));
    float r = artR * (0.55f + 0.45f * uiHash(i + 7));
    float burst = uiArtBurst(a, i);
    x[i] = artX + (r * uiCos(phi) * (1 - t) + hx * t) * burst;
    y[i] = artY + (r * uiSin(phi) * (1 - t) + hy * t) * burst;
    here[i] = t;
  }
  for (int i = 0; i < nodes; i++) {
    for (int j = i + 1; j < nodes; j++) {
      float dx = homeX[i] - homeX[j], dy = homeY[i] - homeY[j];
      float both = here[i] * here[j];
      if (both > 0.02f && dx * dx + dy * dy < gap * gap * 1.2f) uiLine(x[i], y[i], x[j], y[j], uiArtInk(a, j / (float)nodes, 60), both * 190);
    }
  }
  for (int i = 0; i < nodes; i++) {
    bool moving = here[i] > 0 && here[i] < 1;
    uiSpot(x[i], y[i], here[i] > 0 ? 2.6f : 1.2f, moving ? a.accent : (here[i] > 0 ? uiArtInk(a, i / (float)nodes, i % 3 ? 60 : 255) : a.line), here[i] > 0 ? 255 : 90);
  }
}

// Un rayo por cada cuarto de segundo, como un reloj que da la vuelta en el tiempo ideal. El
// largo dice si ibas adelantado o atrasado en ese momento: en ritmo queda un círculo
static void uiArtSun(const UiArt &a) {
  const int rays = 120;
  const float hole = 0.17f, even = 0.74f;
  const bool live = &a == &uiArt;  // En el menú y en reposo se dibuja el último shot
  const ShotData &shot = live ? currentShot : lastShot;
  float target = max(1.0f, shot.dose * shot.ratio);
  int samples = shot.samples;
  for (int i = 0; i < rays * 2; i++) {
    float time = i / (float)rays;
    int index = time * optimalShotSeconds * 1000 / shotSampleMs;
    if (index >= samples || (!live && i > a.grow * rays * 2)) break;
    float part = max(0.0f, shot.weights[index] / target);
    float phi = TWO_PI * time - HALF_PI, c = uiCos(phi), s = uiSin(phi);
    bool newest = index + 5 >= samples && coffeeBtnState;
    float from = hole, to = even + (part - uiPaceWeight(min(1.0f, time))) * 1.3f;
    if (i >= rays) {  // Tiempo de más: segunda vuelta, por fuera
      from = 0.9f;
      to = 0.99f;
    }
    to = constrain(to, hole + 0.06f, 0.99f) * uiArtBurst(a, i);
    uint16_t tone = i >= rays ? uiLow : uiTone((part - uiPaceWeight(time)) * 6);
    uint16_t color = newest || i >= rays ? tone : sprite.alphaBlend(60, tone, a.line);
    uiLine(artX + c * from * artR, artY + s * from * artR, artX + c * to * artR, artY + s * to * artR, color, newest ? 240 : 135);
    uiSpot(artX + c * to * artR, artY + s * to * artR, newest ? 3 : 1.6f, tone, 255);
    if (i < rays && i % 2 == 0) {  // Espiral del peso: toca el círculo al llegar a la meta
      float r = (hole + (even - hole) * min(1.2f, part)) * artR;
      uiSpot(artX + c * r, artY + s * r, 1.5f, uiText1, 255);
    }
  }
}

// Malla elástica en aros, del centro (0) a la orilla: cada aro jala a sus vecinos, así que un
// golpe viaja como onda
template <int N>
struct UiMembrane {
  float depth[N], speed[N], pending;

  // rest: dónde descansa cada aro. push(i): empujón extra
  template <typename F>
  void move(const float *rest, float elapsed, F push) {
    const float step = 1 / 120.0f;
    for (pending += elapsed; pending >= step; pending -= step) {
      float off[N];
      for (int i = 0; i < N; i++) off[i] = depth[i] - rest[i];
      for (int i = 0; i < N; i++) {
        float inner = off[max(0, i - 1)], outer = i + 1 < N ? off[i + 1] : off[i] * 0.5f;
        speed[i] += (900 * (inner + outer - 2 * off[i]) - 70 * off[i] - 4.2f * speed[i] + push(i)) * step;
      }
      for (int i = 0; i < N; i++) depth[i] += speed[i] * step;
    }
  }
};

// Aro punteado de la meta; late cuando el peso está justo
static void uiGoalRing(float x, float y, bool there) {
  float now = millis() / 1000.0f, grow = there ? 4 * fmodf(now, 1) : 0;
  for (int k = 0; k < 28; k++) {
    float t = TWO_PI * k / 28 + now * 0.4f;
    uiSpot(x + (20 + grow) * uiCos(t), y + (6 + grow * 0.3f) * uiSin(t), there ? 1.5f : 0.9f, uiEven, there ? 255 : 190);
  }
}

// Pozo: cada gota golpea la malla y el peso la hunde hasta el aro de la meta. El aro blanco baja
// con el peso que deberías llevar. Rápido: se tuerce en remolino; lento: se ladea
static void uiArtWell(const UiArt &a) {
  const int rings = 18, spokes = 24;
  const float top = artY - 58 * artScale, goal = 134 * artScale, dropFrom = artY - 100 * artScale;
  static UiMembrane<rings> mesh;
  static unsigned long last = 0;
  static float fall = 0;  // Caída de las gotas, 0-1
  unsigned long gap = millis() - last;
  float elapsed = min(0.1f, gap / 1000.0f);
  last = millis();

  float part = a.part > 1 ? 1 + 0.16f * (1 - expf((1 - a.part) * 6)) : a.part;  // Que no se salga de la órbita
  float radius[rings], rest[rings];
  for (int i = 0; i < rings; i++) {
    radius[i] = 2 + 84 * powf(i / (rings - 1.0f), 1.5f);
    float pull = 1 / (1 + radius[i] * radius[i] / 300);
    rest[i] = part * goal * max(0.0f, (pull - 0.039f) / 0.948f);
  }
  if (gap > 500) {  // Acaba de aparecer: ya acomodada
    mesh = {};
    memcpy(mesh.depth, rest, sizeof(rest));
  }
  bool dripping = a.flow > 0.1f;
  if (dripping) {
    float before = fall;
    fall += elapsed * (1 + a.flow * 0.5f);
    if ((int)(fall * 2) != (int)(before * 2)) mesh.speed[0] += 260;  // Cayó una de las dos
    if (fall >= 1) fall -= 1;
  }
  mesh.move(rest, elapsed, [](int) { return 0.0f; });

  bool there = a.grow >= 1 && a.over <= 0;
  uiGoalRing(artX, top + goal, there);
  float time = a.seconds / optimalShotSeconds;
  if (coffeeBtnState && time < 1) {
    for (int k = 0; k < 20; k++) {
      float t = TWO_PI * k / 20;
      uiSpot(artX + 25 * uiCos(t), top + goal * uiPaceWeight(time) + 7.5f * uiSin(t), 0.9f, uiText1, 200);
    }
  }

  float px[spokes], py[spokes], tipX = artX, tipY = top;
  float glow = a.perfect ? (1 - fmodf(millis() / 1600.0f, 1)) * 1.2f : -1;  // Una luz sube del fondo a la orilla
  for (int i = rings - 1; i >= 0; i--) {  // De la orilla al centro
    float sunk = mesh.depth[i] / goal, deep = constrain(sunk, 0.0f, 1.0f);
    uint16_t ink = sprite.alphaBlend(min(1.0f, fabsf(sunk) * 6) * 230, uiArtInk(a, deep, 255), uiSteel);
    float lit = glow < 0 ? 0 : max(0.0f, 1 - fabsf(deep - glow) * 6);
    if (lit > 0) ink = sprite.alphaBlend(lit * 255, uiText1, ink);
    float twist = max(0.0f, a.ahead) * 5.5f * deep + a.spin * 0.3f;
    float lean = min(0.0f, a.ahead) * 34 * deep * uiSin(a.spin * 1.4f + deep * 2.5f);
    float x[spokes], y[spokes];
    for (int k = 0; k < spokes; k++) {
      float t = TWO_PI * k / spokes + twist, burst = uiArtBurst(a, i * 31 + k);
      x[k] = artX + (lean + radius[i] * uiCos(t)) * burst;
      y[k] = artY + (top - artY + mesh.depth[i] + radius[i] * 0.25f * uiSin(t)) * burst;
    }
    for (int k = 0; k < spokes; k++) {
      int next = (k + 1) % spokes;
      int light = 175 + 80 * uiSin(TWO_PI * k / spokes + twist);  // Más clara al frente
      uiLine(x[k], y[k], x[next], y[next], ink, light);
      if (i < rings - 1) uiLine(px[k], py[k], x[k], y[k], ink, light * 0.6f);
    }
    memcpy(px, x, sizeof(px));
    memcpy(py, y, sizeof(py));
    tipX = artX + lean;
    tipY = top + mesh.depth[i];
  }
  if (dripping) {
    for (int k = 0; k < 2; k++) {
      float t = fmodf(fall + k * 0.5f, 1);
      float y = dropFrom + (tipY - dropFrom) * t * t;
      float x = artX + (tipX - artX) * t * t;
      uiLine(x, y - 3 - 12 * t, x, y, uiText1, 130);
      uiSpot(x, y, 2.4f, uiText1, 255);
    }
  }
  uiSpot(tipX, tipY - 2, 3 + 2.5f * min(1.0f, part), a.accent, 255);
}

#include "art3d.h"

// ============================================================================
// ÓRBITA
// ============================================================================
static void uiOrbitPoint(float turn, float &x, float &y) {
  x = artX + artOrbit * uiSin(turn * TWO_PI);
  y = artY - artOrbit * uiCos(turn * TWO_PI);
}

// Dos puntos dan una vuelta: el lleno con el tiempo y el hueco con el peso. Juntos = en
// ritmo. La meta de los dos está arriba
static void uiOrbit(const UiArt &a) {
  const int marks = 90;
  float time = a.seconds / optimalShotSeconds, x, y;
  float window = shotTimeTolerance / optimalShotSeconds;
  for (int i = 0; i < marks; i++) {
    float turn = i / (float)marks;
    bool goal = turn <= window || turn >= 1 - window;
    uiOrbitPoint(turn, x, y);
    if (a.perfect) {  // Una luz da vueltas por toda la órbita
      float tail = turn - fmodf(millis() / 1600.0f, 1);
      if (tail > 0) tail -= 1;
      uiSpot(x, y, 1.2f + 1.6f * (1 + tail), uiEven, 110 + 145 * (1 + tail));
      continue;
    }
    uiSpot(x, y, goal ? 1.6f : 0.8f, goal ? uiEven : uiSteel, goal ? 255 : (turn < time ? 200 : 75));
  }
  if (a.perfect) return;
  uiOrbitPoint(min(1.95f, time), x, y);
  uiSpot(x, y, 6, TFT_BLACK, 255);
  uiSpot(x, y, 3.5f, uiText1, 255);
  uiOrbitPoint(min(1.95f, uiPaceTime(a.part)), x, y);
  uiSpot(x, y, 5.5f, a.accent, 255);
  uiSpot(x, y, 3.5f, TFT_BLACK, 255);
}

static void uiDrawFigure(const UiArt &a) {
  if (a.kind == ART_SPHERE) uiArtSphere(a);
  else if (a.kind == ART_SEEDS) uiArtSeeds(a);
  else if (a.kind == ART_TORUS) uiArtTorus(a);
  else if (a.kind == ART_WAVES) uiArtWaves(a);
  else if (a.kind == ART_CRYSTAL) uiArtCrystal(a);
  else if (a.kind == ART_SUN) uiArtSun(a);
  else if (a.kind == ART_WELL) uiArtWell(a);
  else if (a.kind == ART_TUNNEL) uiArtTunnel(a);
  else if (a.kind == ART_KNOT) uiArtKnot(a);
  else if (a.kind == ART_GALAXY) uiArtGalaxy(a);
  else if (a.kind == ART_HELIX) uiArtHelix(a);
  else if (a.kind == ART_TESSERACT) uiArtTesseract(a);
  else if (a.kind == ART_ATTRACTOR) uiArtAttractor(a);
  else uiArtMountain(a);
}

// Para las figuras que no siguen a un shot: giran solas y los colores las recorren
static void uiFreeArt(UiArt &a, float dt) {
  float now = millis() / 1000.0f;
  a.ahead = 0.35f * uiSin(now * 0.13f);
  a.flow = 1.2f;
  a.seconds = a.part * optimalShotSeconds;
  a.spin += dt * 0.35f;
  a.line = uiSteel;
  for (int i = 0; i < artPaints; i++) a.paint[i] = 0.9f * uiSin(i * 0.13f - now * 0.25f);
  a.accent = uiTone(a.paint[artPaints - 1]);
}

static void uiDrawArt(const UiArt &a) {
  uiOrbit(a);
  uiDrawFigure(a);
}
