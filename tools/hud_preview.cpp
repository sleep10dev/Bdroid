/* SPDX-License-Identifier: GPL-3.0-or-later */
/** arquivo: tools/hud_preview.cpp (grupo bdroid)
 *
 * Rasteriza o HUD no host, sem OpenGL e sem aparelho, para conferir o layout.
 *
 * Compila contra android/app/src/main/cpp/touch_hud.hh com -DBDROID_HUD_NO_GL
 * (nenhuma dependencia alem da biblioteca padrao) e escreve um PPM. Tambem
 * valida a geometria: botao fora da tela, texto que nao cabe e sobreposicao
 * entre botoes/painel.
 *
 *   g++ -std=c++20 -O2 -I android/app/src/main/cpp tools/hud_preview.cpp -o hud_preview
 *   ./hud_preview 0 hud.ppm 0 1080 2244
 *
 * Argumentos: pagina saida.ppm [ascii 0|1] [largura] [altura]
 */
#define BDROID_HUD_NO_GL 1
#include "touch_hud.hh"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace bdroid_hud;

struct Image {
  int w, h;
  std::vector<float> rgb;

  Image(int width, int height) : w(width), h(height), rgb((size_t)width * height * 3, 0.0f) {}

  void fill(float r, float g, float b)
  {
    for (size_t i = 0; i < rgb.size(); i += 3) {
      rgb[i] = r;
      rgb[i + 1] = g;
      rgb[i + 2] = b;
    }
  }

  void blend(int x, int y, const float *c, float a)
  {
    if (x < 0 || y < 0 || x >= w || y >= h) return;
    float *p = &rgb[((size_t)y * w + x) * 3];
    p[0] = p[0] * (1.0f - a) + c[0] * a;
    p[1] = p[1] * (1.0f - a) + c[1] * a;
    p[2] = p[2] * (1.0f - a) + c[2] * a;
  }
};

static void raster_tri(Image &img, const float *v0, const float *v1, const float *v2)
{
  const float minx = std::max(0.0f, std::min({v0[0], v1[0], v2[0]}));
  const float maxx = std::min((float)img.w - 1.0f, std::max({v0[0], v1[0], v2[0]}));
  const float miny = std::max(0.0f, std::min({v0[1], v1[1], v2[1]}));
  const float maxy = std::min((float)img.h - 1.0f, std::max({v0[1], v1[1], v2[1]}));
  if (maxx < minx || maxy < miny) return;

  const float x0 = v0[0], y0 = v0[1];
  const float x1 = v1[0], y1 = v1[1];
  const float x2 = v2[0], y2 = v2[1];
  const float area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
  if (std::fabs(area) < 1e-6f) return;

  for (int y = (int)miny; y <= (int)maxy; ++y) {
    for (int x = (int)minx; x <= (int)maxx; ++x) {
      const float px = (float)x + 0.5f, py = (float)y + 0.5f;
      const float w0 = ((x1 - px) * (y2 - py) - (x2 - px) * (y1 - py)) / area;
      const float w1 = ((x2 - px) * (y0 - py) - (x0 - px) * (y2 - py)) / area;
      const float w2 = 1.0f - w0 - w1;
      if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f) continue;
      const float c[3] = {w0 * v0[2] + w1 * v1[2] + w2 * v2[2],
                          w0 * v0[3] + w1 * v1[3] + w2 * v2[3],
                          w0 * v0[4] + w1 * v1[4] + w2 * v2[4]};
      const float a = w0 * v0[5] + w1 * v1[5] + w2 * v2[5];
      img.blend(x, y, c, a);
    }
  }
}

static void render(Canvas &cv, Image &img)
{
  const size_t n = cv.verts.size() / 6;
  for (size_t i = 0; i + 2 < n; i += 3) {
    raster_tri(img, &cv.verts[i * 6], &cv.verts[(i + 1) * 6], &cv.verts[(i + 2) * 6]);
  }
}

static void write_ppm(const Image &img, const char *path)
{
  std::FILE *f = std::fopen(path, "wb");
  std::fprintf(f, "P6\n%d %d\n255\n", img.w, img.h);
  std::vector<unsigned char> line((size_t)img.w * 3);
  for (int y = 0; y < img.h; ++y) {
    for (int x = 0; x < img.w; ++x) {
      for (int c = 0; c < 3; ++c) {
        float v = std::clamp(img.rgb[((size_t)y * img.w + x) * 3 + c], 0.0f, 1.0f);
        line[(size_t)x * 3 + c] = (unsigned char)(v * 255.0f + 0.5f);
      }
    }
    std::fwrite(line.data(), 1, line.size(), f);
  }
  std::fclose(f);
}

static void ascii(const Image &img, int cols)
{
  static const char *ramp = " .:-=+*#%@";
  const int rows = (int)((float)cols * (float)img.h / (float)img.w * 0.5f);
  std::printf("\n");
  for (int ry = 0; ry < rows; ++ry) {
    std::string line;
    for (int rx = 0; rx < cols; ++rx) {
      int x0 = rx * img.w / cols, x1 = std::max(x0 + 1, (rx + 1) * img.w / cols);
      int y0 = ry * img.h / rows, y1 = std::max(y0 + 1, (ry + 1) * img.h / rows);
      double tot = 0.0;
      int n = 0;
      for (int y = y0; y < y1; y += 3) {
        for (int x = x0; x < x1; x += 3) {
          const float *p = &img.rgb[((size_t)y * img.w + x) * 3];
          tot += 0.299 * p[0] + 0.587 * p[1] + 0.114 * p[2];
          ++n;
        }
      }
      const double v = tot / (n > 0 ? n : 1);
      int idx = (int)(v * 9.999);
      line.push_back(ramp[std::clamp(idx, 0, 9)]);
    }
    std::printf("%s\n", line.c_str());
  }
}

int main(int argc, char **argv)
{
  const int page = (argc > 1) ? std::atoi(argv[1]) : 0;
  const bool want_ascii = (argc > 3);
  const int w = (argc > 4) ? std::atoi(argv[4]) : 1080;
  const int h = (argc > 5) ? std::atoi(argv[5]) : 2244;
  const char *out = (argc > 2) ? argv[2] : "hud.ppm";

  HudState state;
  state.page = page;
  state.active_tool = (page == 0) ? TOOL_EXTRUDE
                       : (page == 1) ? TOOL_ROTATE
                       : (page == 2) ? TOOL_EXPORT_OBJ
                                     : TOOL_AXIS;
  state.can_undo = true;
  state.can_redo = false;
  state.verts = 482;
  state.faces = 480;
  state.selected = 12;
  state.axis = 2;
  state.wireframe = (page == 3);
  state.grid = true;
  state.strength = 0.62f;
  state.cuts = 2;

  HudLayout layout = build_layout(w, h, state);

  int problems = 0;
  for (size_t i = 0; i < layout.buttons.size(); ++i) {
    const Button &a = layout.buttons[i];
    if (a.x < 0 || a.y < 0 || a.x + a.w > (float)w + 0.5f || a.y + a.h > (float)h + 0.5f) {
      std::printf("FORA DA TELA: %s (%.0f,%.0f %.0fx%.0f)\n", a.label, (double)a.x,
                  (double)a.y, (double)a.w, (double)a.h);
      ++problems;
    }
    const float scale = Canvas::text_scale_to_fit(a.label, a.w * 0.78f, a.h * 0.52f);
    if (scale <= 0.0f || 7.0f * scale > a.h * 0.80f) {
      std::printf("TEXTO NAO CABE: %s escala=%.2f h=%.0f\n", a.label, (double)scale, (double)a.h);
      ++problems;
    }
    for (size_t j = i + 1; j < layout.buttons.size(); ++j) {
      const Button &b = layout.buttons[j];
      const bool overlap = a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
      if (overlap) {
        std::printf("SOBREPOSICAO: %s x %s\n", a.label, b.label);
        ++problems;
      }
    }
  }
  if (layout.panel_w > 0.0f) {
    for (const Button &b : layout.buttons) {
      const bool overlap = layout.panel_x < b.x + b.w && b.x < layout.panel_x + layout.panel_w &&
                           layout.panel_y < b.y + b.h && b.y < layout.panel_y + layout.panel_h;
      if (overlap) {
        std::printf("PAINEL sobre %s\n", b.label);
        ++problems;
      }
    }
  }

  Canvas cv;
  draw_hud(cv, w, h, layout, state);

  Image img(w, h);
  img.fill(0.10f, 0.11f, 0.13f);
  render(cv, img);
  write_ppm(img, out);

  std::printf("%s pagina=%d: %d triangulos, %d botoes, %d sliders, painel=%.0fx%.0f, %d problemas\n",
              out, page, (int)(cv.verts.size() / 18), (int)layout.buttons.size(),
              (int)layout.sliders.size(), (double)layout.panel_w, (double)layout.panel_h,
              problems);
  if (want_ascii) {
    ascii(img, 76);
  }
  return problems > 0 ? 1 : 0;
}
