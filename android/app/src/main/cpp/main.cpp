// Bdroid — M2: viewport 3D (GLES 3) desenhando a malha do BMesh do Blender.
//
// A geometria não é mais hardcoded: vem de `bdroid_api.hh` (operadores do
// bmesh). A primeira ferramenta tátil está aqui:
//   - tocar numa face a seleciona (destaque laranja);
//   - arrastar na vertical a partir dela extruda a face (a altura segue o
//     dedo, para cima = para fora);
//   - toque curto no vazio troca a primitiva;
//   - arrastar no vazio orbita a câmera.
//
// Compilado como libmain.so e carregado pela SDLActivity. SDL_main.h renomeia
// main() para SDL_main, que é o símbolo procurado pelo lado Java do SDL.

#include <SDL.h>
#include <GLES3/gl3.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "bdroid_api.hh"
#include "bdroid_python.hh"
#include "touch_hud.hh"

// M1: exposta em smoke.cpp (usa o blenlib do Blender).
extern "C" void bdroid_blenlib_smoke();

// ------------------------------- Mat4 ---------------------------------
struct Mat4 {
  float m[16];
};

static Mat4 mat4_identity() {
  Mat4 r{};
  r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
  return r;
}

static Mat4 mat4_mul(const Mat4 &a, const Mat4 &b) {
  Mat4 r{};
  for (int c = 0; c < 4; ++c) {
    for (int row = 0; row < 4; ++row) {
      float s = 0.0f;
      for (int k = 0; k < 4; ++k) {
        s += a.m[k * 4 + row] * b.m[c * 4 + k];
      }
      r.m[c * 4 + row] = s;
    }
  }
  return r;
}

static Mat4 mat4_perspective(float fovy, float aspect, float zn, float zf) {
  const float f = 1.0f / std::tan(fovy * 0.5f);
  Mat4 r{};
  r.m[0] = f / aspect;
  r.m[5] = f;
  r.m[10] = (zf + zn) / (zn - zf);
  r.m[11] = -1.0f;
  r.m[14] = (2.0f * zf * zn) / (zn - zf);
  return r;
}

static Mat4 mat4_rot_x(float a) {
  const float c = std::cos(a), s = std::sin(a);
  Mat4 r = mat4_identity();
  r.m[5] = c;
  r.m[6] = s;
  r.m[9] = -s;
  r.m[10] = c;
  return r;
}

static Mat4 mat4_rot_y(float a) {
  const float c = std::cos(a), s = std::sin(a);
  Mat4 r = mat4_identity();
  r.m[0] = c;
  r.m[2] = -s;
  r.m[8] = s;
  r.m[10] = c;
  return r;
}

static Mat4 mat4_translate(float x, float y, float z) {
  Mat4 r = mat4_identity();
  r.m[12] = x;
  r.m[13] = y;
  r.m[14] = z;
  return r;
}

/* Matriz 3x3 (coluna-major) para normais, a partir da rotação do modelo. */
static void mat3_from_mat4(const Mat4 &m, float out[9]) {
  for (int c = 0; c < 3; ++c) {
    for (int row = 0; row < 3; ++row) {
      out[c * 3 + row] = m.m[c * 4 + row];
    }
  }
}

/* Inversa geral 4x4 (column-major), usada para desprojetar o toque. */
static bool mat4_invert(const Mat4 &in, Mat4 &out) {
  const float *m = in.m;
  float inv[16];

  inv[0] = m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] +
           m[9] * m[7] * m[14] + m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
  inv[4] = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] -
           m[8] * m[7] * m[14] - m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
  inv[8] = m[4] * m[9] * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] +
           m[8] * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
  inv[12] = -m[4] * m[9] * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] -
            m[8] * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
  inv[1] = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] -
           m[9] * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
  inv[5] = m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] +
           m[8] * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
  inv[9] = -m[0] * m[9] * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] -
           m[8] * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
  inv[13] = m[0] * m[9] * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] +
            m[8] * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
  inv[2] = m[1] * m[6] * m[15] - m[1] * m[7] * m[14] - m[5] * m[2] * m[15] +
           m[5] * m[3] * m[14] + m[13] * m[2] * m[7] - m[13] * m[3] * m[6];
  inv[6] = -m[0] * m[6] * m[15] + m[0] * m[7] * m[14] + m[4] * m[2] * m[15] -
           m[4] * m[3] * m[14] - m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
  inv[10] = m[0] * m[5] * m[15] - m[0] * m[7] * m[13] - m[4] * m[1] * m[15] +
            m[4] * m[3] * m[13] + m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
  inv[14] = -m[0] * m[5] * m[14] + m[0] * m[6] * m[13] + m[4] * m[1] * m[14] -
            m[4] * m[2] * m[13] - m[12] * m[1] * m[6] + m[12] * m[2] * m[5];
  inv[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] -
           m[5] * m[3] * m[10] - m[9] * m[2] * m[7] + m[9] * m[3] * m[6];
  inv[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] +
           m[4] * m[3] * m[10] + m[8] * m[2] * m[7] - m[8] * m[3] * m[6];
  inv[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] -
            m[4] * m[3] * m[9] - m[8] * m[1] * m[7] + m[8] * m[3] * m[5];
  inv[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] +
            m[4] * m[2] * m[9] + m[8] * m[1] * m[6] - m[8] * m[2] * m[5];

  const float det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
  if (std::fabs(det) < 1e-8f) {
    return false;
  }
  const float d = 1.0f / det;
  for (int i = 0; i < 16; ++i) {
    out.m[i] = inv[i] * d;
  }
  return true;
}

/* Transforma (x,y,z,w) pela matriz e divide por w (ponto projetivo). */
static bool project_point(const Mat4 &m, const float in[4], float out[3]) {
  float r[4];
  for (int row = 0; row < 4; ++row) {
    r[row] = m.m[0 * 4 + row] * in[0] + m.m[1 * 4 + row] * in[1] +
             m.m[2 * 4 + row] * in[2] + m.m[3 * 4 + row] * in[3];
  }
  if (std::fabs(r[3]) < 1e-8f) {
    return false;
  }
  out[0] = r[0] / r[3];
  out[1] = r[1] / r[3];
  out[2] = r[2] / r[3];
  return true;
}

/* Câmera do app: mesma matriz usada para desenhar, para o toque bater no
 * lugar certo. */
static void build_camera(
    int w, int h, float yaw, float pitch, float cam_dist, Mat4 &r_model, Mat4 &r_mvp) {
  r_model = mat4_mul(mat4_rot_x(pitch), mat4_rot_y(yaw));
  const Mat4 view = mat4_translate(0.0f, 0.0f, -cam_dist);
  const Mat4 proj =
      mat4_perspective(1.0472f /* 60° */, (float)w / (float)h, 0.1f, 100.0f);
  r_mvp = mat4_mul(mat4_mul(proj, view), r_model);
}

/**
 * Converte um toque (x,y em 0..1, y para baixo) num raio no espaço local da
 * malha e devolve a face atingida (-1 se nenhuma).
 */
static int pick_face_at(BdroidMesh *mesh,
                        float x,
                        float y,
                        int w,
                        int h,
                        float yaw,
                        float pitch,
                        float cam_dist,
                        float r_hit[3],
                        float r_normal[3]) {
  if (w <= 0 || h <= 0) {
    return -1;
  }

  Mat4 model, mvp;
  build_camera(w, h, yaw, pitch, cam_dist, model, mvp);
  Mat4 inv_mvp, inv_model;
  if (!mat4_invert(mvp, inv_mvp) || !mat4_invert(model, inv_model)) {
    return -1;
  }

  const float ndc_x = x * 2.0f - 1.0f;
  const float ndc_y = 1.0f - y * 2.0f;
  const float near_ndc[4] = {ndc_x, ndc_y, -1.0f, 1.0f};
  const float far_ndc[4] = {ndc_x, ndc_y, 1.0f, 1.0f};

  float near_world[3], far_world[3];
  if (!project_point(inv_mvp, near_ndc, near_world) ||
      !project_point(inv_mvp, far_ndc, far_world)) {
    return -1;
  }

  const float near_local_4[4] = {near_world[0], near_world[1], near_world[2], 1.0f};
  const float far_local_4[4] = {far_world[0], far_world[1], far_world[2], 1.0f};
  float origin[3], end[3];
  if (!project_point(inv_model, near_local_4, origin) ||
      !project_point(inv_model, far_local_4, end)) {
    return -1;
  }

  float dir[3] = {end[0] - origin[0], end[1] - origin[1], end[2] - origin[2]};
  const float len = std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
  if (len < 1e-8f) {
    return -1;
  }
  dir[0] /= len;
  dir[1] /= len;
  dir[2] /= len;

  return bdroid_mesh_pick_face(mesh, origin, dir, r_hit, r_normal);
}

// ------------------------------ Shaders -------------------------------
static const char *kVertexShader = R"(#version 300 es
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
uniform mat4 uMVP;
uniform mat3 uNormalMat;
out vec3 vNormal;
void main() {
  vNormal = uNormalMat * aNormal;
  gl_Position = uMVP * vec4(aPos, 1.0);
}
)";

static const char *kFragmentShader = R"(#version 300 es
precision mediump float;
in vec3 vNormal;
uniform vec3 uLightDir;
uniform vec3 uBaseColor;
out vec4 fragColor;
void main() {
  float d = max(dot(normalize(vNormal), normalize(uLightDir)), 0.0);
  fragColor = vec4(uBaseColor * (0.22 + 0.78 * d), 1.0);
}
)";

/* Programa das linhas (grade do chão e wireframe): cor chapada por uniform. */
static const char *kLineVertexShader = R"(#version 300 es
layout(location = 0) in vec3 aPos;
uniform mat4 uMVP;
void main() {
  gl_Position = uMVP * vec4(aPos, 1.0);
}
)";

static const char *kLineFragmentShader = R"(#version 300 es
precision mediump float;
uniform vec4 uColor;
out vec4 fragColor;
void main() {
  fragColor = uColor;
}
)";

static GLuint compile_shader(GLenum type, const char *src) {
  GLuint s = glCreateShader(type);
  glShaderSource(s, 1, &src, nullptr);
  glCompileShader(s);
  GLint ok = 0;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char log[1024];
    glGetShaderInfoLog(s, sizeof(log), nullptr, log);
    SDL_Log("Bdroid: erro no shader: %s", log);
  }
  return s;
}

// ------------------------------- Malha --------------------------------
// A malha do app vive em BMesh; aqui só convertemos para triângulos
// (posição + normal) para o VBO. Os buffers crescem sob demanda, então uma
// malha grande (Suzanne subdividida) não some mais por estourar um limite fixo.
static std::vector<float> g_triangles;
static std::vector<float> g_sel_triangles;
static std::vector<float> g_wire_lines;
static std::vector<float> g_grid_lines;

enum Primitive {
  PRIM_CUBE,
  PRIM_ICOSPHERE,
  PRIM_UVSPHERE,
  PRIM_CONE,
  PRIM_CIRCLE,
  PRIM_GRID,
  PRIM_MONKEY,
  PRIM_COUNT
};

static const char *kPrimitiveNames[PRIM_COUNT] = {"CUBO", "ICO", "UV", "CONE", "CIRC", "GRID", "MONO"};

static void build_primitive(BdroidMesh *mesh, int which) {
  bdroid_mesh_clear(mesh);
  switch (which) {
    case PRIM_CUBE:
      bdroid_mesh_primitive_cube(mesh, 2.0f);
      break;
    case PRIM_ICOSPHERE:
      bdroid_mesh_primitive_icosphere(mesh, 2, 1.2f);
      break;
    case PRIM_UVSPHERE:
      bdroid_mesh_primitive_uvsphere(mesh, 24, 12, 1.2f);
      break;
    case PRIM_CONE:
      bdroid_mesh_primitive_cone(mesh, 24, 1.2f, 0.0f, 2.0f);
      break;
    case PRIM_CIRCLE:
      bdroid_mesh_primitive_circle(mesh, 24, 1.2f, 1);
      break;
    case PRIM_GRID:
      bdroid_mesh_primitive_grid(mesh, 4, 4, 2.0f);
      break;
    case PRIM_MONKEY:
      bdroid_mesh_primitive_monkey(mesh, 2.0f);
      break;
    default:
      break;
  }

  int verts = 0, edges = 0, faces = 0;
  bdroid_mesh_counts(mesh, &verts, &edges, &faces);
  const int tris = bdroid_mesh_triangle_count(mesh);
  SDL_Log("Bdroid: primitiva=%s v=%d e=%d f=%d tris=%d",
          kPrimitiveNames[which], verts, edges, faces, tris);
}

// -------------------------------- App ---------------------------------
int main(int, char **) {
  if (SDL_Init(SDL_INIT_VIDEO) != 0) {
    SDL_Log("Bdroid: SDL_Init falhou: %s", SDL_GetError());
    return 1;
  }

  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

  SDL_Window *window = SDL_CreateWindow(
      "Bdroid", 0, 0, 1280, 720,
      SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
  if (!window) {
    SDL_Log("Bdroid: SDL_CreateWindow falhou: %s", SDL_GetError());
    return 1;
  }

  SDL_GLContext gl = SDL_GL_CreateContext(window);
  if (!gl) {
    SDL_Log("Bdroid: SDL_GL_CreateContext falhou: %s", SDL_GetError());
    return 1;
  }
  SDL_GL_SetSwapInterval(1);

  // M1: exercita o blenlib compilado para Android (resultado no logcat).
  bdroid_blenlib_smoke();

  // M2: malha real em BMesh.
  BdroidMesh *mesh = bdroid_mesh_new();
  int current_primitive = PRIM_CUBE;
  build_primitive(mesh, current_primitive);

  // Programa
  GLuint vs = compile_shader(GL_VERTEX_SHADER, kVertexShader);
  GLuint fs = compile_shader(GL_FRAGMENT_SHADER, kFragmentShader);
  GLuint prog = glCreateProgram();
  glAttachShader(prog, vs);
  glAttachShader(prog, fs);
  glLinkProgram(prog);
  GLint linked = 0;
  glGetProgramiv(prog, GL_LINK_STATUS, &linked);
  if (!linked) {
    char log[1024];
    glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
    SDL_Log("Bdroid: erro ao linkar programa: %s", log);
  }
  const GLint uMVP = glGetUniformLocation(prog, "uMVP");
  const GLint uNormalMat = glGetUniformLocation(prog, "uNormalMat");
  const GLint uLightDir = glGetUniformLocation(prog, "uLightDir");
  const GLint uBaseColor = glGetUniformLocation(prog, "uBaseColor");

  /* Programa das linhas (grade e wireframe). */
  GLuint line_prog = glCreateProgram();
  {
    GLuint lvs = compile_shader(GL_VERTEX_SHADER, kLineVertexShader);
    GLuint lfs = compile_shader(GL_FRAGMENT_SHADER, kLineFragmentShader);
    glAttachShader(line_prog, lvs);
    glAttachShader(line_prog, lfs);
    glLinkProgram(line_prog);
    glDeleteShader(lvs);
    glDeleteShader(lfs);
  }
  const GLint uLineMVP = glGetUniformLocation(line_prog, "uMVP");
  const GLint uLineColor = glGetUniformLocation(line_prog, "uColor");

  GLuint vao = 0, vbo = 0;
  glGenVertexArrays(1, &vao);
  glGenBuffers(1, &vbo);
  glBindVertexArray(vao);
  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void *)0);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(
      1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void *)(3 * sizeof(float)));
  glBindVertexArray(0);

  /* VBO separado para a face selecionada (destaque laranja). */
  GLuint sel_vao = 0, sel_vbo = 0;
  glGenVertexArrays(1, &sel_vao);
  glGenBuffers(1, &sel_vbo);
  glBindVertexArray(sel_vao);
  glBindBuffer(GL_ARRAY_BUFFER, sel_vbo);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void *)0);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(
      1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void *)(3 * sizeof(float)));
  glBindVertexArray(0);

  /* Wireframe: as arestas do bmesh viram pares de pontos para GL_LINES. */
  GLuint wire_vao = 0, wire_vbo = 0;
  glGenVertexArrays(1, &wire_vao);
  glGenBuffers(1, &wire_vbo);
  glBindVertexArray(wire_vao);
  glBindBuffer(GL_ARRAY_BUFFER, wire_vbo);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void *)0);
  glBindVertexArray(0);

  int wire_line_count = 0;
  auto upload_wireframe = [&]() {
    int edges = 0;
    bdroid_mesh_counts(mesh, nullptr, &edges, nullptr);
    g_wire_lines.resize((size_t)(edges > 0 ? edges : 0) * 6);
    wire_line_count = bdroid_mesh_edges(mesh, g_wire_lines.data(), edges);
    if (wire_line_count < 0) {
      wire_line_count = 0;
    }
    glBindBuffer(GL_ARRAY_BUFFER, wire_vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 (GLsizeiptr)g_wire_lines.size() * sizeof(float),
                 g_wire_lines.data(),
                 GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
  };

  int vert_count = 0;
  auto upload_mesh = [&]() {
    const int needed = bdroid_mesh_triangle_count(mesh);
    g_triangles.resize((size_t)(needed > 0 ? needed : 0) * 3 * 6);
    vert_count = bdroid_mesh_triangles(mesh, g_triangles.data(), needed);
    if (vert_count < 0) {
      SDL_Log("Bdroid: tesselação da malha falhou (%d triangulos)", needed);
      vert_count = 0;
    }
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 (GLsizeiptr)g_triangles.size() * sizeof(float),
                 g_triangles.data(),
                 GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    upload_wireframe();
  };
  upload_mesh();

  /* Destaque da seleção (suporta múltiplas faces selecionadas). */
  int sel_vert_count = 0;
  auto upload_selection = [&]() {
    const int needed = bdroid_mesh_triangle_count(mesh);
    g_sel_triangles.resize((size_t)(needed > 0 ? needed : 0) * 3 * 6);
    const int tris = bdroid_mesh_selected_triangles(mesh, g_sel_triangles.data(), needed);
    sel_vert_count = (tris > 0) ? tris : 0;
    glBindBuffer(GL_ARRAY_BUFFER, sel_vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 (GLsizeiptr)g_sel_triangles.size() * sizeof(float),
                 g_sel_triangles.data(),
                 GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
  };

  /* Grade do chão: gerada uma vez, no espaço do modelo (plano XY). */
  GLuint grid_vao = 0, grid_vbo = 0;
  glGenVertexArrays(1, &grid_vao);
  glGenBuffers(1, &grid_vbo);
  int grid_line_count = 0;
  {
    const float extent = 6.0f;
    const int steps = 12;
    g_grid_lines.clear();
    for (int i = 0; i <= steps; ++i) {
      const float t = -extent + (2.0f * extent) * (float)i / (float)steps;
      g_grid_lines.insert(g_grid_lines.end(), {-extent, t, 0.0f, extent, t, 0.0f});
      g_grid_lines.insert(g_grid_lines.end(), {t, -extent, 0.0f, t, extent, 0.0f});
    }
    grid_line_count = (int)(g_grid_lines.size() / 6);
    glBindVertexArray(grid_vao);
    glBindBuffer(GL_ARRAY_BUFFER, grid_vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 (GLsizeiptr)g_grid_lines.size() * sizeof(float),
                 g_grid_lines.data(),
                 GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void *)0);
    glBindVertexArray(0);
  }

  bdroid_hud::HudRenderer hud;
  hud.init();

  glEnable(GL_DEPTH_TEST);
  glEnable(GL_CULL_FACE);

  float yaw = 0.6f, pitch = -0.3f, cam_dist = 5.0f;
  bdroid_hud::ToolId active_tool = bdroid_hud::TOOL_EXTRUDE;
  int hud_page = 0;
  char hud_notice[64] = "";
  Uint32 hud_notice_until = 0;

  /* Eixo das transformações (ROT/SCL/MIR/SPN), alternado pelo botão AXS. */
  int tool_axis = 2;
  bdroid_hud::ToolParams tool_params;
  bdroid_hud::HudLayout hud_layout;
  bool show_wireframe = false;
  bool show_grid = true;

  /* Ferramentas que agem com um toque só (sem arrastar). */
  auto is_instant_tool = [](bdroid_hud::ToolId tool) {
    switch (tool) {
      case bdroid_hud::TOOL_SUBDIV:
      case bdroid_hud::TOOL_SMOOTH:
      case bdroid_hud::TOOL_DELETE:
      case bdroid_hud::TOOL_MIRROR:
      case bdroid_hud::TOOL_SOLIDIFY:
      case bdroid_hud::TOOL_TRIANGULATE:
      case bdroid_hud::TOOL_WIREFRAME:
      case bdroid_hud::TOOL_SPIN:
      case bdroid_hud::TOOL_FLATTEN:
        return true;
      default:
        return false;
    }
  };

  auto apply_drag_tool = [&](bdroid_hud::ToolId tool, float amount) {
    switch (tool) {
      case bdroid_hud::TOOL_EXTRUDE:
        return bdroid_mesh_extrude_selected(mesh, amount) != 0;
      case bdroid_hud::TOOL_INSET:
        return bdroid_mesh_inset_selected(mesh, std::max(0.01f, amount), 0.0f) != 0;
      case bdroid_hud::TOOL_BEVEL:
        return bdroid_mesh_bevel_selected(mesh, std::max(0.01f, amount), 2) != 0;
      case bdroid_hud::TOOL_MOVE:
        return bdroid_mesh_move_selected_normal(mesh, amount) != 0;
      case bdroid_hud::TOOL_ROTATE:
        return bdroid_mesh_rotate_selected(mesh, amount, tool_axis) != 0;
      case bdroid_hud::TOOL_SCALE:
        return bdroid_mesh_scale_selected_axis(
                   mesh, std::clamp(amount, 0.05f, 20.0f), tool_axis) != 0;
      default:
        return false;
    }
  };

  auto apply_instant_tool = [&](bdroid_hud::ToolId tool) -> bool {
    if (bdroid_mesh_selected_count(mesh) == 0) {
      return false;
    }
    if (!bdroid_mesh_push_undo(mesh)) {
      return false;
    }
    int ok = 0;
    switch (tool) {
      case bdroid_hud::TOOL_SUBDIV:
        ok = bdroid_mesh_subdivide_selected(mesh, tool_params.cuts);
        break;
      case bdroid_hud::TOOL_SMOOTH:
        ok = bdroid_mesh_smooth_selected(mesh, 0.5f);
        break;
      case bdroid_hud::TOOL_DELETE:
        ok = bdroid_mesh_delete_selected(mesh);
        break;
      case bdroid_hud::TOOL_MIRROR:
        ok = bdroid_mesh_mirror_selected(mesh, tool_axis, 1e-4f);
        break;
      case bdroid_hud::TOOL_SOLIDIFY:
        ok = bdroid_mesh_solidify_selected(mesh, 0.15f);
        break;
      case bdroid_hud::TOOL_TRIANGULATE:
        ok = bdroid_mesh_triangulate_selected(mesh);
        break;
      case bdroid_hud::TOOL_WIREFRAME:
        ok = bdroid_mesh_wireframe_selected(mesh, 0.03f);
        break;
      case bdroid_hud::TOOL_SPIN:
        ok = bdroid_mesh_spin_selected(mesh, 6.2831853f, 12, tool_axis);
        break;
      case bdroid_hud::TOOL_FLATTEN:
        ok = bdroid_mesh_flatten_selected(mesh, 1.0f);
        break;
      default:
        break;
    }
    if (!ok) {
      bdroid_mesh_undo(mesh);
      return false;
    }
    upload_mesh();
    upload_selection();
    return true;
  };

  struct FingerSlot {
    bool down = false;
    SDL_FingerID id = -1;
    float x = 0.0f;
    float y = 0.0f;
  };
  FingerSlot fingers[2];

  float last_x = 0.0f, last_y = 0.0f;
  Uint32 finger_down_ms = 0;
  float finger_down_x = 0.0f, finger_down_y = 0.0f;
  float prev_pinch_dist = 0.0f;
  bool drag_preview_applied = false;
  int paint_sel_value = 1;

  enum TouchMode { TOUCH_NONE, TOUCH_HUD, TOUCH_ORBIT, TOUCH_PAINT_SELECT, TOUCH_DRAG_TOOL, TOUCH_PINCH };
  TouchMode touch_mode = TOUCH_NONE;

  /* Slider em arrasto: -1 quando nenhum. */
  int slider_drag = -1;

  auto apply_slider = [&](int index, float px) {
    if (index < 0 || index >= (int)hud_layout.sliders.size()) {
      return;
    }
    const bdroid_hud::Slider &s = hud_layout.sliders[(size_t)index];
    const float v = bdroid_hud::slider_value_at(s, px);
    if (s.integer) {
      const int step = (int)std::lround(v * (float)s.int_max);
      tool_params.cuts = std::clamp(step, 1, s.int_max);
      hud_layout.sliders[(size_t)index].int_value = tool_params.cuts;
      return;
    }
    tool_params.strength[active_tool] = v;
    hud_layout.sliders[(size_t)index].value = v;
  };

  /* Diretório onde o app grava e lê os modelos (armazenamento externo do app
   * no Android; o diretório atual no host). */
  auto storage_dir = []() -> const char * {
#ifdef __ANDROID__
    const char *dir = SDL_AndroidGetExternalStoragePath();
    return (dir != nullptr && dir[0] != '\0') ? dir : ".";
#else
    return ".";
#endif
  };

  /* Onde a biblioteca padrão do CPython foi extraída dos assets
   * (filesDir/python313). Fica no armazenamento interno porque a pasta dos
   * assets empacotada no APK não é legível pelo interpretador; o externo
   * pode nem existir. nullptr quando o app foi compilado sem Python. */
  auto python_home = []() -> const char * {
#if defined(__ANDROID__) && BDROID_WITH_PYTHON
    static char home[1024];
    static bool done = false;
    if (!done) {
      done = true;
      const char *dir = SDL_AndroidGetInternalStoragePath();
      if (dir != nullptr && dir[0] != '\0') {
        std::snprintf(home, sizeof(home), "%s/python313", dir);
      }
    }
    return home[0] != '\0' ? home : nullptr;
#else
    return nullptr;
#endif
  };

  /* Exporta um formato só. Havendo faces selecionadas, grava só a seleção. */
  auto export_one = [&](bdroid_hud::ToolId id) {
    char path[1100];
    char notice[32];
    const char *dir = storage_dir();
    const int selected_only = bdroid_mesh_selected_count(mesh) > 0 ? 1 : 0;
    const char *tag = "OBJ";
    int ok = 0;

    switch (id) {
      case bdroid_hud::TOOL_EXPORT_STL:
        tag = "STL";
        std::snprintf(path, sizeof(path), "%s/bdroid_model.stl", dir);
        ok = bdroid_mesh_export_stl_ex(mesh, path, "bdroid_mesh", selected_only);
        break;
      case bdroid_hud::TOOL_EXPORT_GLB:
        tag = "GLB";
        std::snprintf(path, sizeof(path), "%s/bdroid_model.glb", dir);
        ok = bdroid_mesh_export_glb_ex(mesh, path, "bdroid_mesh", selected_only);
        break;
      default:
        std::snprintf(path, sizeof(path), "%s/bdroid_model.obj", dir);
        ok = bdroid_mesh_export_obj_ex(mesh, path, "bdroid_mesh", selected_only);
        break;
    }

    SDL_Log("Bdroid: export %s ok=%d selecao=%d em %s", tag, ok, selected_only, path);
    if (ok) {
      std::snprintf(notice,
                    sizeof(notice),
                    selected_only ? "%s SEL" : "%s",
                    tag);
    }
    else {
      std::snprintf(notice, sizeof(notice), "FALHA EXP");
    }
    std::snprintf(hud_notice, sizeof(hud_notice), "%s", notice);
    hud_notice_until = SDL_GetTicks() + 3000;
  };

  auto handle_hud_button = [&](bdroid_hud::ToolId id) {
    switch (id) {
      case bdroid_hud::TOOL_SELECT:
      case bdroid_hud::TOOL_EXTRUDE:
      case bdroid_hud::TOOL_INSET:
      case bdroid_hud::TOOL_BEVEL:
      case bdroid_hud::TOOL_MOVE:
      case bdroid_hud::TOOL_ROTATE:
      case bdroid_hud::TOOL_SCALE:
      case bdroid_hud::TOOL_LOOPCUT:
        active_tool = id;
        break;
      case bdroid_hud::TOOL_GRID:
      case bdroid_hud::TOOL_MONKEY:
        current_primitive =
            (id == bdroid_hud::TOOL_GRID) ? PRIM_GRID : PRIM_MONKEY;
        bdroid_mesh_clear_history(mesh);
        bdroid_mesh_select_clear(mesh);
        build_primitive(mesh, current_primitive);
        upload_mesh();
        upload_selection();
        break;
      case bdroid_hud::TOOL_SUBDIV:
      case bdroid_hud::TOOL_SMOOTH:
      case bdroid_hud::TOOL_DELETE:
      case bdroid_hud::TOOL_MIRROR:
      case bdroid_hud::TOOL_SOLIDIFY:
      case bdroid_hud::TOOL_TRIANGULATE:
      case bdroid_hud::TOOL_WIREFRAME:
      case bdroid_hud::TOOL_SPIN:
      case bdroid_hud::TOOL_FLATTEN:
        if (!apply_instant_tool(id)) {
          active_tool = id;
        }
        break;
      case bdroid_hud::TOOL_UNDO:
        if (bdroid_mesh_undo(mesh)) {
          upload_mesh();
          upload_selection();
        }
        break;
      case bdroid_hud::TOOL_REDO:
        if (bdroid_mesh_redo(mesh)) {
          upload_mesh();
          upload_selection();
        }
        break;
      case bdroid_hud::TOOL_PRIM:
        current_primitive = (current_primitive + 1) % PRIM_COUNT;
        bdroid_mesh_clear_history(mesh);
        bdroid_mesh_select_clear(mesh);
        build_primitive(mesh, current_primitive);
        upload_mesh();
        upload_selection();
        break;
      case bdroid_hud::TOOL_AXIS:
        tool_axis = (tool_axis + 1) % 3;
        SDL_Log("Bdroid: eixo das transformacoes = %d", tool_axis);
        break;
      case bdroid_hud::TOOL_VIEW_WIRE:
        show_wireframe = !show_wireframe;
        break;
      case bdroid_hud::TOOL_VIEW_GRID:
        show_grid = !show_grid;
        break;
      case bdroid_hud::TOOL_SELECT_ALL:
        bdroid_mesh_select_all(mesh, 1);
        upload_selection();
        break;
      case bdroid_hud::TOOL_SELECT_NONE:
        bdroid_mesh_select_clear(mesh);
        upload_selection();
        break;
      case bdroid_hud::TOOL_SCRIPT: {
        char path[1024];
        std::snprintf(path, sizeof(path), "%s/script.py", storage_dir());

        if (!bdroid_python_available()) {
          std::snprintf(hud_notice, sizeof(hud_notice), "SEM PYTHON");
          hud_notice_until = SDL_GetTicks() + 3000;
          break;
        }

        char err[256] = "";
        /* No Android a biblioteca padrão é extraída dos assets na primeira
         * execução; `filesDir/python313` guarda encodings/ e lib-dynload/. */
        if (!bdroid_python_init(mesh, python_home())) {
          std::snprintf(hud_notice, sizeof(hud_notice), "FALHA PY");
          SDL_Log("Bdroid: falha ao iniciar o Python");
          hud_notice_until = SDL_GetTicks() + 3000;
          break;
        }

        bdroid_mesh_push_undo(mesh);
        if (bdroid_python_run_file(path, err, (int)sizeof(err))) {
          char out[512] = "";
          bdroid_python_output(out, (int)sizeof(out));
          SDL_Log("Bdroid: script %s ok%s%s", path, out[0] != 0 ? " - saida: " : "", out);
          upload_mesh();
          upload_selection();
          std::snprintf(hud_notice, sizeof(hud_notice), "PY OK");
        }
        else {
          SDL_Log("Bdroid: script %s falhou: %s", path, err);
          std::snprintf(hud_notice, sizeof(hud_notice), "PY: %s", err);
        }
        hud_notice_until = SDL_GetTicks() + 4000;
        break;
      }
      case bdroid_hud::TOOL_EXPORT_OBJ:
      case bdroid_hud::TOOL_EXPORT_STL:
      case bdroid_hud::TOOL_EXPORT_GLB:
        export_one(id);
        break;
      case bdroid_hud::TOOL_IMPORT: {
        char path[1024];
        std::snprintf(path, sizeof(path), "%s/bdroid_model.obj", storage_dir());

        /* O import acrescenta geometria: precisa de undo como qualquer edição. */
        const bool had_undo = bdroid_mesh_push_undo(mesh) != 0;
        const int faces = bdroid_mesh_import_obj(mesh, path);
        if (faces > 0) {
          SDL_Log("Bdroid: OBJ importado de %s (%d faces)", path, faces);
          upload_mesh();
          upload_selection();
          std::snprintf(hud_notice, sizeof(hud_notice), "OBJ IMP");
        }
        else {
          if (had_undo) {
            bdroid_mesh_undo(mesh);
          }
          SDL_Log("Bdroid: falha ao importar OBJ de %s", path);
          std::snprintf(hud_notice, sizeof(hud_notice), "FALHA IMP");
        }
        hud_notice_until = SDL_GetTicks() + 3000;
        break;
      }
      case bdroid_hud::TOOL_EXPORT: {
        char dir_path[1024];
        char obj_path[1100], stl_path[1100], glb_path[1100];
        std::snprintf(dir_path, sizeof(dir_path), "%s", storage_dir());
        std::snprintf(obj_path, sizeof(obj_path), "%s/bdroid_model.obj", dir_path);
        std::snprintf(stl_path, sizeof(stl_path), "%s/bdroid_model.stl", dir_path);
        std::snprintf(glb_path, sizeof(glb_path), "%s/bdroid_model.glb", dir_path);

        const int ok_obj = bdroid_mesh_export_obj(mesh, obj_path, "bdroid_mesh");
        const int ok_stl = bdroid_mesh_export_stl(mesh, stl_path, "bdroid_mesh");
        const int ok_glb = bdroid_mesh_export_glb(mesh, glb_path, "bdroid_mesh");
        SDL_Log("Bdroid: export OBJ=%d STL=%d GLB=%d em %s",
                ok_obj, ok_stl, ok_glb, dir_path);
        if (ok_obj && ok_stl && ok_glb) {
          std::snprintf(hud_notice, sizeof(hud_notice), "OBJ STL GLB");
        }
        else {
          std::snprintf(hud_notice, sizeof(hud_notice), "FALHA EXP");
        }
        hud_notice_until = SDL_GetTicks() + 3000;
        break;
      }
      default:
        break;
    }
  };

  bool running = true;

  while (running) {
    int dw = 0, dh = 0;
    SDL_GL_GetDrawableSize(window, &dw, &dh);
    if (dh <= 0) dh = 1;

    int mv_now = 0, mf_now = 0;
    bdroid_mesh_counts(mesh, &mv_now, nullptr, &mf_now);
    bdroid_hud::HudState hud_state;
    hud_state.active_tool = active_tool;
    hud_state.can_undo = bdroid_mesh_can_undo(mesh) != 0;
    hud_state.can_redo = bdroid_mesh_can_redo(mesh) != 0;
    hud_state.page = hud_page;
    hud_state.axis = tool_axis;
    hud_state.wireframe = show_wireframe;
    hud_state.grid = show_grid;
    hud_state.verts = mv_now;
    hud_state.faces = mf_now;
    hud_state.selected = bdroid_mesh_selected_count(mesh);
    hud_state.strength = tool_params.strength[active_tool];
    hud_state.cuts = tool_params.cuts;
    hud_state.yaw = yaw;
    hud_state.pitch = pitch;
    hud_state.python = bdroid_python_available() != 0;
    hud_layout = bdroid_hud::build_layout(dw, dh, hud_state);
    const auto &hud_buttons = hud_layout.buttons;

    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
      switch (ev.type) {
        case SDL_QUIT:
          running = false;
          break;
        case SDL_FINGERDOWN: {
          int slot = -1;
          if (!fingers[0].down) slot = 0;
          else if (!fingers[1].down) slot = 1;
          if (slot < 0) break;

          fingers[slot] = {true, ev.tfinger.fingerId, ev.tfinger.x, ev.tfinger.y};

          if (fingers[0].down && fingers[1].down) {
            if (touch_mode == TOUCH_DRAG_TOOL) {
              bdroid_mesh_undo(mesh);
              upload_mesh();
              upload_selection();
              drag_preview_applied = false;
            }
            const float dx = fingers[1].x - fingers[0].x;
            const float dy = fingers[1].y - fingers[0].y;
            prev_pinch_dist = std::sqrt(dx * dx + dy * dy);
            touch_mode = TOUCH_PINCH;
            break;
          }

          last_x = ev.tfinger.x;
          last_y = ev.tfinger.y;
          finger_down_x = ev.tfinger.x;
          finger_down_y = ev.tfinger.y;
          finger_down_ms = SDL_GetTicks();
          drag_preview_applied = false;

          const float px = ev.tfinger.x * (float)dw;
          const float py = ev.tfinger.y * (float)dh;

          const int slider_idx = bdroid_hud::hit_test_slider(hud_layout.sliders, px, py);
          if (slider_idx >= 0) {
            slider_drag = slider_idx;
            apply_slider(slider_idx, px);
            touch_mode = TOUCH_HUD;
            break;
          }

          const int btn_idx = bdroid_hud::hit_test(hud_buttons, px, py);
          if (btn_idx >= 0) {
            const bdroid_hud::Button &b = hud_buttons[(size_t)btn_idx];
            if (b.is_tab) {
              hud_page = b.page;
            }
            else if (b.enabled) {
              handle_hud_button(b.id);
            }
            touch_mode = TOUCH_HUD;
            break;
          }

          float hit[3] = {0.0f, 0.0f, 0.0f};
          float nrm[3] = {0.0f, 0.0f, 0.0f};
          const int f = pick_face_at(
              mesh, ev.tfinger.x, ev.tfinger.y, dw, dh, yaw, pitch, cam_dist, hit, nrm);

          if (f >= 0) {
            if (active_tool == bdroid_hud::TOOL_SELECT) {
              const int was_sel = bdroid_mesh_face_is_selected(mesh, f);
              paint_sel_value = was_sel ? 0 : 1;
              bdroid_mesh_face_select(mesh, f, paint_sel_value);
              upload_selection();
              touch_mode = TOUCH_PAINT_SELECT;
            } else if (active_tool == bdroid_hud::TOOL_LOOPCUT) {
              /* Loop cut na aresta da face mais próxima do toque. */
              if (bdroid_mesh_push_undo(mesh)) {
                if (bdroid_mesh_loop_cut(mesh, f, hit, tool_params.cuts)) {
                  upload_mesh();
                  upload_selection();
                  std::snprintf(hud_notice, sizeof(hud_notice), "CUT");
                } else {
                  bdroid_mesh_undo(mesh);
                  std::snprintf(hud_notice, sizeof(hud_notice), "FALHA CUT");
                }
                hud_notice_until = SDL_GetTicks() + 3000;
              }
              touch_mode = TOUCH_HUD;
            } else if (is_instant_tool(active_tool)) {
              if (bdroid_mesh_selected_count(mesh) == 0) {
                bdroid_mesh_face_select(mesh, f, 1);
              }
              apply_instant_tool(active_tool);
              touch_mode = TOUCH_HUD;
            } else {
              if (bdroid_mesh_selected_count(mesh) == 0) {
                bdroid_mesh_face_select(mesh, f, 1);
                upload_selection();
              }
              if (bdroid_mesh_push_undo(mesh)) {
                touch_mode = TOUCH_DRAG_TOOL;
                SDL_Log("Bdroid: face %d iniciando ferramenta %d em (%.2f,%.2f,%.2f)",
                        f, (int)active_tool, hit[0], hit[1], hit[2]);
              } else {
                touch_mode = TOUCH_ORBIT;
              }
            }
          } else {
            touch_mode = TOUCH_ORBIT;
          }
          break;
        }
        case SDL_FINGERMOTION: {
          for (int i = 0; i < 2; ++i) {
            if (fingers[i].down && fingers[i].id == ev.tfinger.fingerId) {
              fingers[i].x = ev.tfinger.x;
              fingers[i].y = ev.tfinger.y;
            }
          }

          if (touch_mode == TOUCH_PINCH && fingers[0].down && fingers[1].down) {
            const float dx = fingers[1].x - fingers[0].x;
            const float dy = fingers[1].y - fingers[0].y;
            const float dist = std::sqrt(dx * dx + dy * dy);
            if (prev_pinch_dist > 1e-4f && dist > 1e-4f) {
              cam_dist = std::clamp(cam_dist * (prev_pinch_dist / dist), 1.8f, 18.0f);
            }
            prev_pinch_dist = dist;
            break;
          }

          if (!fingers[0].down || fingers[0].id != ev.tfinger.fingerId) break;

          if (slider_drag >= 0) {
            apply_slider(slider_drag, ev.tfinger.x * (float)dw);
            last_x = ev.tfinger.x;
            last_y = ev.tfinger.y;
            break;
          }

          if (touch_mode == TOUCH_ORBIT) {
            yaw += (ev.tfinger.x - last_x) * 6.0f;
            pitch = std::clamp(pitch + (ev.tfinger.y - last_y) * 6.0f, -1.5f, 1.5f);
          } else if (touch_mode == TOUCH_PAINT_SELECT) {
            float hit[3], nrm[3];
            const int f = pick_face_at(
                mesh, ev.tfinger.x, ev.tfinger.y, dw, dh, yaw, pitch, cam_dist, hit, nrm);
            if (f >= 0 && bdroid_mesh_face_is_selected(mesh, f) != paint_sel_value) {
              bdroid_mesh_face_select(mesh, f, paint_sel_value);
              upload_selection();
            }
          } else if (touch_mode == TOUCH_DRAG_TOOL) {
            const float dy = ev.tfinger.y - finger_down_y;
            const float dx = ev.tfinger.x - finger_down_x;
            if (dx * dx + dy * dy > 0.00015f) {
              float amount = -dy * 4.0f;
              if (active_tool == bdroid_hud::TOOL_INSET) {
                amount = std::max(0.02f, std::fabs(dy) * 1.5f + dx * 0.5f);
              } else if (active_tool == bdroid_hud::TOOL_BEVEL) {
                amount = std::max(0.01f, std::fabs(dy) * 0.9f + std::fabs(dx) * 0.4f);
              } else if (active_tool == bdroid_hud::TOOL_ROTATE) {
                /* Arrastar na horizontal gira a seleção em torno de Z. */
                amount = dx * 3.0f;
              } else if (active_tool == bdroid_hud::TOOL_SCALE) {
                /* Arrastar para cima amplia, para baixo reduz (fator > 0). */
                amount = std::exp(-dy * 2.5f);
              }
              if (bdroid_mesh_restore_undo_peek(mesh)) {
                if (apply_drag_tool(active_tool, amount)) {
                  drag_preview_applied = true;
                  upload_mesh();
                  upload_selection();
                }
              }
            }
          }

          last_x = ev.tfinger.x;
          last_y = ev.tfinger.y;
          break;
        }
        case SDL_FINGERUP: {
          for (int i = 0; i < 2; ++i) {
            if (fingers[i].down && fingers[i].id == ev.tfinger.fingerId) {
              fingers[i].down = false;
              fingers[i].id = -1;
            }
          }
          if (fingers[0].down || fingers[1].down) {
            if (touch_mode == TOUCH_PINCH) {
              touch_mode = TOUCH_NONE;
            }
            break;
          }

          const Uint32 dt = SDL_GetTicks() - finger_down_ms;
          const float dx = ev.tfinger.x - finger_down_x;
          const float dy = ev.tfinger.y - finger_down_y;
          const bool is_tap = (dt < 250 && dx * dx + dy * dy < 0.0005f);

          if (touch_mode == TOUCH_DRAG_TOOL) {
            if (is_tap && !drag_preview_applied) {
              float lo = 0.0f, hi = 1.0f;
              bdroid_hud::tool_strength_range(active_tool, &lo, &hi);
              const float def_amount = lo + (hi - lo) * tool_params.strength[active_tool];

              if (bdroid_mesh_restore_undo_peek(mesh) && apply_drag_tool(active_tool, def_amount)) {
                drag_preview_applied = true;
                upload_mesh();
                upload_selection();
              }
            }
            if (!drag_preview_applied) {
              bdroid_mesh_undo(mesh);
            }
          } else if (touch_mode == TOUCH_ORBIT && is_tap && active_tool == bdroid_hud::TOOL_SELECT) {
            bdroid_mesh_select_clear(mesh);
            upload_selection();
          }

          if (slider_drag >= 0) {
            apply_slider(slider_drag, ev.tfinger.x * (float)dw);
            slider_drag = -1;
          }
          touch_mode = TOUCH_NONE;
          break;
        }
        case SDL_MOUSEBUTTONDOWN:
          if (ev.button.which != SDL_TOUCH_MOUSEID && ev.button.button == SDL_BUTTON_LEFT) {
            const int btn_idx =
                bdroid_hud::hit_test(hud_buttons, (float)ev.button.x, (float)ev.button.y);
            if (btn_idx >= 0) {
              handle_hud_button(hud_buttons[btn_idx].id);
            }
          }
          break;
        case SDL_MOUSEMOTION:
          if (ev.motion.which != SDL_TOUCH_MOUSEID && (ev.motion.state & SDL_BUTTON_LMASK)) {
            yaw += ev.motion.xrel * 0.01f;
            pitch = std::clamp(pitch + ev.motion.yrel * 0.01f, -1.5f, 1.5f);
          }
          break;
        case SDL_MOUSEWHEEL:
          if (ev.wheel.which != SDL_TOUCH_MOUSEID) {
            cam_dist = std::clamp(cam_dist - ev.wheel.y * 0.4f, 1.8f, 18.0f);
          }
          break;
        default:
          break;
      }
    }

    glViewport(0, 0, dw, dh);

    Mat4 model, mvp;
    build_camera(dw, dh, yaw, pitch, cam_dist, model, mvp);
    float normal_mat[9];
    mat3_from_mat4(model, normal_mat);

    glClearColor(0.09f, 0.09f, 0.11f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    /* Grade do chão, antes da malha (o z-buffer cuida da oclusão). */
    if (show_grid && grid_line_count > 0) {
      glUseProgram(line_prog);
      glUniformMatrix4fv(uLineMVP, 1, GL_FALSE, mvp.m);
      glUniform4f(uLineColor, 0.30f, 0.32f, 0.38f, 1.0f);
      glBindVertexArray(grid_vao);
      glDrawArrays(GL_LINES, 0, grid_line_count * 2);
      glBindVertexArray(0);
    }

    glUseProgram(prog);
    glUniformMatrix4fv(uMVP, 1, GL_FALSE, mvp.m);
    glUniformMatrix3fv(uNormalMat, 1, GL_FALSE, normal_mat);
    glUniform3f(uLightDir, 0.4f, 0.7f, 1.0f);
    glUniform3f(uBaseColor, 0.85f, 0.52f, 0.30f);
    if (show_wireframe) {
      /* Empurra a superfície para trás para as arestas não brigarem com ela. */
      glEnable(GL_POLYGON_OFFSET_FILL);
      glPolygonOffset(1.0f, 1.0f);
    }
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, vert_count * 3);
    glBindVertexArray(0);
    if (show_wireframe) {
      glDisable(GL_POLYGON_OFFSET_FILL);
    }

    /* Wireframe das arestas do bmesh (WIR na página 3). */
    if (show_wireframe && wire_line_count > 0) {
      glUseProgram(line_prog);
      glUniformMatrix4fv(uLineMVP, 1, GL_FALSE, mvp.m);
      glUniform4f(uLineColor, 0.10f, 0.10f, 0.12f, 1.0f);
      glBindVertexArray(wire_vao);
      glDrawArrays(GL_LINES, 0, wire_line_count * 2);
      glBindVertexArray(0);
    }

    /* Destaque das faces selecionadas, por cima (polygon offset evita z-fight). */
    if (sel_vert_count > 0) {
      glUseProgram(prog);
      glEnable(GL_POLYGON_OFFSET_FILL);
      glPolygonOffset(-1.0f, -1.0f);
      glUniform3f(uBaseColor, 1.0f, 0.78f, 0.15f);
      glBindVertexArray(sel_vao);
      glDrawArrays(GL_TRIANGLES, 0, sel_vert_count * 3);
      glBindVertexArray(0);
      glDisable(GL_POLYGON_OFFSET_FILL);
    }

    if (hud_notice[0] != '\0' && SDL_GetTicks() >= hud_notice_until) {
      hud_notice[0] = '\0';
    }
    hud.draw(dw, dh, hud_layout, hud_state, hud_notice);

    SDL_GL_SwapWindow(window);
  }

  hud.shutdown();
  bdroid_python_shutdown();
  bdroid_mesh_free(mesh);
  glDeleteBuffers(1, &vbo);
  glDeleteVertexArrays(1, &vao);
  glDeleteBuffers(1, &sel_vbo);
  glDeleteVertexArrays(1, &sel_vao);
  glDeleteProgram(prog);
  glDeleteProgram(line_prog);
  glDeleteBuffers(1, &wire_vbo);
  glDeleteVertexArrays(1, &wire_vao);
  glDeleteBuffers(1, &grid_vbo);
  glDeleteVertexArrays(1, &grid_vao);
  SDL_GL_DeleteContext(gl);
  SDL_DestroyWindow(window);
  SDL_Quit();
  return 0;
}
