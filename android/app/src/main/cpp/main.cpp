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

#include <cmath>
#include <cstdio>
#include <cstring>

#include "bdroid_api.hh"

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
static void build_camera(int w, int h, float yaw, float pitch, Mat4 &r_model, Mat4 &r_mvp) {
  r_model = mat4_mul(mat4_rot_x(pitch), mat4_rot_y(yaw));
  const Mat4 view = mat4_translate(0.0f, 0.0f, -5.0f);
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
                        float r_hit[3],
                        float r_normal[3]) {
  if (w <= 0 || h <= 0) {
    return -1;
  }

  Mat4 model, mvp;
  build_camera(w, h, yaw, pitch, model, mvp);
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
// (posição + normal) para o VBO.
static const int kMaxTris = 20000;
static float g_triangles[kMaxTris * 6 * 3];

enum Primitive { PRIM_CUBE, PRIM_ICOSPHERE, PRIM_UVSPHERE, PRIM_CONE, PRIM_CIRCLE, PRIM_COUNT };

static const char *kPrimitiveNames[PRIM_COUNT] = {"cubo", "icosphere", "uvsphere", "cone", "circulo"};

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

  int vert_count = 0;
  auto upload_mesh = [&]() {
    vert_count = bdroid_mesh_triangles(mesh, g_triangles, kMaxTris);
    if (vert_count < 0) {
      SDL_Log("Bdroid: malha maior que o buffer de %d triangulos", kMaxTris);
      vert_count = 0;
    }
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(
        GL_ARRAY_BUFFER, (GLsizeiptr)vert_count * 3 * 6 * sizeof(float), g_triangles, GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
  };
  upload_mesh();

  /* Destaque da seleção: buffers pequenos (uma face). */
  static float g_sel_tris[256 * 6 * 3];
  int sel_face = -1;
  int sel_vert_count = 0;
  auto upload_selection = [&]() {
    sel_vert_count = 0;
    if (sel_face >= 0) {
      const int tris = bdroid_mesh_face_triangles(mesh, sel_face, g_sel_tris, 256);
      if (tris > 0) {
        sel_vert_count = tris;
      }
    }
    glBindBuffer(GL_ARRAY_BUFFER, sel_vbo);
    glBufferData(
        GL_ARRAY_BUFFER, (GLsizeiptr)sel_vert_count * 3 * 6 * sizeof(float), g_sel_tris, GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
  };

  glEnable(GL_DEPTH_TEST);
  glEnable(GL_CULL_FACE);

  float yaw = 0.6f, pitch = -0.3f;
  SDL_FingerID active_finger = -1;
  float last_x = 0.0f, last_y = 0.0f;
  Uint32 finger_down_ms = 0;
  float finger_down_x = 0.0f, finger_down_y = 0.0f;

  /* Estado do gesto: orbitar no vazio, extrudar quando o toque cai numa face. */
  enum TouchMode { TOUCH_NONE, TOUCH_ORBIT, TOUCH_EXTRUDE };
  TouchMode touch_mode = TOUCH_NONE;
  int tool_face = -1;
  float tool_dy = 0.0f;

  bool running = true;

  while (running) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
      switch (ev.type) {
        case SDL_QUIT:
          running = false;
          break;
        case SDL_FINGERDOWN:
          if (active_finger == -1) {
            active_finger = ev.tfinger.fingerId;
            last_x = ev.tfinger.x;
            last_y = ev.tfinger.y;
            finger_down_x = ev.tfinger.x;
            finger_down_y = ev.tfinger.y;
            finger_down_ms = SDL_GetTicks();
            tool_dy = 0.0f;

            int dw = 0, dh = 0;
            SDL_GL_GetDrawableSize(window, &dw, &dh);
            float hit[3] = {0.0f, 0.0f, 0.0f};
            float nrm[3] = {0.0f, 0.0f, 0.0f};
            const int f = pick_face_at(
                mesh, ev.tfinger.x, ev.tfinger.y, dw, dh, yaw, pitch, hit, nrm);

            if (f >= 0) {
              touch_mode = TOUCH_EXTRUDE;
              tool_face = f;
              sel_face = f;
              upload_selection();
              SDL_Log("Bdroid: face %d tocada em (%.2f,%.2f,%.2f) normal=(%.2f,%.2f,%.2f)",
                      f,
                      hit[0],
                      hit[1],
                      hit[2],
                      nrm[0],
                      nrm[1],
                      nrm[2]);
            } else {
              touch_mode = TOUCH_ORBIT;
            }
          }
          break;
        case SDL_FINGERMOTION:
          if (ev.tfinger.fingerId == active_finger) {
            if (touch_mode == TOUCH_EXTRUDE) {
              tool_dy = ev.tfinger.y - finger_down_y;
            } else if (touch_mode == TOUCH_ORBIT) {
              yaw += (ev.tfinger.x - last_x) * 6.0f;
              pitch += (ev.tfinger.y - last_y) * 6.0f;
            }
            last_x = ev.tfinger.x;
            last_y = ev.tfinger.y;
          }
          break;
        case SDL_FINGERUP:
          if (ev.tfinger.fingerId == active_finger) {
            const Uint32 dt = SDL_GetTicks() - finger_down_ms;
            const float dx = ev.tfinger.x - finger_down_x;
            const float dy = ev.tfinger.y - finger_down_y;

            if (touch_mode == TOUCH_EXTRUDE && tool_face >= 0) {
              /* Arrastar para cima (dy negativo) move a face para fora. Toque
               * curto sem arrasto usa uma altura padrão. */
              const bool is_tap = (dt < 250 && dx * dx + dy * dy < 0.01f);
              const float offset = is_tap ? 0.4f : -tool_dy * 4.0f;

              int new_face = -1;
              const int ok = bdroid_mesh_extrude_face(mesh, tool_face, offset, &new_face);
              SDL_Log("Bdroid: extrusao face=%d offset=%.2f ok=%d nova=%d",
                      tool_face,
                      offset,
                      ok,
                      new_face);
              if (ok) {
                upload_mesh();
              }

              /* Mantém a tampa nova selecionada: dá para arrastar de novo e
               * continuar extrudando. */
              sel_face = (ok && new_face >= 0) ? new_face : -1;
              upload_selection();
              tool_face = -1;
            } else if (dt < 250 && dx * dx + dy * dy < 0.01f) {
              /* Toque curto no vazio: troca a primitiva. */
              current_primitive = (current_primitive + 1) % PRIM_COUNT;
              build_primitive(mesh, current_primitive);
              upload_mesh();
              sel_face = -1;
              upload_selection();
            }

            active_finger = -1;
            touch_mode = TOUCH_NONE;
          }
          break;
        case SDL_MOUSEMOTION:
          if (ev.motion.state & SDL_BUTTON_LMASK) {
            yaw += ev.motion.xrel * 0.01f;
            pitch += ev.motion.yrel * 0.01f;
          }
          break;
        default:
          break;
      }
    }

    int w = 0, h = 0;
    SDL_GL_GetDrawableSize(window, &w, &h);
    if (h <= 0) h = 1;
    glViewport(0, 0, w, h);

    const Mat4 model = mat4_mul(mat4_rot_x(pitch), mat4_rot_y(yaw));
    const Mat4 view = mat4_translate(0.0f, 0.0f, -5.0f);
    const Mat4 proj = mat4_perspective(
        1.0472f /* 60° */, (float)w / (float)h, 0.1f, 100.0f);
    const Mat4 mvp = mat4_mul(mat4_mul(proj, view), model);
    float normal_mat[9];
    mat3_from_mat4(model, normal_mat);

    glClearColor(0.09f, 0.09f, 0.11f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glUseProgram(prog);
    glUniformMatrix4fv(uMVP, 1, GL_FALSE, mvp.m);
    glUniformMatrix3fv(uNormalMat, 1, GL_FALSE, normal_mat);
    glUniform3f(uLightDir, 0.4f, 0.7f, 1.0f);
    glUniform3f(uBaseColor, 0.85f, 0.52f, 0.30f);
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, vert_count * 3);
    glBindVertexArray(0);

    /* Destaque da face selecionada, por cima (polygon offset evita z-fight). */
    if (sel_vert_count > 0) {
      glEnable(GL_POLYGON_OFFSET_FILL);
      glPolygonOffset(-1.0f, -1.0f);
      glUniform3f(uBaseColor, 1.0f, 0.78f, 0.15f);
      glBindVertexArray(sel_vao);
      glDrawArrays(GL_TRIANGLES, 0, sel_vert_count * 3);
      glBindVertexArray(0);
      glDisable(GL_POLYGON_OFFSET_FILL);
    }

    SDL_GL_SwapWindow(window);
  }

  bdroid_mesh_free(mesh);
  glDeleteBuffers(1, &vbo);
  glDeleteVertexArrays(1, &vao);
  glDeleteBuffers(1, &sel_vbo);
  glDeleteVertexArrays(1, &sel_vao);
  glDeleteProgram(prog);
  SDL_GL_DeleteContext(gl);
  SDL_DestroyWindow(window);
  SDL_Quit();
  return 0;
}
