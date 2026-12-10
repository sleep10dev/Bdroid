/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once

#include <GLES3/gl3.h>

#include <cstdint>
#include <vector>

namespace bdroid_hud {

enum ToolId {
  TOOL_SELECT = 0,
  TOOL_EXTRUDE,
  TOOL_INSET,
  TOOL_BEVEL,
  TOOL_MOVE,
  TOOL_SUBDIV,
  TOOL_SMOOTH,
  TOOL_DELETE,
  TOOL_UNDO,
  TOOL_REDO,
  TOOL_PRIM,
  TOOL_EXPORT,
  /* segunda página: transformações e ferramentas de malha */
  TOOL_GRID,
  TOOL_MONKEY,
  TOOL_ROTATE,
  TOOL_SCALE,
  TOOL_MIRROR,
  TOOL_SOLIDIFY,
  TOOL_TRIANGULATE,
  TOOL_WIREFRAME,
  /* terceira página */
  TOOL_SPIN,
  TOOL_FLATTEN,
  TOOL_IMPORT,
  TOOL_LOOPCUT,
  TOOL_EXPORT_OBJ,
  TOOL_EXPORT_STL,
  TOOL_EXPORT_GLB,
  /* quarta página: opções de visualização e seleção */
  TOOL_VIEW_WIRE,
  TOOL_VIEW_GRID,
  TOOL_AXIS,
  TOOL_SELECT_ALL,
  TOOL_SELECT_NONE,
  /* utilidade */
  TOOL_PAGE,
  TOOL_COUNT
};

struct Button {
  ToolId id;
  const char *label;
  float x, y, w, h; /* em pixels (origem no topo-esquerdo) */
  bool active;
  bool enabled;
  bool accent_danger;
};

/* Fonte 3x5 em 15 bits (row-major, bit 14 = topo-esquerdo). */
inline uint16_t glyph_bits(char ch) {
  switch (ch) {
    case 'A': return 0b010101111101101;
    case 'B': return 0b110101110101110;
    case 'C': return 0b011100100100011;
    case 'D': return 0b110101101101110;
    case 'E': return 0b111100110100111;
    case 'F': return 0b111100110100100;
    case 'G': return 0b011100101101011;
    case 'H': return 0b101101111101101;
    case 'I': return 0b111010010010111;
    case 'J': return 0b001001001101010;
    case 'L': return 0b100100100100111;
    case 'M': return 0b101111101101101;
    case 'N': return 0b101111111101101;
    case 'O': return 0b010101101101010;
    case 'P': return 0b110101110100100;
    case 'R': return 0b110101110101101;
    case 'S': return 0b011100010001110;
    case 'T': return 0b111010010010010;
    case 'U': return 0b101101101101111;
    case 'V': return 0b101101101101010;
    case 'W': return 0b101101111111101;
    case 'X': return 0b101101010101101;
    case 'Y': return 0b101101010010010;
    case 'Z': return 0b111001010100111;
    case '0': return 0b111101101101111;
    case '1': return 0b010110010010111;
    case '2': return 0b111001111100111;
    case '3': return 0b111001111001111;
    case '4': return 0b101101111001001;
    case '5': return 0b111100111001111;
    case '6': return 0b111100111101111;
    case '7': return 0b111001001001001;
    case '8': return 0b111101111101111;
    case '9': return 0b111101111001111;
    case '<': return 0b001010100010001;
    case '>': return 0b100010001010100;
    case '+': return 0b000010111010000;
    case '-': return 0b000000111000000;
    case ':': return 0b000010000010000;
    default:  return 0;
  }
}

class HudRenderer {
 public:
  void init() {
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

  void shutdown() {
    if (vbo_) glDeleteBuffers(1, &vbo_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    if (prog_) glDeleteProgram(prog_);
    vbo_ = vao_ = prog_ = 0;
  }

  void draw(int w, int h, const std::vector<Button> &buttons, const char *status_text) {
    verts_.clear();

    for (const Button &b : buttons) {
      float r = 0.14f, g = 0.16f, bl = 0.20f, a = 0.88f;
      if (!b.enabled) {
        r = 0.10f; g = 0.11f; bl = 0.14f; a = 0.55f;
      } else if (b.active) {
        r = 0.88f; g = 0.48f; bl = 0.16f; a = 0.96f;
      } else if (b.accent_danger) {
        r = 0.36f; g = 0.14f; bl = 0.16f; a = 0.88f;
      }

      /* Borda clara sutil */
      push_rect(b.x - 1.5f, b.y - 1.5f, b.w + 3.0f, b.h + 3.0f,
                b.active ? 1.0f : 0.32f, b.active ? 0.80f : 0.36f, b.active ? 0.32f : 0.44f, 0.9f);
      push_rect(b.x, b.y, b.w, b.h, r, g, bl, a);

      const float px = (b.h >= 64.0f) ? 4.5f : 3.5f;
      const float tr = b.enabled ? 0.96f : 0.45f;
      const float tg = b.enabled ? 0.97f : 0.48f;
      const float tb = b.enabled ? 0.99f : 0.52f;
      push_text_centered(b.label, b.x + b.w * 0.5f, b.y + b.h * 0.5f, px, tr, tg, tb, 1.0f);
    }

    if (status_text && status_text[0] != '\0') {
      const float pad = 16.0f;
      push_text(status_text, pad, pad + 6.0f, 3.5f, 0.88f, 0.91f, 0.96f, 0.92f);
    }

    if (verts_.empty()) return;

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glUseProgram(prog_);
    glUniform2f(uScreen_, (float)w, (float)h);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(verts_.size() * sizeof(float)), verts_.data(), GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(verts_.size() / 6));
    glBindVertexArray(0);

    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
  }

 private:
  GLuint prog_ = 0;
  GLuint vao_ = 0;
  GLuint vbo_ = 0;
  GLint uScreen_ = -1;
  std::vector<float> verts_;

  static GLuint compile(GLenum type, const char *src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    return s;
  }

  void push_rect(float x, float y, float w, float h, float r, float g, float b, float a) {
    const float x2 = x + w, y2 = y + h;
    const float quad[6][2] = {
        {x, y}, {x2, y}, {x2, y2},
        {x, y}, {x2, y2}, {x, y2},
    };
    for (int i = 0; i < 6; ++i) {
      verts_.push_back(quad[i][0]);
      verts_.push_back(quad[i][1]);
      verts_.push_back(r);
      verts_.push_back(g);
      verts_.push_back(b);
      verts_.push_back(a);
    }
  }

  void push_text(const char *txt, float x, float y, float px, float r, float g, float b, float a) {
    float cx = x;
    for (int i = 0; txt[i] != '\0'; ++i) {
      const uint16_t bits = glyph_bits(txt[i]);
      if (bits != 0) {
        for (int row = 0; row < 5; ++row) {
          for (int col = 0; col < 3; ++col) {
            const int bit = 14 - (row * 3 + col);
            if ((bits >> bit) & 1) {
              push_rect(cx + col * px, y + row * px, px, px, r, g, b, a);
            }
          }
        }
      }
      cx += 4.0f * px;
    }
  }

  void push_text_centered(const char *txt, float cx, float cy, float px, float r, float g, float b, float a) {
    int len = 0;
    while (txt[len] != '\0') ++len;
    if (len == 0) return;
    const float tw = (len * 4.0f - 1.0f) * px;
    const float th = 5.0f * px;
    push_text(txt, cx - tw * 0.5f, cy - th * 0.5f, px, r, g, b, a);
  }
};

/* Ferramentas por página da barra inferior. A grade de botões é sempre de 8
 * colunas, para o tamanho dos botões não mudar ao trocar de página. */
constexpr int kBottomSlots = 8;
constexpr int kHudPages = 4;

inline const char *page_label(int page) {
  static const char *kLabels[kHudPages] = {"P1", "P2", "P3", "P4"};
  return kLabels[((page % kHudPages) + kHudPages) % kHudPages];
}

/** Opções persistentes da sessão que os botões precisam refletir. */
struct HudState {
  ToolId active_tool;
  bool can_undo;
  bool can_redo;
  int page;
  /** 0 = X, 1 = Y, 2 = Z: eixo das transformações e do espelho. */
  int axis;
  bool wireframe;
  bool grid;
};

inline std::vector<Button> build_layout(int w, int h, const HudState &state) {
  std::vector<Button> out;
  const float min_dim = (float)(w < h ? w : h);
  const float margin = min_dim * 0.018f;
  const float gap = min_dim * 0.012f;

  /* Página 0: ferramentas de modelagem do M4. */
  static const ToolId kPage0[kBottomSlots] = {
      TOOL_SELECT, TOOL_EXTRUDE, TOOL_INSET, TOOL_BEVEL,
      TOOL_MOVE,   TOOL_SUBDIV,  TOOL_SMOOTH, TOOL_DELETE,
  };
  static const char *kPage0Labels[kBottomSlots] = {
      "SEL", "EXT", "INS", "BEV", "MOV", "SUB", "SMO", "DEL"};

  /* Página 1: transformações por pivô e ferramentas de malha. */
  static const ToolId kPage1[kBottomSlots] = {
      TOOL_GRID,   TOOL_MONKEY, TOOL_ROTATE, TOOL_SCALE,
      TOOL_MIRROR, TOOL_SOLIDIFY, TOOL_TRIANGULATE, TOOL_WIREFRAME,
  };
  static const char *kPage1Labels[kBottomSlots] = {
      "GRD", "MON", "ROT", "SCL", "MIR", "SOL", "TRI", "NET"};

  /* Página 2: revolução, achatamento, importação, loop cut e exportações
   * individuais (uma por formato, em vez do EXP que grava os três). */
  static const ToolId kPage2[kBottomSlots] = {
      TOOL_SPIN, TOOL_FLATTEN, TOOL_IMPORT, TOOL_LOOPCUT,
      TOOL_EXPORT_OBJ, TOOL_EXPORT_STL, TOOL_EXPORT_GLB, TOOL_VIEW_WIRE,
  };
  static const char *kPage2Labels[kBottomSlots] = {
      "SPN", "FLT", "IMP", "CUT", "OBJ", "STL", "GLB", "WIR"};

  /* Página 3: opções de visualização e seleção. */
  static const ToolId kPage3[kBottomSlots] = {
      TOOL_VIEW_GRID, TOOL_AXIS, TOOL_SELECT_ALL, TOOL_SELECT_NONE,
      TOOL_COUNT,     TOOL_COUNT, TOOL_COUNT,     TOOL_COUNT,
  };
  static const char *kPage3Labels[kBottomSlots] = {
      "GRI", "AXS", "ALL", "NON", "", "", "", ""};

  const int safe_page = ((state.page % kHudPages) + kHudPages) % kHudPages;
  const ToolId *ids = kPage0;
  const char **labels = kPage0Labels;
  if (safe_page == 1) {
    ids = kPage1;
    labels = kPage1Labels;
  }
  else if (safe_page == 2) {
    ids = kPage2;
    labels = kPage2Labels;
  }
  else if (safe_page == 3) {
    ids = kPage3;
    labels = kPage3Labels;
  }

  /* O botão AXS mostra o eixo atual, que é o que ROT/SCL/MIR/SPN usam. */
  static const char *kAxisTag[3] = {"X", "Y", "Z"};

  const float usable_w = (float)w - margin * 2.0f;
  const float bw = (usable_w - gap * (kBottomSlots - 1)) / kBottomSlots;
  const float bh = min_dim * 0.095f;
  const float by = (float)h - margin - bh;

  for (int i = 0; i < kBottomSlots; ++i) {
    if (ids[i] == TOOL_COUNT) {
      continue;
    }
    Button b{};
    b.id = ids[i];
    b.label = labels[i];
    b.x = margin + i * (bw + gap);
    b.y = by;
    b.w = bw;
    b.h = bh;
    b.active = (ids[i] == state.active_tool);
    b.enabled = true;
    b.accent_danger = (ids[i] == TOOL_DELETE);

    if (ids[i] == TOOL_AXIS) {
      b.label = kAxisTag[(state.axis >= 0 && state.axis < 3) ? state.axis : 0];
      b.active = true;
    }
    else if (ids[i] == TOOL_VIEW_WIRE) {
      b.active = state.wireframe;
    }
    else if (ids[i] == TOOL_VIEW_GRID) {
      b.active = state.grid;
    }
    out.push_back(b);
  }

  /* 5 utilidades no topo direito: UND, RED, PRM, EXP, PAG */
  const float uw = min_dim * 0.12f;
  const float uh = min_dim * 0.075f;
  const float uy = margin;
  const ToolId top_ids[5] = {TOOL_UNDO, TOOL_REDO, TOOL_PRIM, TOOL_EXPORT, TOOL_PAGE};
  const char *top_labels[5] = {"UND", "RED", "PRM", "EXP", page_label(safe_page)};
  const bool top_enabled[5] = {state.can_undo, state.can_redo, true, true, true};

  for (int i = 0; i < 5; ++i) {
    Button b{};
    b.id = top_ids[i];
    b.label = top_labels[i];
    b.x = (float)w - margin - (5 - i) * uw - (4 - i) * gap;
    b.y = uy;
    b.w = uw;
    b.h = uh;
    b.active = false;
    b.enabled = top_enabled[i];
    b.accent_danger = false;
    out.push_back(b);
  }

  return out;
}

inline int hit_test(const std::vector<Button> &buttons, float px, float py) {
  for (size_t i = 0; i < buttons.size(); ++i) {
    const Button &b = buttons[i];
    if (px >= b.x && px <= b.x + b.w && py >= b.y && py <= b.y + b.h) {
      return (int)i;
    }
  }
  return -1;
}

}  // namespace bdroid_hud
