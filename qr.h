// Código QR versión 3, corrección L, modo byte: hasta 53 caracteres en 29 x 29 cuadros.
// Alcanza para "WIFI:T:WPA;S:red;P:clave;;" y no depende de ninguna librería.
#pragma once
#include <stdint.h>
#include <string.h>

struct QrCode {
  static const int size = 29, capacity = 53, dataBytes = 55, checkBytes = 15;
  uint32_t ink[size], fixed[size];  // Un bit por cuadro: oscuro, y si es parte del patrón

  bool dark(int x, int y) const { return ink[y] >> x & 1; }

  bool make(const char *text) {
    int length = strlen(text);
    if (length > capacity) return false;
    uint8_t bytes[dataBytes + checkBytes] = {};
    bytes[0] = 0x40 | length >> 4;  // Modo byte (4 bits) y largo (8 bits)
    bytes[1] = length << 4;
    for (int i = 0; i < length; i++) {
      bytes[i + 1] |= (uint8_t)text[i] >> 4;
      bytes[i + 2] = (uint8_t)text[i] << 4;
    }
    for (int i = length + 2, k = 0; i < dataBytes; i++, k++) bytes[i] = k % 2 ? 0x11 : 0xEC;
    addCheck(bytes);

    memset(ink, 0, sizeof(ink));
    memset(fixed, 0, sizeof(fixed));
    patterns();
    int bit = 0;
    for (int right = size - 1; right >= 1; right -= 2) {  // De dos en dos columnas, subiendo y bajando
      if (right == 6) right = 5;
      for (int step = 0; step < size; step++) {
        int y = (right + 1) & 2 ? step : size - 1 - step;
        for (int x = right; x > right - 2; x--) {
          if (fixed[y] >> x & 1) continue;
          bool on = bit < (int)sizeof(bytes) * 8 && (bytes[bit >> 3] >> (7 - (bit & 7)) & 1);
          bit++;
          if (on != ((x + y) % 2 == 0)) ink[y] |= 1UL << x;  // Máscara 0
        }
      }
    }
    return true;
  }

private:
  static uint8_t times(uint8_t a, uint8_t b) {  // En el campo de 256 elementos del QR
    int z = 0;
    for (int i = 7; i >= 0; i--) z = (z << 1) ^ ((z >> 7) * 0x11D) ^ ((b >> i & 1) * a);
    return z;
  }

  static void addCheck(uint8_t *bytes) {  // Reed-Solomon
    uint8_t divisor[checkBytes] = {};
    divisor[checkBytes - 1] = 1;
    uint8_t root = 1;
    for (int i = 0; i < checkBytes; i++, root = times(root, 2)) {
      for (int j = 0; j < checkBytes; j++) divisor[j] = times(divisor[j], root) ^ (j + 1 < checkBytes ? divisor[j + 1] : 0);
    }
    uint8_t *check = bytes + dataBytes;
    for (int i = 0; i < dataBytes; i++) {
      uint8_t factor = bytes[i] ^ check[0];
      memmove(check, check + 1, checkBytes - 1);
      check[checkBytes - 1] = 0;
      for (int j = 0; j < checkBytes; j++) check[j] ^= times(divisor[j], factor);
    }
  }

  void put(int x, int y, bool on) {
    if (x < 0 || y < 0 || x >= size || y >= size) return;
    fixed[y] |= 1UL << x;
    if (on) ink[y] |= 1UL << x;
    else ink[y] &= ~(1UL << x);
  }

  void rings(int cx, int cy, int reach, uint32_t darkRings) {
    for (int dy = -reach; dy <= reach; dy++) {
      for (int dx = -reach; dx <= reach; dx++) {
        int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
        put(cx + dx, cy + dy, darkRings >> (ax > ay ? ax : ay) & 1);
      }
    }
  }

  void patterns() {
    for (int i = 0; i < size; i++) {
      put(6, i, i % 2 == 0);
      put(i, 6, i % 2 == 0);
    }
    rings(3, 3, 4, 0b01011);  // Las tres esquinas, con su orilla clara
    rings(size - 4, 3, 4, 0b01011);
    rings(3, size - 4, 4, 0b01011);
    rings(22, 22, 2, 0b101);

    int format = 0b01000, rest = format;  // Corrección L, máscara 0
    for (int i = 0; i < 10; i++) rest = (rest << 1) ^ ((rest >> 9) * 0x537);
    format = (format << 10 | rest) ^ 0x5412;
    for (int i = 0; i < 15; i++) {
      bool on = format >> i & 1;
      if (i < 6) put(8, i, on);
      else if (i < 8) put(8, i + 1, on);
      else if (i == 8) put(7, 8, on);
      else put(14 - i, 8, on);
      if (i < 8) put(size - 1 - i, 8, on);
      else put(8, size - 15 + i, on);
    }
    put(8, size - 8, true);
  }
};
