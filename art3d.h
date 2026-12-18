// Figuras del shot en 3D. Se incluye desde art.h y siguen las mismas reglas que las demás:
// grow las construye, flow y spin las mueven, ahead las deforma y over las hace estallar.
// Las coordenadas van de -1 a 1 (1 = artR): x a la derecha, y hacia arriba, z hacia quien mira.
#pragma once

struct UiEye {
  float cy, sy, cp, sp, cr, sr;

  // yaw: gira sobre el eje vertical. pitch: cuánto se ve desde arriba. roll: ladea la imagen
  UiEye(float yaw, float pitch, float roll = 0)
      : cy(uiCos(yaw)), sy(uiSin(yaw)), cp(uiCos(pitch)), sp(uiSin(pitch)), cr(uiCos(roll)), sr(uiSin(roll)) {}

  // Con perspectiva. Devuelve qué tan cerca queda: -1 = al fondo, 1 = al frente
  float place(float x, float y, float z, float &sx, float &sy2) const {
    float x1 = x * cy + z * sy, z1 = z * cy - x * sy;
    float y1 = y * cp - z1 * sp, z2 = z1 * cp + y * sp;
    float scale = artR * 3.4f / (3.4f - min(z2, 2.0f));
    sx = artX + (x1 * cr - y1 * sr) * scale;
    sy2 = artY - (x1 * sr + y1 * cr) * scale;
    return z2;
  }
};

static int uiDepthLight(float z) {  // Lo del fondo, más oscuro
  return constrain(135 + 115 * z, 35.0f, 250.0f);
}

// Túnel: dos embudos unidos por la garganta, de arriba hacia abajo. La luz lo atraviesa con cada
// gota. Rápido: se retuerce; lento: la garganta se ladea
static void uiArtTunnel(const UiArt &a) {
  const int rings = 25, spokes = 20;
  UiEye eye(a.spin * 0.35f, 0.5f + 0.1f * uiSin(a.spin * 0.5f));
  float px[spokes], py[spokes], done = a.grow * (rings - 1);
  float flash = fmodf(a.spin * 0.9f, 1) * 1.2f;
  for (int i = 0; i < done + 1 && i < rings; i++) {
    float at = min((float)i, done) / (rings - 1), v = 1 - 2 * at;
    float r = 0.13f * coshf(v * 2.5f), y = 0.64f * uiSin(v * HALF_PI);
    float twist = v * (0.6f + 4.5f * max(0.0f, a.ahead)), lean = min(0.0f, a.ahead) * 0.55f * (1 - v * v) * uiSin(a.spin);
    float lit = max(0.0f, 1 - fabsf(at - flash) * 9) * (a.flow > 0.1f);
    bool tip = a.grow < 1 && i >= done;
    uint16_t ink = tip ? a.accent : sprite.alphaBlend(lit * 255, uiText1, uiArtInk(a, at, 190));
    float x[spokes], yy[spokes], z[spokes];
    for (int k = 0; k < spokes; k++) {
      float t = TWO_PI * k / spokes + twist, burst = uiArtBurst(a, i * 31 + k);
      z[k] = eye.place((lean + r * uiCos(t)) * burst, y * burst, r * uiSin(t) * burst, x[k], yy[k]);
    }
    for (int k = 0; k < spokes; k++) {
      int next = (k + 1) % spokes, light = min(255, uiDepthLight(z[k] * 1.1f) + (int)(lit * 120));
      uiLine(x[k], yy[k], x[next], yy[next], ink, tip ? 255 : light);
      if (i) uiLine(px[k], py[k], x[k], yy[k], ink, light * 0.65f);
    }
    memcpy(px, x, sizeof(px));
    memcpy(py, yy, sizeof(py));
  }
}

// Nudo: un tubo que se persigue a sí mismo y se cierra en la meta. Rápido: se hincha a saltos;
// lento: se adelgaza y se cuelga
static void uiArtKnot(const UiArt &a) {
  const int parts = 96, sides = 6;
  UiEye eye(a.spin * 0.3f, 0.95f + 0.45f * uiSin(a.spin * 0.23f), a.spin * 0.12f);
  auto path = [&](float t, float *p) {
    float wide = 2 + uiCos(3 * t);
    p[0] = wide * uiCos(2 * t) * 0.27f;
    p[1] = uiSin(3 * t) * 0.33f + min(0.0f, a.ahead) * 0.3f * uiCos(2 * t);
    p[2] = wide * uiSin(2 * t) * 0.27f;
  };
  float px[sides], py[sides], done = a.grow * parts;
  for (int i = 0; i < done + 1 && i <= parts; i++) {
    float at = min((float)i, done) / parts, t = at * TWO_PI, p[3], q[3];
    path(t, p);
    path(t + 0.02f, q);
    float tx = q[0] - p[0], ty = q[1] - p[1], tz = q[2] - p[2];
    // Dos ejes perpendiculares al tubo: b = tangente x posición, n = b x tangente
    float bx = ty * p[2] - tz * p[1], by = tz * p[0] - tx * p[2], bz = tx * p[1] - ty * p[0];
    float nx = by * tz - bz * ty, ny = bz * tx - bx * tz, nz = bx * ty - by * tx;
    float lb = 1 / max(1e-6f, sqrtf(bx * bx + by * by + bz * bz)), ln = 1 / max(1e-6f, sqrtf(nx * nx + ny * ny + nz * nz));
    float tube = 0.135f * (1 + 0.45f * min(0.0f, a.ahead) + 0.55f * max(0.0f, a.ahead) * uiSin(t * 16 + a.spin * 5));
    bool tip = a.grow < 1 && i >= done;
    uint16_t ink = tip ? a.accent : uiArtInk(a, at, 200);
    float x[sides], y[sides], z[sides], burst = uiArtBurst(a, i);
    for (int k = 0; k < sides; k++) {
      float phi = TWO_PI * k / sides + a.spin * 0.6f, u = tube * uiCos(phi) * lb, v = tube * uiSin(phi) * ln;
      z[k] = eye.place((p[0] + bx * u + nx * v) * burst, (p[1] + by * u + ny * v) * burst, (p[2] + bz * u + nz * v) * burst, x[k], y[k]);
    }
    for (int k = 0; k < sides; k++) {
      int next = (k + 1) % sides, light = uiDepthLight(z[k] * 1.3f);
      uiLine(x[k], y[k], x[next], y[next], ink, tip ? 255 : light * 0.7f);
      if (i) uiLine(px[k], py[k], x[k], y[k], ink, light);
    }
    memcpy(px, x, sizeof(px));
    memcpy(py, y, sizeof(py));
  }
}

// Galaxia: el bulbo primero y luego los brazos, estrella por estrella. Rápido: los brazos se
// enredan; lento: las estrellas se dispersan
static void uiArtGalaxy(const UiArt &a) {
  const int stars = 900, bulb = 200;
  UiEye eye(a.spin * 0.4f, 0.62f + 0.16f * uiSin(a.spin * 0.21f), -0.3f);
  int end = a.grow * stars;
  float loose = 0.55f - min(0.0f, a.ahead) * 1.7f;
  for (int i = 0; i < end; i++) {
    float h1 = uiHash(i * 3 + 1), h2 = uiHash(i * 3 + 2) - 0.5f, h3 = uiHash(i * 3 + 3) - 0.5f;
    float x, y, z;
    if (i < bulb) {
      float phi = h1 * TWO_PI, r = 0.27f * sqrtf(fabsf(h2) * 2), high = h3 * 2;
      x = r * uiCos(phi);
      z = r * uiSin(phi);
      y = 0.2f * high * (1 - r * 2);
    } else {
      float part = sqrtf((i - bulb + 1) / (float)(stars - bulb)), r = 0.14f + 0.82f * part;
      float phi = (i % 3) * TWO_PI / 3 - r * (4.6f + 4 * max(0.0f, a.ahead)) + h2 * loose * 1.5f;
      r += h3 * 0.12f * loose;
      x = r * uiCos(phi);
      z = r * uiSin(phi);
      y = (h1 - 0.5f) * (0.07f + 0.35f * max(0.0f, loose - 0.55f));
    }
    float burst = uiArtBurst(a, i), sx, sy, near = eye.place(x * burst, y * burst, z * burst, sx, sy);
    bool fresh = end - i < 16 && a.grow < 1;
    float blink = 0.75f + 0.25f * uiSin(a.spin * 6 + i);
    uiSpot(sx, sy, fresh ? 2.2f : 0.9f + 1.3f * h1 * h1 * h1 + 0.4f * near, fresh ? a.accent : uiArtInk(a, i / (float)stars, i < bulb ? 40 : 90 + i % 4 * 55),
           fresh ? 255 : min(255.0f, uiDepthLight(near) * 1.45f) * blink);
  }
}

// Hélice: dos hebras y sus peldaños, de abajo hacia arriba. Rápido: se enrosca de más; lento: se
// desenrosca hasta quedar casi en escalera
static void uiArtHelix(const UiArt &a) {
  const int steps = 84, every = 4;
  UiEye eye(a.spin * 0.8f, 0.22f, 0.42f + 0.1f * uiSin(a.spin * 0.3f));
  float turns = 1.7f + a.ahead * (a.ahead > 0 ? 1.6f : 1.4f), done = a.grow * steps;
  float px[2] = {}, py[2] = {}, pz[2] = {};
  for (int i = 0; i < done + 1 && i <= steps; i++) {
    float at = min((float)i, done) / steps, burst = uiArtBurst(a, i), x[2], y[2], z[2];
    float breath = 0.46f + 0.03f * uiSin(at * 9 - a.spin * 2);
    for (int k = 0; k < 2; k++) {
      float phi = (at - 0.5f) * turns * TWO_PI + k * 2.5f;  // Como el ADN: las hebras no van opuestas
      z[k] = eye.place(breath * uiCos(phi) * burst, (at * 1.72f - 0.86f) * burst, breath * uiSin(phi) * burst, x[k], y[k]);
    }
    uint16_t ink = uiArtInk(a, at, 220);
    for (int k = 0; i && k < 2; k++) {  // Cinta: más gruesa al frente
      int light = uiDepthLight(z[k] * 1.8f);
      for (float off = -1.5f; off <= 1.5f; off += 1) uiLine(px[k], py[k] + off, x[k], y[k] + off, ink, light * (fabsf(off) > 1 ? 0.45f * (1 + z[k]) : 1));
    }
    if (i % every == 0 && i <= done) {
      int light = uiDepthLight((z[0] + z[1]) * 0.9f);
      float mx = (x[0] + x[1]) / 2, my = (y[0] + y[1]) / 2;
      uiLine(x[0], y[0], mx, my, ink, light);
      uiLine(mx, my, x[1], y[1], a.line, light);
      for (int k = 0; k < 2; k++) uiSpot(x[k], y[k], 2.6f + 1.8f * z[k], k ? a.line : ink, uiDepthLight(z[k] * 1.8f));
    }
    memcpy(px, x, sizeof(px));
    memcpy(py, y, sizeof(py));
    memcpy(pz, z, sizeof(pz));
  }
  if (a.grow < 1) for (int k = 0; k < 2; k++) uiSpot(px[k], py[k], 4 + pz[k], a.accent, 255);
}

// Hipercubo: un cubo de cuatro dimensiones que se voltea por dentro, con la estela de su giro.
// Fuera de ritmo, sus esquinas dejan de estar a escuadra
static void uiArtTesseract(const UiArt &a) {
  const int echoes = 5, corners = 16, edges = 32;
  for (int e = echoes - 1; e >= 0; e--) {
    float spin = a.spin - e * 0.075f;
    UiEye eye(spin * 0.45f, 0.42f);
    float c1 = uiCos(spin * 0.55f), s1 = uiSin(spin * 0.55f), c2 = uiCos(spin * 0.34f), s2 = uiSin(spin * 0.34f);
    float x[corners], y[corners], z[corners];
    for (int i = 0; i < corners; i++) {
      float v[4];
      for (int d = 0; d < 4; d++) v[d] = (i >> d & 1 ? 1 : -1) + a.ahead * 0.38f * uiSin(spin * 3 + i * 2.1f + d * 1.7f);
      float vx = v[0] * c1 - v[3] * s1, w = v[0] * s1 + v[3] * c1;
      float vy = v[1] * c2 - w * s2;
      w = v[1] * s2 + w * c2;
      float near = 0.98f * (1 - 0.22f * fabsf(a.ahead)) / (2.75f - constrain(w, -2.0f, 2.0f)) * uiArtBurst(a, i);
      z[i] = eye.place(vx * near, vy * near, v[2] * near, x[i], y[i]);
    }
    int n = 0;
    for (int i = 0; i < corners; i++) {
      for (int d = 0; d < 4; d++) {
        int j = i | 1 << d;
        if (j == i) continue;
        float t = constrain(a.grow * edges - n, 0.0f, 1.0f), at = n++ / (float)edges;
        if (t <= 0) continue;
        uint16_t ink = e ? uiArtInk(a, at, 255) : uiArtInk(a, at, 130);
        float ex = x[i] + (x[j] - x[i]) * t, ey = y[i] + (y[j] - y[i]) * t;
        int light = e ? 95 - e * 17 : uiDepthLight((z[i] + z[j]) * 0.9f);
        uiLine(x[i], y[i], ex, ey, ink, light);
        if (e) continue;
        uiLine(x[i], y[i] + 1, ex, ey + 1, ink, light * 0.7f);
        if (t < 1) uiSpot(ex, ey, 4, a.accent, 255);
        uiSpot(x[i], y[i], 2.8f + 1.5f * z[i], uiArtInk(a, at, 255), 255);
        if (t >= 1) uiSpot(x[j], y[j], 2.8f + 1.5f * z[j], uiArtInk(a, at, 255), 255);
      }
    }
  }
}

// Atractor de Lorenz: una sola línea que nunca se repite y dibuja dos alas. Rápido: vibra; lento:
// las alas se caen
static void uiArtAttractor(const UiArt &a) {
  const int points = 900;
  static float (*path)[3] = NULL;
  if (!path) {  // Se calcula una vez
    path = (float (*)[3])malloc(points * sizeof(*path));
    if (!path) return;
    float x = 1, y = 1, z = 20;
    for (int i = -900; i < points; i++) {
      for (int k = 0; k < 4; k++) {
        float dx = 10 * (y - x), dy = x * (28 - z) - y, dz = x * y - z * 8 / 3;
        x += dx * 0.004f;
        y += dy * 0.004f;
        z += dz * 0.004f;
      }
      if (i < 0) continue;
      path[i][0] = x / 27;
      path[i][1] = (z - 25) / 27;
      path[i][2] = y / 34;
    }
  }
  UiEye eye(a.spin * 0.35f, 0.18f + 0.12f * uiSin(a.spin * 0.4f));
  int end = a.grow * (points - 1);
  float px = 0, py = 0, comet = fmodf(a.spin * 0.16f, 1) * points;
  for (int i = 0; i <= end; i++) {
    float x = path[i][0], y = path[i][1], z = path[i][2], burst = uiArtBurst(a, i / 5);
    if (a.ahead > 0) y += a.ahead * 0.11f * uiSin(i * 0.9f + a.spin * 9);
    else y += a.ahead * 0.75f * (x * x + z * z) - a.ahead * 0.12f;
    float sx, sy, near = eye.place(x * burst, y * burst, z * burst, sx, sy);
    float behind = fmodf(comet - i + points, points), lit = behind < 70 ? 1 - behind / 70 : 0;  // Un cometa la recorre
    uint16_t ink = sprite.alphaBlend(lit * 255, uiText1, uiArtInk(a, i / (float)points, 200));
    int light = max(uiDepthLight(near * 1.4f), (int)(lit * 255));
    if (i) uiLine(px, py, sx, sy, ink, light);
    if (i && (near > 0.1f || lit > 0)) uiLine(px, py + 1, sx, sy + 1, ink, light * (lit > 0 ? 1 : min(1.0f, near * 1.6f)));  // Más gruesa al frente
    px = sx;
    py = sy;
  }
  uiSpot(px, py, 4, a.accent, 255);
}

// Montaña: el peso la levanta hasta que la cima toca el aro de la meta. Rápido: le salen picos;
// lento: la cima se dobla
static void uiArtMountain(const UiArt &a) {
  const int rings = 16, spokes = 30;
  const float base = -0.5f, top = 1.22f;
  UiEye eye(a.spin * 0.3f, 0.5f);
  float part = a.part > 1 ? 1 + 0.12f * (1 - expf((1 - a.part) * 6)) : a.part;
  float gx, gy;
  eye.place(0, base + top, 0, gx, gy);
  uiGoalRing(gx, gy, a.grow >= 1 && a.over <= 0);
  float px[spokes], py[spokes];
  for (int i = rings - 1; i >= 0; i--) {  // De la orilla a la cima
    float r = 0.92f * powf(i / (rings - 1.0f), 1.15f), cone = 1 / (1 + r * r * 22) - 0.051f;
    float x[spokes], y[spokes], z[spokes], high[spokes];
    for (int k = 0; k < spokes; k++) {
      float t = TWO_PI * k / spokes, c = uiCos(t), s = uiSin(t);
      // Cerros alrededor de la cima, que crecen con ella
      float hills = r * (1 - r) * (uiSin(c * r * 9 + 1) * uiCos(s * r * 8) + 0.6f * uiSin(s * r * 15 + c * 4) + 0.7f);
      float rough = max(0.0f, a.ahead) * 0.3f * (uiHash(i * 37 + k) - 0.3f) * min(1.0f, r * 5);
      high[k] = max(0.0f, part * (top * cone / 0.949f + 0.55f * hills + rough));
      float bend = min(0.0f, a.ahead) * 0.5f * high[k] * high[k], burst = uiArtBurst(a, i * 31 + k);
      z[k] = eye.place((r * c + bend) * burst, (base + high[k] + 0.012f * uiSin(r * 14 - a.spin * 5) * i / rings) * burst, r * s * burst, x[k], y[k]);
    }
    for (int k = 0; k < spokes; k++) {
      int next = (k + 1) % spokes, light = uiDepthLight(z[k]);
      float height = constrain(high[k] / top, 0.0f, 1.0f);
      uint16_t ink = sprite.alphaBlend(min(255.0f, 40 + height * 900), uiArtInk(a, height, 255), uiSteel);
      uiLine(x[k], y[k], x[next], y[next], ink, light);
      if (i < rings - 1 && i) uiLine(px[k], py[k], x[k], y[k], ink, light * 0.7f);
      if (!i && k % 3 == 0) uiLine(px[k], py[k], x[k], y[k], ink, light * 0.7f);
    }
    memcpy(px, x, sizeof(px));
    memcpy(py, y, sizeof(py));
  }
  uiSpot(px[0], py[0], 3 + 2 * min(1.0f, part), a.accent, 255);
  if (a.flow > 0.1f) {  // Las gotas caen en la cima
    for (int k = 0; k < 2; k++) {
      float t = fmodf(a.spin * 1.1f + k * 0.5f, 1), from = artY - 104 * artScale, y = from + (py[0] - from) * t * t;
      uiLine(px[0], y - 3 - 10 * t, px[0], y, uiText1, 130);
      uiSpot(px[0], y, 2.2f, uiText1, 255);
    }
  }
}
