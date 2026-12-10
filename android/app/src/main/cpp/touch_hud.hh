/* SPDX-License-Identifier: GPL-3.0-or-later */
/** \file
 * \ingroup bdroid
 *
 * HUD tátil do Bdroid: fonte 5x7, abas de categoria, paleta de ferramentas,
 * painel de contexto com sliders, gizmo de eixos e barra de status.
 *
 * A geometria é gerada em `Canvas` (só triângulos coloridos, sem OpenGL), e
 * `HudRenderer` apenas sobe o buffer para a GPU. Isso mantém o layout testável
 * fora do aparelho: o mesmo `build_layout` pode ser rasterizado no host.
 *
 * Compile com -DBDROID_HUD_NO_GL para usar só o layout (sem GLES).
 */

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

#ifndef BDROID_HUD_NO_GL
#  include <GLES3/gl3.h>
#endif

namespace bdroid_hud {

/* -------------------------------------------------------------------- */
/** \name Ferramentas
 * \{ */

enum ToolId {
  TOOL_NONE = 0,
  TOOL_SELECT,
  TOOL_EXTRUDE,
  TOOL_INSET,
  TOOL_BEVEL,
  TOOL_MOVE,
  TOOL_SUBDIV,
  TOOL_SMOOTH,
  TOOL_LOOPCUT,
  TOOL_DELETE,
  TOOL_ROTATE,
  TOOL_SCALE,
  TOOL_MIRROR,
  TOOL_SOLIDIFY,
  TOOL_TRIANGULATE,
  TOOL_WIREFRAME,
  TOOL_SPIN,
  TOOL_FLATTEN,
  TOOL_PRIM,
  TOOL_GRID,
  TOOL_MONKEY,
  TOOL_IMPORT,
  TOOL_EXPORT,
  TOOL_EXPORT_OBJ,
  TOOL_EXPORT_STL,
  TOOL_EXPORT_GLB,
  TOOL_VIEW_WIRE,
  TOOL_VIEW_GRID,
  TOOL_AXIS,
  TOOL_SELECT_ALL,
  TOOL_SELECT_NONE,
  TOOL_UNDO,
  TOOL_REDO,
  TOOL_SCRIPT,
  TOOL_COUNT
};

/** Abas da barra inferior. */
enum PageIndex {
  PAGE_MODEL = 0,
  PAGE_TRANSFORM,
  PAGE_FILE,
  PAGE_VIEW,
  PAGE_COUNT
};

/** Inteiro ajustável exposto no painel (CUT e SUB usam). */
constexpr int kMaxCuts = 4;

/** Parâmetros da ferramenta ativa, guardados por ferramenta. */
struct ToolParams {
  /** Força normalizada (0..1) de extrusão, inset, bevel, mover, escalar... */
  float strength[TOOL_COUNT];
  /** Cortes de subdivisão e loop cut (1..kMaxCuts). */
  int cuts;

  ToolParams()
  {
    for (int i = 0; i < TOOL_COUNT; ++i) {
      strength[i] = 0.5f;
    }
    cuts = 1;
  }
};

/** Ferramenta expõe slider de força? */
inline bool tool_has_strength(ToolId tool)
{
  switch (tool) {
    case TOOL_EXTRUDE:
    case TOOL_INSET:
    case TOOL_BEVEL:
    case TOOL_MOVE:
    case TOOL_ROTATE:
    case TOOL_SCALE:
    case TOOL_SOLIDIFY:
    case TOOL_WIREFRAME:
    case TOOL_SMOOTH:
      return true;
    default:
      return false;
  }
}

/** Ferramenta expõe contador de cortes? */
inline bool tool_has_cuts(ToolId tool)
{
  return tool == TOOL_SUBDIV || tool == TOOL_LOOPCUT;
}

/** Rótulos do eixo atual (0 = X, 1 = Y, 2 = Z). */
inline const char *const *axis_tags()
{
  static const char *const kTags[3] = {"X", "Y", "Z"};
  return kTags;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Fonte 5x7
 * \{ */

/** Cada linha usa os 5 bits baixos; o bit 4 é a coluna da esquerda. */
struct Glyph {
  uint8_t rows[7];
};

inline Glyph glyph(char ch)
{
  switch (ch) {
    case 'A': return {{0b01110, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001}};
    case 'B': return {{0b11110, 0b10001, 0b10001, 0b11110, 0b10001, 0b10001, 0b11110}};
    case 'C': return {{0b01110, 0b10001, 0b10000, 0b10000, 0b10000, 0b10001, 0b01110}};
    case 'D': return {{0b11110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b11110}};
    case 'E': return {{0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b11111}};
    case 'F': return {{0b11111, 0b10000, 0b10000, 0b11110, 0b10000, 0b10000, 0b10000}};
    case 'G': return {{0b01110, 0b10001, 0b10000, 0b10111, 0b10001, 0b10001, 0b01111}};
    case 'H': return {{0b10001, 0b10001, 0b10001, 0b11111, 0b10001, 0b10001, 0b10001}};
    case 'I': return {{0b11111, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b11111}};
    case 'J': return {{0b00111, 0b00010, 0b00010, 0b00010, 0b10010, 0b10010, 0b01100}};
    case 'K': return {{0b10001, 0b10010, 0b10100, 0b11000, 0b10100, 0b10010, 0b10001}};
    case 'L': return {{0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b10000, 0b11111}};
    case 'M': return {{0b10001, 0b11011, 0b10101, 0b10101, 0b10001, 0b10001, 0b10001}};
    case 'N': return {{0b10001, 0b11001, 0b10101, 0b10011, 0b10001, 0b10001, 0b10001}};
    case 'O': return {{0b01110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110}};
    case 'P': return {{0b11110, 0b10001, 0b10001, 0b11110, 0b10000, 0b10000, 0b10000}};
    case 'Q': return {{0b01110, 0b10001, 0b10001, 0b10001, 0b10101, 0b10010, 0b01101}};
    case 'R': return {{0b11110, 0b10001, 0b10001, 0b11110, 0b10100, 0b10010, 0b10001}};
    case 'S': return {{0b01111, 0b10000, 0b10000, 0b01110, 0b00001, 0b00001, 0b11110}};
    case 'T': return {{0b11111, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100}};
    case 'U': return {{0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01110}};
    case 'V': return {{0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b01010, 0b00100}};
    case 'W': return {{0b10001, 0b10001, 0b10001, 0b10101, 0b10101, 0b11011, 0b10001}};
    case 'X': return {{0b10001, 0b10001, 0b01010, 0b00100, 0b01010, 0b10001, 0b10001}};
    case 'Y': return {{0b10001, 0b10001, 0b01010, 0b00100, 0b00100, 0b00100, 0b00100}};
    case 'Z': return {{0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b10000, 0b11111}};
    case '0': return {{0b01110, 0b10001, 0b10011, 0b10101, 0b11001, 0b10001, 0b01110}};
    case '1': return {{0b00100, 0b01100, 0b00100, 0b00100, 0b00100, 0b00100, 0b01110}};
    case '2': return {{0b01110, 0b10001, 0b00001, 0b00010, 0b00100, 0b01000, 0b11111}};
    case '3': return {{0b11111, 0b00010, 0b00100, 0b00010, 0b00001, 0b10001, 0b01110}};
    case '4': return {{0b00010, 0b00110, 0b01010, 0b10010, 0b11111, 0b00010, 0b00010}};
    case '5': return {{0b11111, 0b10000, 0b11110, 0b00001, 0b00001, 0b10001, 0b01110}};
    case '6': return {{0b00110, 0b01000, 0b10000, 0b11110, 0b10001, 0b10001, 0b01110}};
    case '7': return {{0b11111, 0b00001, 0b00010, 0b00100, 0b01000, 0b01000, 0b01000}};
    case '8': return {{0b01110, 0b10001, 0b10001, 0b01110, 0b10001, 0b10001, 0b01110}};
    case '9': return {{0b01110, 0b10001, 0b10001, 0b01111, 0b00001, 0b00010, 0b01100}};
    case '-': return {{0b00000, 0b00000, 0b00000, 0b11111, 0b00000, 0b00000, 0b00000}};
    case '+': return {{0b00000, 0b00100, 0b00100, 0b11111, 0b00100, 0b00100, 0b00000}};
    case '/': return {{0b00001, 0b00010, 0b00010, 0b00100, 0b01000, 0b01000, 0b10000}};
    case '.': return {{0b00000, 0b00000, 0b00000, 0b00000, 0b00000, 0b01100, 0b01100}};
    case ':': return {{0b00000, 0b01100, 0b01100, 0b00000, 0b01100, 0b01100, 0b00000}};
    case '%': return {{0b11001, 0b11010, 0b00010, 0b00100, 0b01000, 0b01011, 0b10011}};
    case '<': return {{0b00010, 0b00100, 0b01000, 0b10000, 0b01000, 0b00100, 0b00010}};
    case '>': return {{0b01000, 0b00100, 0b00010, 0b00001, 0b00010, 0b00100, 0b01000}};
    case '|': return {{0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100, 0b00100}};
    default: return {{0, 0, 0, 0, 0, 0, 0}};
  }
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Canvas (geometria sem OpenGL)
 * \{ */

struct Color {
  float r, g, b, a;
};

inline Color rgba(float r, float g, float b, float a = 1.0f)
{
  return {r, g, b, a};
}

/**
 * Acumula triângulos em `verts` (x, y, r, g, b, a por vértice). Coordenadas em
 * pixels, origem no canto superior esquerdo.
 */
class Canvas {
 public:
  std::vector<float> verts;

  void clear()
  {
    verts.clear();
  }

  void tri(float x0, float y0, float x1, float y1, float x2, float y2, Color c)
  {
    push(x0, y0, c);
    push(x1, y1, c);
    push(x2, y2, c);
  }

  void quad(float x0,
            float y0,
            float x1,
            float y1,
            float x2,
            float y2,
            float x3,
            float y3,
            Color c)
  {
    tri(x0, y0, x1, y1, x2, y2, c);
    tri(x0, y0, x2, y2, x3, y3, c);
  }

  void rect(float x, float y, float w, float h, Color c)
  {
    quad(x, y, x + w, y, x + w, y + h, x, y + h, c);
  }

  /** Retângulo com cantos arredondados por quatro triângulos de corte. */
  void round_rect(float x, float y, float w, float h, float radius, Color c)
  {
    const float r = std::min(radius, std::min(w, h) * 0.5f);
    rect(x + r, y, w - 2.0f * r, h, c);
    rect(x, y + r, r, h - 2.0f * r, c);
    rect(x + w - r, y + r, r, h - 2.0f * r, c);
    corner(x + r, y + r, r, 3, c);
    corner(x + w - r, y + r, r, 0, c);
    corner(x + w - r, y + h - r, r, 1, c);
    corner(x + r, y + h - r, r, 2, c);
  }

  /** Segmento de reta com espessura, como um quadrilátero. */
  void line(float x0, float y0, float x1, float y1, float width, Color c)
  {
    const float dx = x1 - x0;
    const float dy = y1 - y0;
    const float len = std::sqrt(dx * dx + dy * dy);
    if (len < 1e-4f) {
      return;
    }
    const float nx = -dy / len * width * 0.5f;
    const float ny = dx / len * width * 0.5f;
    quad(x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny, c);
  }

  void circle(float cx, float cy, float radius, Color c, int segments = 16)
  {
    for (int i = 0; i < segments; ++i) {
      const float a0 = 6.2831853f * (float)i / (float)segments;
      const float a1 = 6.2831853f * (float)(i + 1) / (float)segments;
      tri(cx,
          cy,
          cx + std::cos(a0) * radius,
          cy + std::sin(a0) * radius,
          cx + std::cos(a1) * radius,
          cy + std::sin(a1) * radius,
          c);
    }
  }

  /** Escala que faz `txt` caber em `max_w` x `max_h`. */
  static float text_scale_to_fit(const char *txt, float max_w, float max_h)
  {
    int len = 0;
    while (txt != nullptr && txt[len] != 0) {
      ++len;
    }
    if (len == 0) {
      return 0.0f;
    }
    const float w = (float)len * 6.0f - 1.0f; /* 5 colunas + 1 de espaço */
    return std::min(max_w / w, max_h / 7.0f);
  }

  /** Largura, em pixels, de um texto 5x7 com o passo informado. */
  static float text_width(const char *txt, float scale, float tracking = 1.0f)
  {
    if (txt == nullptr || txt[0] == '\0') {
      return 0.0f;
    }
    int len = 0;
    while (txt[len] != '\0') {
      ++len;
    }
    return (float)len * 5.0f * scale + (float)(len - 1) * tracking * scale;
  }

  void text(const char *txt, float x, float y, float scale, Color c, float tracking = 1.0f)
  {
    float cx = x;
    for (int i = 0; txt != nullptr && txt[i] != '\0'; ++i) {
      const Glyph g = glyph(txt[i]);
      for (int row = 0; row < 7; ++row) {
        const uint8_t bits = g.rows[row];
        for (int col = 0; col < 5; ++col) {
          if ((bits >> (4 - col)) & 1) {
            rect(cx + (float)col * scale, y + (float)row * scale, scale, scale, c);
          }
        }
      }
      cx += (5.0f + tracking) * scale;
    }
  }

  void text_centered(const char *txt, float cx, float cy, float scale, Color c)
  {
    const float tw = text_width(txt, scale);
    const float th = 7.0f * scale;
    text(txt, cx - tw * 0.5f, cy - th * 0.5f, scale, c);
  }

  void text_right(const char *txt, float right, float y, float scale, Color c)
  {
    text(txt, right - text_width(txt, scale), y, scale, c);
  }

 private:
  void push(float x, float y, Color c)
  {
    verts.push_back(x);
    verts.push_back(y);
    verts.push_back(c.r);
    verts.push_back(c.g);
    verts.push_back(c.b);
    verts.push_back(c.a);
  }

  /** Canto arredondado: `quadrant` 0 = superior direito, 1 = inferior direito. */
  void corner(float cx, float cy, float r, int quadrant, Color c)
  {
    /* 0 = superior direito, 1 = inferior direito, 2 = inferior esquerdo,
     * 3 = superior esquerdo (y cresce para baixo). */
    static const float kStart[4] = {-1.5707963f, 0.0f, 1.5707963f, 3.1415926f};
    const float start = kStart[quadrant & 3];
    const int steps = 4;
    for (int i = 0; i < steps; ++i) {
      const float a0 = start + 1.5707963f * (float)i / (float)steps;
      const float a1 = start + 1.5707963f * (float)(i + 1) / (float)steps;
      tri(cx,
          cy,
          cx + std::cos(a0) * r,
          cy + std::sin(a0) * r,
          cx + std::cos(a1) * r,
          cy + std::sin(a1) * r,
          c);
    }
  }
};

/** \} */

/* -------------------------------------------------------------------- */
/** \name Layout
 * \{ */

struct Button {
  ToolId id;
  const char *label;
  float x, y, w, h;
  bool active;
  bool enabled;
  bool danger;
  bool is_tab;
  /** Só nas abas: índice da página que o botão abre. */
  int page;
};

struct Slider {
  ToolId id;
  float x, y, w, h;
  float value; /* 0..1 */
  bool integer;
  int int_value;
  int int_max;
};

struct HudState {
  ToolId active_tool = TOOL_EXTRUDE;
  bool can_undo = false;
  bool can_redo = false;
  int page = PAGE_MODEL;
  int axis = 2;
  bool wireframe = false;
  bool grid = true;
  int verts = 0;
  int faces = 0;
  int selected = 0;
  int primitive = 0;
  float strength = 0.5f;
  int cuts = 1;
  float yaw = 0.6f;
  float pitch = -0.3f;
  /** 1 quando o build tem o interpretador embutido (mostra o botão PY). */
  bool python = false;
};

struct HudLayout {
  std::vector<Button> buttons;
  std::vector<Slider> sliders;
  /** Área do painel de contexto (0 se não houver painel). */
  float panel_x = 0, panel_y = 0, panel_w = 0, panel_h = 0;
  const char *panel_title = "";
  /** Barra de status no topo. */
  float status_h = 0;
};

/** Uma aba e as ferramentas da sua paleta (grade de 2 linhas x 5 colunas). */
struct PageDef {
  const char *title;
  ToolId tools[10];
};

inline const PageDef &page_def(int page)
{
  static const PageDef kPages[PAGE_COUNT] = {
      {"MODELO",
       {TOOL_SELECT,
        TOOL_EXTRUDE,
        TOOL_INSET,
        TOOL_BEVEL,
        TOOL_MOVE,
        TOOL_SUBDIV,
        TOOL_SMOOTH,
        TOOL_LOOPCUT,
        TOOL_DELETE,
        TOOL_NONE}},
      {"TRANS",
       {TOOL_ROTATE,
        TOOL_SCALE,
        TOOL_MIRROR,
        TOOL_SOLIDIFY,
        TOOL_TRIANGULATE,
        TOOL_WIREFRAME,
        TOOL_SPIN,
        TOOL_FLATTEN,
        TOOL_NONE,
        TOOL_NONE}},
      {"ARQUIVO",
       {TOOL_PRIM,
        TOOL_GRID,
        TOOL_MONKEY,
        TOOL_IMPORT,
        TOOL_EXPORT_OBJ,
        TOOL_EXPORT_STL,
        TOOL_EXPORT_GLB,
        TOOL_EXPORT,
        TOOL_SCRIPT,
        TOOL_NONE}},
      {"VISTA",
       {TOOL_VIEW_WIRE,
        TOOL_VIEW_GRID,
        TOOL_AXIS,
        TOOL_SELECT_ALL,
        TOOL_SELECT_NONE,
        TOOL_UNDO,
        TOOL_REDO,
        TOOL_NONE,
        TOOL_NONE,
        TOOL_NONE}},
  };
  const int safe = ((page % PAGE_COUNT) + PAGE_COUNT) % PAGE_COUNT;
  return kPages[safe];
}

inline const char *tool_label(ToolId id)
{
  /* Tabela indexada pelo enum: mantém todos os rótulos no binário (um switch
   * inline deixaria o otimizador descartar os casos que ele julga impossíveis). */
  static const char *const kTable[TOOL_COUNT] = {
      "", "SEL", "EXT", "INS", "BEV", "MOV",
      "SUB", "SMO", "CUT", "DEL", "ROT", "SCL",
      "MIR", "SOL", "TRI", "NET", "SPN", "FLT",
      "PRM", "GRD", "MON", "IMP", "EXP", "OBJ",
      "STL", "GLB", "WIR", "GRI", "AXS", "ALL",
      "NON", "UND", "RED", "PY",
  };
  static_assert(TOOL_COUNT == 34, "atualize kToolLabels ao mexer no enum");
  const int index = (int)id;
  return (index > 0 && index < TOOL_COUNT) ? kTable[index] : "";
}

/** Nome longo da ferramenta, para o painel de contexto. */
inline const char *tool_title(ToolId id)
{
  /* Mesma tabela, com os nomes longos usados no painel de contexto. */
  static const char *const kTable[TOOL_COUNT] = {
      "", "SELECIONAR", "EXTRUDAR", "INSET", "BEVEL", "MOVER",
      "SUBDIVIDIR", "SUAVIZAR", "LOOP CUT", "APAGAR", "GIRAR", "ESCALAR",
      "ESPELHAR", "ESPESSURA", "TRIANGULAR", "TRELICA", "REVOLUCAO", "ACHATAR",
      "PRIMITIVA", "GRADE", "SUZANNE", "IMPORTAR", "EXPORTAR", "EXPORTAR OBJ",
      "EXPORTAR STL", "EXPORTAR GLB", "WIREFRAME", "GRADE DO CHAO", "EIXO", "SELECIONAR TUDO",
      "LIMPAR SELECAO", "DESFAZER", "REFAZER", "SCRIPT PYTHON",
  };
  static_assert(TOOL_COUNT == 34, "atualize kToolTitles ao mexer no enum");
  const int index = (int)id;
  return (index > 0 && index < TOOL_COUNT) ? kTable[index] : "";
}

inline float tool_strength_range(ToolId tool, float *r_min, float *r_max)
{
  switch (tool) {
    case TOOL_EXTRUDE: *r_min = 0.05f; *r_max = 1.20f; return 0.0f;
    case TOOL_INSET: *r_min = 0.02f; *r_max = 0.60f; return 0.0f;
    case TOOL_BEVEL: *r_min = 0.01f; *r_max = 0.40f; return 0.0f;
    case TOOL_MOVE: *r_min = 0.02f; *r_max = 1.00f; return 0.0f;
    case TOOL_ROTATE: *r_min = 0.05f; *r_max = 3.14f; return 0.0f;
    case TOOL_SCALE: *r_min = 0.20f; *r_max = 3.00f; return 0.0f;
    case TOOL_SOLIDIFY: *r_min = 0.02f; *r_max = 0.50f; return 0.0f;
    case TOOL_WIREFRAME: *r_min = 0.005f; *r_max = 0.10f; return 0.0f;
    case TOOL_SMOOTH: *r_min = 0.05f; *r_max = 1.00f; return 0.0f;
    default: *r_min = 0.0f; *r_max = 1.0f; return 0.0f;
  }
}

/**
 * Monta a tela inteira: barra de status, gizmo, painel de contexto, paleta e
 * abas. Todas as medidas derivam de `min_dim` para o layout funcionar tanto em
 * retrato quanto em paisagem.
 */
inline HudLayout build_layout(int w, int h, const HudState &state)
{
  HudLayout out;
  const float min_dim = (float)(w < h ? w : h);
  const float margin = min_dim * 0.022f;
  const float gap = min_dim * 0.014f;

  /* ---- barra de status (topo) ---- */
  const float status_h = min_dim * 0.072f;
  out.status_h = status_h;

  /* ---- abas (rodapé) ---- */
  const float tab_h = min_dim * 0.075f;
  const float tab_y = (float)h - margin - tab_h;
  const float tab_w = ((float)w - margin * 2.0f - gap * (PAGE_COUNT - 1)) /
                      (float)PAGE_COUNT;

  for (int i = 0; i < PAGE_COUNT; ++i) {
    Button b{};
    b.id = TOOL_NONE;
    b.label = page_def(i).title;
    b.x = margin + (float)i * (tab_w + gap);
    b.y = tab_y;
    b.w = tab_w;
    b.h = tab_h;
    b.active = (i == state.page);
    b.enabled = true;
    b.danger = false;
    b.is_tab = true;
    b.page = i;
    out.buttons.push_back(b);
  }

  /* ---- paleta 2 x 5 acima das abas ---- */
  constexpr int kCols = 5;
  constexpr int kRows = 2;
  const float btn_h = min_dim * 0.082f;
  const float grid_gap = gap * 0.85f;
  const float grid_w = ((float)w - margin * 2.0f - grid_gap * (kCols - 1)) / (float)kCols;
  const float grid_bottom = tab_y - gap;
  const float grid_top = grid_bottom - (float)kRows * btn_h - (float)(kRows - 1) * grid_gap;
  const PageDef &page = page_def(state.page);

  for (int r = 0; r < kRows; ++r) {
    for (int c = 0; c < kCols; ++c) {
      const int index = r * kCols + c;
      const ToolId id = page.tools[index];
      if (id == TOOL_NONE || (id == TOOL_SCRIPT && !state.python)) {
        continue;
      }
      Button b{};
      b.id = id;
      b.label = (id == TOOL_AXIS) ? axis_tags()[state.axis % 3] : tool_label(id);
      b.x = margin + (float)c * (grid_w + grid_gap);
      b.y = grid_top + (float)r * (btn_h + grid_gap);
      b.w = grid_w;
      b.h = btn_h;
      b.active = (id == state.active_tool);
      b.enabled = true;
      b.danger = (id == TOOL_DELETE);
      b.is_tab = false;
      b.page = state.page;

      if (id == TOOL_AXIS) {
        b.active = true;
      }
      else if (id == TOOL_VIEW_WIRE) {
        b.active = state.wireframe;
      }
      else if (id == TOOL_VIEW_GRID) {
        b.active = state.grid;
      }
      else if (id == TOOL_UNDO) {
        b.enabled = state.can_undo;
      }
      else if (id == TOOL_REDO) {
        b.enabled = state.can_redo;
      }
      out.buttons.push_back(b);
    }
  }

  /* ---- painel de contexto (direita) ---- */
  const bool has_strength = tool_has_strength(state.active_tool);
  const bool has_cuts = tool_has_cuts(state.active_tool);
  if (has_strength || has_cuts) {
    const float panel_w = (float)w * 0.44f;
    const float rows = has_strength && has_cuts ? 3.0f : 2.0f;
    const float panel_h = status_h + (min_dim * 0.055f) * rows;
    out.panel_w = panel_w;
    out.panel_h = panel_h;
    out.panel_x = (float)w - margin - panel_w;
    out.panel_y = margin + status_h + gap;
    out.panel_title = tool_title(state.active_tool);

    const float inner = min_dim * 0.03f;
    float sy = out.panel_y + min_dim * 0.052f;
    const float sw = panel_w - inner * 2.0f;
    const float sh = min_dim * 0.028f;

    if (has_strength) {
      Slider s{};
      s.id = state.active_tool;
      s.x = out.panel_x + inner;
      s.y = sy;
      s.w = sw;
      s.h = sh;
      s.value = state.strength;
      s.integer = false;
      s.int_value = 0;
      s.int_max = 0;
      out.sliders.push_back(s);
      sy += sh + min_dim * 0.055f;
    }
    if (has_cuts) {
      Slider s{};
      s.id = state.active_tool;
      s.x = out.panel_x + inner;
      s.y = sy;
      s.w = sw;
      s.h = sh;
      s.value = 0.0f;
      s.integer = true;
      s.int_value = state.cuts;
      s.int_max = kMaxCuts;
      out.sliders.push_back(s);
    }
  }

  return out;
}

/** Índice do botão sob o toque, ou -1. */
inline int hit_test(const std::vector<Button> &buttons, float px, float py)
{
  for (size_t i = 0; i < buttons.size(); ++i) {
    const Button &b = buttons[i];
    if (px >= b.x && px <= b.x + b.w && py >= b.y && py <= b.y + b.h) {
      return (int)i;
    }
  }
  return -1;
}

/** Índice do slider sob o toque, ou -1. */
inline int hit_test_slider(const std::vector<Slider> &sliders, float px, float py)
{
  const float pad = 14.0f;
  for (size_t i = 0; i < sliders.size(); ++i) {
    const Slider &s = sliders[i];
    if (px >= s.x - pad && px <= s.x + s.w + pad && py >= s.y - pad && py <= s.y + s.h + pad) {
      return (int)i;
    }
  }
  return -1;
}

/** Valor 0..1 do slider correspondente a um toque. */
inline float slider_value_at(const Slider &s, float px)
{
  const float w = (s.w > 1.0f) ? s.w : 1.0f;
  return std::clamp((px - s.x) / w, 0.0f, 1.0f);
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Desenho
 * \{ */

inline void draw_status(Canvas &cv,
                        const HudLayout &layout,
                        const HudState &state,
                        int w,
                        float min_dim)
{
  const float margin = min_dim * 0.022f;
  const float h = layout.status_h;
  const float scale = min_dim * 0.0032f;

  cv.round_rect(margin, margin, (float)w - margin * 2.0f, h, h * 0.35f,
                rgba(0.10f, 0.11f, 0.14f, 0.92f));

  char buffer[96];
  std::snprintf(buffer,
                sizeof(buffer),
                "V%d  F%d  S%d",
                state.verts,
                state.faces,
                state.selected);
  cv.text(buffer, margin + h * 0.35f, margin + h * 0.5f - 3.5f * scale, scale,
          rgba(0.86f, 0.89f, 0.94f, 1.0f));

  /* Pílula do eixo, à direita da barra. */
  const char *axis = axis_tags()[state.axis % 3];
  const float pill_w = h * 0.9f;
  const float pill_x = (float)w - margin - pill_w - h * 0.18f;
  cv.round_rect(pill_x, margin + h * 0.18f, pill_w, h * 0.64f, h * 0.3f,
                rgba(0.88f, 0.48f, 0.16f, 0.95f));
  cv.text_centered(axis, pill_x + pill_w * 0.5f,
                   margin + h * 0.5f, scale * 1.05f, rgba(1.0f, 0.98f, 0.94f, 1.0f));
}

/** Gizmo de eixos: projeta X/Y/Z com a mesma órbita da câmera. */
inline void draw_gizmo(Canvas &cv, const HudState &state, float min_dim)
{
  const float radius = min_dim * 0.055f;
  const float cx = min_dim * 0.022f + radius * 1.4f;
  const float cy = min_dim * 0.022f + min_dim * 0.072f + min_dim * 0.05f + radius;

  cv.circle(cx, cy, radius * 1.25f, rgba(0.10f, 0.11f, 0.14f, 0.55f), 20);

  const float cy_a = std::cos(state.yaw);
  const float sy_a = std::sin(state.yaw);
  const float cp = std::cos(state.pitch);
  const float sp = std::sin(state.pitch);

  const float axis_dirs[3][3] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
  const Color axis_colors[3] = {
      rgba(0.92f, 0.35f, 0.35f), rgba(0.42f, 0.86f, 0.44f), rgba(0.40f, 0.62f, 0.98f)};

  for (int a = 0; a < 3; ++a) {
    const float x = axis_dirs[a][0];
    const float y = axis_dirs[a][1];
    const float z = axis_dirs[a][2];
    /* rotação em Y (yaw) seguida de X (pitch), projeção ortográfica. */
    const float x1 = x * cy_a + z * sy_a;
    const float z1 = -x * sy_a + z * cy_a;
    const float y1 = y * cp - z1 * sp;
    const float ex = cx + x1 * radius;
    const float ey = cy - y1 * radius;
    const bool is_active = (a == (state.axis & 3)) || ((state.axis & 3) == 3 && a == 0);
    const Color col = is_active ? axis_colors[a] : rgba(axis_colors[a].r * 0.55f,
                                                       axis_colors[a].g * 0.55f,
                                                       axis_colors[a].b * 0.55f,
                                                       0.85f);
    cv.line(cx, cy, ex, ey, is_active ? radius * 0.12f : radius * 0.08f, col);
    cv.circle(ex, ey, is_active ? radius * 0.15f : radius * 0.11f, col, 12);
  }
}

inline void draw_button(Canvas &cv, const Button &b)
{
  const float radius = b.h * 0.28f;
  Color fill = rgba(0.16f, 0.18f, 0.23f, 0.95f);
  Color border = rgba(0.28f, 0.31f, 0.38f, 0.9f);
  Color text_col = rgba(0.90f, 0.92f, 0.96f, 1.0f);

  if (!b.enabled) {
    fill = rgba(0.12f, 0.13f, 0.16f, 0.75f);
    border = rgba(0.20f, 0.22f, 0.27f, 0.7f);
    text_col = rgba(0.52f, 0.55f, 0.60f, 1.0f);
  }
  else if (b.danger) {
    fill = rgba(0.30f, 0.13f, 0.16f, 0.95f);
    border = rgba(0.62f, 0.26f, 0.28f, 0.9f);
  }
  else if (b.active) {
    fill = rgba(0.90f, 0.50f, 0.16f, 0.98f);
    border = rgba(1.0f, 0.74f, 0.40f, 0.95f);
    text_col = rgba(0.16f, 0.10f, 0.05f, 1.0f);
  }

  /* Sombra sutil embaixo. */
  cv.round_rect(b.x, b.y + b.h * 0.06f, b.w, b.h, radius, rgba(0.0f, 0.0f, 0.0f, 0.25f));
  cv.round_rect(b.x, b.y, b.w, b.h, radius, fill);
  cv.round_rect(b.x, b.y, b.w, b.h * 0.10f, radius * 0.5f, rgba(1.0f, 1.0f, 1.0f, b.active ? 0.18f : 0.06f));

  const float scale = Canvas::text_scale_to_fit(b.label, b.w * 0.78f, b.h * 0.52f);
  cv.text_centered(b.label, b.x + b.w * 0.5f, b.y + b.h * 0.5f, scale, text_col);
}

inline void draw_panel(Canvas &cv,
                       const HudLayout &layout,
                       const HudState &state,
                       float min_dim)
{
  if (layout.panel_w <= 0.0f) {
    return;
  }
  const float radius = min_dim * 0.02f;
  cv.round_rect(layout.panel_x + 2.0f, layout.panel_y + 3.0f, layout.panel_w, layout.panel_h,
                radius, rgba(0.0f, 0.0f, 0.0f, 0.30f));
  cv.round_rect(layout.panel_x, layout.panel_y, layout.panel_w, layout.panel_h, radius,
                rgba(0.12f, 0.13f, 0.17f, 0.95f));

  const float pad = min_dim * 0.03f;
  const float scale = min_dim * 0.0034f;
  cv.text(layout.panel_title, layout.panel_x + pad, layout.panel_y + pad * 0.75f, scale,
          rgba(0.92f, 0.94f, 0.98f, 1.0f));

  char value[32];
  for (const Slider &s : layout.sliders) {
    cv.round_rect(s.x, s.y, s.w, s.h, s.h * 0.5f, rgba(0.06f, 0.07f, 0.09f, 0.9f));
    if (s.integer) {
      const float fill = (float)s.int_value / (float)(s.int_max > 0 ? s.int_max : 1);
      cv.round_rect(s.x, s.y, std::max(s.w * fill, s.h), s.h, s.h * 0.5f,
                    rgba(0.90f, 0.50f, 0.16f, 0.95f));
      const float knob_x = s.x + s.w * fill;
      cv.circle(knob_x, s.y + s.h * 0.5f, s.h * 0.85f, rgba(0.98f, 0.96f, 0.92f, 1.0f), 14);
      std::snprintf(value, sizeof(value), "%d", s.int_value);
    }
    else {
      cv.round_rect(s.x, s.y, std::max(s.w * s.value, s.h), s.h, s.h * 0.5f,
                    rgba(0.90f, 0.50f, 0.16f, 0.95f));
      cv.circle(s.x + s.w * s.value, s.y + s.h * 0.5f, s.h * 0.85f,
                rgba(0.98f, 0.96f, 0.92f, 1.0f), 14);
      float lo = 0.0f, hi = 1.0f;
      tool_strength_range(state.active_tool, &lo, &hi);
      const float real = lo + (hi - lo) * s.value;
      std::snprintf(value, sizeof(value), "%.2f", (double)real);
    }
    cv.text_right(value, s.x + s.w, s.y + s.h + min_dim * 0.006f, scale * 0.85f,
                  rgba(0.72f, 0.76f, 0.84f, 1.0f));
  }
}

/** Desenha HUD completo no canvas (sem barra de notificação). */
inline void draw_hud(Canvas &cv, int w, int h, const HudLayout &layout, const HudState &state)
{
  const float min_dim = (float)(w < h ? w : h);
  (void)min_dim;
  cv.clear();
  draw_status(cv, layout, state, w, min_dim);
  draw_gizmo(cv, state, min_dim);
  draw_panel(cv, layout, state, min_dim);
  for (const Button &b : layout.buttons) {
    draw_button(cv, b);
  }
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Renderizador OpenGL
 * \{ */

#ifndef BDROID_HUD_NO_GL

class HudRenderer {
 public:
  void init()
  {
    static const char *kVs = R"(#version 300 es
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aCol;
uniform vec2 uScreen;
out vec4 vCol;
void main() {
  vec2 ndc = vec2(aPos.x / uScreen.x * 2.0 - 1.0, 1.0 - aPos.y / uScreen.y * 2.0);
  vCol = aCol;
  gl_Position = vec4(ndc, 0.0, 1.0);
}
)";
    static const char *kFs = R"(#version 300 es
precision mediump float;
in vec4 vCol;
out vec4 fragColor;
void main() {
  fragColor = vCol;
}
)";
    GLuint vs = compile(GL_VERTEX_SHADER, kVs);
    GLuint fs = compile(GL_FRAGMENT_SHADER, kFs);
    prog_ = glCreateProgram();
    glAttachShader(prog_, vs);
    glAttachShader(prog_, fs);
    glLinkProgram(prog_);
    glDeleteShader(vs);
    glDeleteShader(fs);
    uScreen_ = glGetUniformLocation(prog_, "uScreen");

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void *)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void *)(2 * sizeof(float)));
    glBindVertexArray(0);
  }

  void shutdown()
  {
    if (vbo_) glDeleteBuffers(1, &vbo_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    if (prog_) glDeleteProgram(prog_);
    vbo_ = vao_ = prog_ = 0;
  }

  /** Desenha o HUD descrito por `layout`/`state` mais a notificação opcional. */
  void draw(int w, int h, const HudLayout &layout, const HudState &state, const char *notice)
  {
    draw_hud(canvas_, w, h, layout, state);
    if (notice != nullptr && notice[0] != '\0') {
      draw_notice(canvas_, w, h, layout, notice);
    }
    if (canvas_.verts.empty()) {
      return;
    }

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glUseProgram(prog_);
    glUniform2f(uScreen_, (float)w, (float)h);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER,
                 (GLsizeiptr)(canvas_.verts.size() * sizeof(float)),
                 canvas_.verts.data(),
                 GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(canvas_.verts.size() / 6));
    glBindVertexArray(0);

    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
  }

  const Canvas &canvas() const
  {
    return canvas_;
  }

 private:
  GLuint prog_ = 0;
  GLuint vao_ = 0;
  GLuint vbo_ = 0;
  GLint uScreen_ = -1;
  Canvas canvas_;

  static GLuint compile(GLenum type, const char *src)
  {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    return s;
  }

  static void draw_notice(Canvas &cv, int w, int h, const HudLayout &layout, const char *notice)
  {
    const float min_dim = (float)(w < h ? w : h);
    const float scale = min_dim * 0.0042f;
    const float tw = Canvas::text_width(notice, scale);
    const float bw = tw + min_dim * 0.07f;
    const float bh = min_dim * 0.075f;
    const float bx = ((float)w - bw) * 0.5f;
    const float by = layout.status_h + min_dim * 0.11f;
    cv.round_rect(bx + 2.0f, by + 3.0f, bw, bh, bh * 0.4f, rgba(0.0f, 0.0f, 0.0f, 0.35f));
    cv.round_rect(bx, by, bw, bh, bh * 0.4f, rgba(0.90f, 0.50f, 0.16f, 0.96f));
    cv.text_centered(notice, bx + bw * 0.5f, by + bh * 0.5f, scale,
                     rgba(0.16f, 0.10f, 0.05f, 1.0f));
  }
};

#endif /* BDROID_HUD_NO_GL */

}  // namespace bdroid_hud
