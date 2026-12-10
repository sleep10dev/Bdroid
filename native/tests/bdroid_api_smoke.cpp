/* SPDX-License-Identifier: GPL-3.0-or-later */
/** \file
 * \ingroup bdroid
 *
 * Teste de fumaça da API C do Bdroid (`bdroid_api.hh`): cria primitivas por
 * operador do bmesh, tesselas e confere as contagens. É o mesmo caminho que o
 * app vai usar para desenhar a malha.
 */

#include "bdroid_api.hh"
#include "bdroid_python.hh"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#if !defined(__ANDROID__)
#  include <fstream>
#  include <string>
#endif

#if defined(__ANDROID__)
#  include <android/log.h>
#  define BDROID_LOG_INFO(...) __android_log_print(ANDROID_LOG_INFO, "Bdroid", __VA_ARGS__)
#else
#  include <cstdio>
#  define BDROID_LOG_INFO(...) ((void)std::printf(__VA_ARGS__), (void)std::printf("\n"))
#endif

#define BDROID_CHECK(cond)                                                                     \
  do {                                                                                         \
    if (!(cond)) {                                                                             \
      BDROID_LOG_INFO("[api] FALHA na assercao: %s (linha %d)", #cond, __LINE__);              \
      std::abort();                                                                            \
    }                                                                                          \
  } while (0)

#if defined(_MSC_VER)
#  define BDROID_EXPORT extern "C" __declspec(dllexport)
#else
#  define BDROID_EXPORT extern "C" __attribute__((visibility("default")))
#endif

namespace {

constexpr int kMaxTris = 8192;
float g_tri_buffer[kMaxTris * 6 * 3];

void report(const char *label, BdroidMesh *mesh)
{
  int verts = 0, edges = 0, faces = 0;
  bdroid_mesh_counts(mesh, &verts, &edges, &faces);

  const int tris = bdroid_mesh_triangles(mesh, g_tri_buffer, kMaxTris);
  float bb_min[3] = {0};
  float bb_max[3] = {0};
  const int has_bounds = bdroid_mesh_bounds(mesh, bb_min, bb_max);

  BDROID_LOG_INFO(
      "[api] %-10s v=%d e=%d f=%d tris=%d bounds=[%.2f,%.2f,%.2f]..[%.2f,%.2f,%.2f]",
      label,
      verts,
      edges,
      faces,
      tris,
      has_bounds ? bb_min[0] : 0.0f,
      has_bounds ? bb_min[1] : 0.0f,
      has_bounds ? bb_min[2] : 0.0f,
      has_bounds ? bb_max[0] : 0.0f,
      has_bounds ? bb_max[1] : 0.0f,
      has_bounds ? bb_max[2] : 0.0f);
}

/**
 * Medida de "achatamento" usada no teste do `flatten`: determinante da matriz
 * de covariância dos vértices dividido pelo cubo do traço. Vale ~0 quando
 * todos os vértices estão no mesmo plano e é invariante a rotação — olhar só
 * para a extensão em Z falharia se o plano de melhor ajuste não fosse o XY.
 *
 * `bdroid_mesh_triangles` entrega 6 floats por vértice (posição + normal), por
 * isso o passo de 6.
 */
double planarity_ratio(BdroidMesh *mesh)
{
  const int tris = std::min(bdroid_mesh_triangle_count(mesh), kMaxTris);
  if (tris <= 0) {
    return 0.0;
  }
  const int got = bdroid_mesh_triangles(mesh, g_tri_buffer, tris);
  if (got <= 0) {
    return 0.0;
  }

  const size_t n = (size_t)got * 3;
  double center[3] = {0.0, 0.0, 0.0};
  for (size_t i = 0; i < n; i++) {
    for (int k = 0; k < 3; k++) {
      center[k] += g_tri_buffer[i * 6 + k];
    }
  }
  for (int k = 0; k < 3; k++) {
    center[k] /= (double)n;
  }

  double cov[3][3] = {};
  for (size_t i = 0; i < n; i++) {
    const double d[3] = {g_tri_buffer[i * 6 + 0] - center[0],
                         g_tri_buffer[i * 6 + 1] - center[1],
                         g_tri_buffer[i * 6 + 2] - center[2]};
    for (int a = 0; a < 3; a++) {
      for (int b = 0; b < 3; b++) {
        cov[a][b] += d[a] * d[b];
      }
    }
  }

  const double det = cov[0][0] * (cov[1][1] * cov[2][2] - cov[1][2] * cov[2][1]) -
                     cov[0][1] * (cov[1][0] * cov[2][2] - cov[1][2] * cov[2][0]) +
                     cov[0][2] * (cov[1][0] * cov[2][1] - cov[1][1] * cov[2][0]);
  const double trace = cov[0][0] + cov[1][1] + cov[2][2];
  return (trace > 0.0) ? det / (trace * trace * trace) : 0.0;
}

}  // namespace

BDROID_EXPORT void bdroid_api_smoke()
{
  BDROID_LOG_INFO("[api] inicio");
  BdroidMesh *mesh = bdroid_mesh_new();
  BDROID_LOG_INFO("[api] mesh_new ok");

  bdroid_mesh_primitive_cube(mesh, 2.0f);
  BDROID_LOG_INFO("[api] cubo criado");
  report("cubo", mesh);

  bdroid_mesh_clear(mesh);
  bdroid_mesh_primitive_icosphere(mesh, 2, 1.0f);
  report("icosphere", mesh);

  bdroid_mesh_clear(mesh);
  bdroid_mesh_primitive_uvsphere(mesh, 16, 8, 1.0f);
  report("uvsphere", mesh);

  bdroid_mesh_clear(mesh);
  bdroid_mesh_primitive_cone(mesh, 16, 1.0f, 0.0f, 2.0f);
  report("cone", mesh);

  bdroid_mesh_clear(mesh);
  bdroid_mesh_primitive_circle(mesh, 12, 1.0f, 1);
  report("circle", mesh);

  /* --- seleção por raio + extrusão (o caminho da ferramenta tátil) --- */
  bdroid_mesh_clear(mesh);
  bdroid_mesh_primitive_cube(mesh, 2.0f);

  const float ray_origin[3] = {0.0f, 0.0f, 5.0f};
  const float ray_dir[3] = {0.0f, 0.0f, -1.0f};
  float hit[3] = {0.0f, 0.0f, 0.0f};
  float normal[3] = {0.0f, 0.0f, 0.0f};
  const int face = bdroid_mesh_pick_face(mesh, ray_origin, ray_dir, hit, normal);
  BDROID_LOG_INFO("[api] pick face=%d hit=(%.2f,%.2f,%.2f) normal=(%.2f,%.2f,%.2f)",
                  face,
                  hit[0],
                  hit[1],
                  hit[2],
                  normal[0],
                  normal[1],
                  normal[2]);

  const int sel_tris = bdroid_mesh_face_triangles(mesh, face, g_tri_buffer, kMaxTris);
  BDROID_LOG_INFO("[api] face_triangles face=%d tris=%d", face, sel_tris);

  int new_face = -1;
  const int extruded = bdroid_mesh_extrude_face(mesh, face, 1.0f, &new_face);
  BDROID_LOG_INFO("[api] extrude ok=%d new_face=%d", extruded, new_face);
  report("extrudado", mesh);

  /* O raio agora tem que bater na tampa nova (z = 2). */
  const int face2 = bdroid_mesh_pick_face(mesh, ray_origin, ray_dir, hit, normal);
  BDROID_LOG_INFO("[api] pick2 face=%d hit_z=%.2f normal_z=%.2f", face2, hit[2], normal[2]);
  BDROID_CHECK(face2 >= 0 && std::fabs(hit[2] - 2.0f) < 1e-3f);

  /* --- seleção múltipla + undo/redo + preview + novas ferramentas --- */
  bdroid_mesh_clear(mesh);
  bdroid_mesh_clear_history(mesh);
  bdroid_mesh_primitive_cube(mesh, 2.0f);
  BDROID_CHECK(bdroid_mesh_face_select(mesh, face, 1) == 1);
  BDROID_CHECK(bdroid_mesh_selected_count(mesh) == 1);
  BDROID_CHECK(bdroid_mesh_selected_triangles(mesh, g_tri_buffer, kMaxTris) == 2);

  /* Preview via snapshot peek + extrude_selected */
  BDROID_CHECK(bdroid_mesh_push_undo(mesh) == 1);
  BDROID_CHECK(bdroid_mesh_extrude_selected(mesh, 0.5f) == 1);
  BDROID_CHECK(bdroid_mesh_restore_undo_peek(mesh) == 1);
  int v = 0, e = 0, f = 0;
  bdroid_mesh_counts(mesh, &v, &e, &f);
  BDROID_CHECK(f == 6 && bdroid_mesh_selected_count(mesh) == 1);
  BDROID_CHECK(bdroid_mesh_extrude_selected(mesh, 1.0f) == 1);
  bdroid_mesh_counts(mesh, &v, &e, &f);
  BDROID_CHECK(f == 10);

  /* Undo / Redo */
  BDROID_CHECK(bdroid_mesh_undo(mesh) == 1);
  bdroid_mesh_counts(mesh, &v, &e, &f);
  BDROID_CHECK(f == 6);
  BDROID_CHECK(bdroid_mesh_redo(mesh) == 1);
  bdroid_mesh_counts(mesh, &v, &e, &f);
  BDROID_CHECK(f == 10);

  /* Inset na tampa extrudada */
  BDROID_CHECK(bdroid_mesh_push_undo(mesh) == 1);
  BDROID_CHECK(bdroid_mesh_inset_selected(mesh, 0.2f, 0.0f) == 1);
  bdroid_mesh_counts(mesh, &v, &e, &f);
  BDROID_LOG_INFO("[api] apos inset: v=%d e=%d f=%d sel=%d", v, e, f, bdroid_mesh_selected_count(mesh));
  BDROID_CHECK(f == 14 && bdroid_mesh_selected_count(mesh) == 1);

  /* Move ao longo da normal */
  BDROID_CHECK(bdroid_mesh_move_selected_normal(mesh, 0.25f) == 1);
  float c[3], n[3];
  int sel_idx = bdroid_mesh_pick_face(mesh, ray_origin, ray_dir, hit, normal);
  BDROID_CHECK(sel_idx >= 0 && std::fabs(hit[2] - 2.25f) < 1e-2f);
  (void)c;
  (void)n;

  /* Subdivide + Smooth */
  BDROID_CHECK(bdroid_mesh_subdivide_selected(mesh, 1) == 1);
  bdroid_mesh_counts(mesh, &v, &e, &f);
  BDROID_LOG_INFO("[api] apos subdivide: v=%d e=%d f=%d sel=%d", v, e, f, bdroid_mesh_selected_count(mesh));
  BDROID_CHECK(f > 14 && bdroid_mesh_selected_count(mesh) >= 1);
  BDROID_CHECK(bdroid_mesh_smooth_selected(mesh, 0.5f) == 1);

  /* Bevel */
  BDROID_CHECK(bdroid_mesh_bevel_selected(mesh, 0.05f, 2) == 1);
  bdroid_mesh_counts(mesh, &v, &e, &f);
  BDROID_LOG_INFO("[api] apos bevel: v=%d e=%d f=%d sel=%d", v, e, f, bdroid_mesh_selected_count(mesh));
  BDROID_CHECK(f > 18);

  /* Delete */
  const int before_del = f;
  BDROID_CHECK(bdroid_mesh_delete_selected(mesh) == 1);
  bdroid_mesh_counts(mesh, &v, &e, &f);
  BDROID_LOG_INFO("[api] apos delete: v=%d e=%d f=%d sel=%d", v, e, f, bdroid_mesh_selected_count(mesh));
  BDROID_CHECK(f < before_del && bdroid_mesh_selected_count(mesh) == 0);

  /* --- exportação OBJ (M3) --- */
#if !defined(__ANDROID__)
  bdroid_mesh_clear(mesh);
  bdroid_mesh_primitive_cube(mesh, 2.0f);

  const char *obj_path = "bdroid_export_test.obj";
  BDROID_CHECK(bdroid_mesh_export_obj(mesh, obj_path, "teste") == 1);

  std::ifstream obj(obj_path);
  BDROID_CHECK(obj.good());
  int obj_verts = 0, obj_normals = 0, obj_faces = 0;
  bool has_object = false;
  std::string line;
  while (std::getline(obj, line)) {
    if (line.rfind("v ", 0) == 0) {
      obj_verts++;
    }
    else if (line.rfind("vn ", 0) == 0) {
      obj_normals++;
    }
    else if (line.rfind("f ", 0) == 0) {
      obj_faces++;
    }
    else if (line.rfind("o teste", 0) == 0) {
      has_object = true;
    }
  }
  obj.close();
  std::remove(obj_path);

  BDROID_LOG_INFO("[api] export obj: v=%d vn=%d f=%d objeto=%d",
                  obj_verts,
                  obj_normals,
                  obj_faces,
                  has_object ? 1 : 0);
  BDROID_CHECK(has_object);
  BDROID_CHECK(obj_verts == 8 && obj_normals == 8 && obj_faces == 6);
#endif

  /* --- primitivas novas (M3.1) --- */
  bdroid_mesh_clear(mesh);
  bdroid_mesh_primitive_grid(mesh, 3, 3, 2.0f);
  int gv = 0, ge = 0, gf = 0;
  bdroid_mesh_counts(mesh, &gv, &ge, &gf);
  BDROID_LOG_INFO("[api] grid: v=%d e=%d f=%d", gv, ge, gf);
  BDROID_CHECK(gv == 16 && gf == 9);

  bdroid_mesh_clear(mesh);
  bdroid_mesh_primitive_monkey(mesh, 2.0f);
  bdroid_mesh_counts(mesh, &gv, &ge, &gf);
  BDROID_LOG_INFO("[api] monkey: v=%d e=%d f=%d", gv, ge, gf);
  BDROID_CHECK(gv > 400 && gf > 400);

  /* --- pivô + escala + rotação --- */
  bdroid_mesh_clear(mesh);
  bdroid_mesh_clear_history(mesh);
  bdroid_mesh_primitive_cube(mesh, 2.0f);
  bdroid_mesh_select_all(mesh, 1);

  float pivot[3] = {9.0f, 9.0f, 9.0f};
  BDROID_CHECK(bdroid_mesh_selection_center(mesh, pivot) == 1);
  BDROID_CHECK(std::fabs(pivot[0]) < 1e-5f && std::fabs(pivot[1]) < 1e-5f &&
               std::fabs(pivot[2]) < 1e-5f);

  BDROID_CHECK(bdroid_mesh_scale_selected(mesh, 0.5f) == 1);
  float bb_min[3], bb_max[3];
  BDROID_CHECK(bdroid_mesh_bounds(mesh, bb_min, bb_max) == 1);
  BDROID_LOG_INFO("[api] scale 0.5: bounds=[%.2f,%.2f,%.2f]..[%.2f,%.2f,%.2f]",
                  bb_min[0], bb_min[1], bb_min[2], bb_max[0], bb_max[1], bb_max[2]);
  BDROID_CHECK(std::fabs(bb_max[0] - 0.5f) < 1e-4f && std::fabs(bb_min[0] + 0.5f) < 1e-4f);

  BDROID_CHECK(bdroid_mesh_rotate_selected(mesh, 0.7853981f /* 45° */, 2) == 1);
  BDROID_CHECK(bdroid_mesh_bounds(mesh, bb_min, bb_max) == 1);
  BDROID_LOG_INFO("[api] rotate 45 z: bounds=[%.2f,%.2f,%.2f]..[%.2f,%.2f,%.2f]",
                  bb_min[0], bb_min[1], bb_min[2], bb_max[0], bb_max[1], bb_max[2]);
  BDROID_CHECK(std::fabs(bb_max[0] - 0.7071f) < 1e-2f);

  /* --- espelhamento (grade 3x3 não tem vértice no plano X=0) --- */
  bdroid_mesh_clear(mesh);
  bdroid_mesh_primitive_grid(mesh, 3, 3, 2.0f);
  bdroid_mesh_select_all(mesh, 1);
  BDROID_CHECK(bdroid_mesh_mirror_selected(mesh, 0, 0.0f) == 1);
  bdroid_mesh_counts(mesh, &gv, &ge, &gf);
  BDROID_LOG_INFO("[api] mirror x: v=%d e=%d f=%d", gv, ge, gf);
  BDROID_CHECK(gv == 32 && gf == 18);

  /* --- solidify --- */
  bdroid_mesh_clear(mesh);
  bdroid_mesh_primitive_cube(mesh, 2.0f);
  bdroid_mesh_select_all(mesh, 1);
  BDROID_CHECK(bdroid_mesh_solidify_selected(mesh, 0.2f) == 1);
  bdroid_mesh_counts(mesh, &gv, &ge, &gf);
  BDROID_LOG_INFO("[api] solidify 0.2: v=%d e=%d f=%d sel=%d",
                  gv, ge, gf, bdroid_mesh_selected_count(mesh));
  BDROID_CHECK(gf == 12 && gv == 16);

  /* --- triangulate --- */
  bdroid_mesh_clear(mesh);
  bdroid_mesh_primitive_grid(mesh, 3, 3, 2.0f);
  bdroid_mesh_select_all(mesh, 1);
  BDROID_CHECK(bdroid_mesh_triangulate_selected(mesh) == 1);
  bdroid_mesh_counts(mesh, &gv, &ge, &gf);
  BDROID_LOG_INFO("[api] triangulate: v=%d e=%d f=%d", gv, ge, gf);
  BDROID_CHECK(gf == 18);

  /* --- wireframe --- */
  bdroid_mesh_clear(mesh);
  bdroid_mesh_primitive_cube(mesh, 2.0f);
  bdroid_mesh_select_all(mesh, 1);
  BDROID_CHECK(bdroid_mesh_wireframe_selected(mesh, 0.05f) == 1);
  bdroid_mesh_counts(mesh, &gv, &ge, &gf);
  BDROID_LOG_INFO("[api] wireframe: v=%d e=%d f=%d", gv, ge, gf);
  BDROID_CHECK(gf > 6 && gv > 8);

  /* --- spin (revolução de uma grade em torno de Z) --- */
  bdroid_mesh_clear(mesh);
  bdroid_mesh_primitive_grid(mesh, 3, 3, 2.0f);
  bdroid_mesh_select_all(mesh, 1);
  BDROID_CHECK(bdroid_mesh_spin_selected(mesh, 6.2831853f, 12, 2) == 1);
  bdroid_mesh_counts(mesh, &gv, &ge, &gf);
  BDROID_LOG_INFO("[api] spin 360: v=%d e=%d f=%d", gv, ge, gf);
  BDROID_CHECK(gf > 9 && gv > 16);

  /* --- flatten (cubo: os vértices devem ficar coplanares) ---
   * O plano de melhor ajuste de um cubo é degenerado, então em vez de olhar
   * para a extensão em Z medimos o quanto a nuvem ficou plana. */
  bdroid_mesh_clear(mesh);
  bdroid_mesh_primitive_cube(mesh, 2.0f);
  bdroid_mesh_select_all(mesh, 1);
  const double ratio_before = planarity_ratio(mesh);
  BDROID_CHECK(bdroid_mesh_flatten_selected(mesh, 1.0f) == 1);
  const double ratio_after = planarity_ratio(mesh);
  BDROID_LOG_INFO("[api] flatten: planarity %.4f -> %.3e", ratio_before, ratio_after);
  BDROID_CHECK(ratio_before > 0.01);
  BDROID_CHECK(ratio_after < 1e-6);

  /* --- loop cut (M3.3) ---
   * Cubo: o anel tem 4 arestas paralelas; o corte cria 4 vértices, 4 arestas
   * novas (a volta) e divide as 4 faces laterais -> 12 v / 20 e / 10 f. */
  bdroid_mesh_clear(mesh);
  bdroid_mesh_clear_history(mesh);
  bdroid_mesh_primitive_cube(mesh, 2.0f);
  float lc_c[3] = {0.0f, 0.0f, 0.0f};
  float lc_n[3] = {0.0f, 0.0f, 0.0f};
  BDROID_CHECK(bdroid_mesh_face_normal(mesh, 0, lc_c, lc_n) == 1);
  BDROID_CHECK(bdroid_mesh_loop_cut(mesh, 0, lc_c, 1) == 1);
  bdroid_mesh_counts(mesh, &gv, &ge, &gf);
  BDROID_LOG_INFO("[api] loop cut cubo: v=%d e=%d f=%d sel=%d",
                  gv,
                  ge,
                  gf,
                  bdroid_mesh_selected_count(mesh));
  BDROID_CHECK(gv == 12 && ge == 20 && gf == 10);
  BDROID_CHECK(bdroid_mesh_selected_count(mesh) >= 1);

  /* Grade 3x3: o anel atravessa as 3 fileiras de faces (4 arestas no total,
   * uma por linha de arestas) e divide as 3 faces -> 20 v / 31 e / 12 f. */
  bdroid_mesh_clear(mesh);
  bdroid_mesh_primitive_grid(mesh, 3, 3, 2.0f);
  BDROID_CHECK(bdroid_mesh_face_normal(mesh, 4, lc_c, lc_n) == 1);
  BDROID_CHECK(bdroid_mesh_loop_cut(mesh, 4, lc_c, 1) == 1);
  bdroid_mesh_counts(mesh, &gv, &ge, &gf);
  BDROID_LOG_INFO("[api] loop cut grade 3x3: v=%d e=%d f=%d", gv, ge, gf);
  BDROID_CHECK(gv == 20 && ge == 31 && gf == 12);

  /* Face que não é quad (n-gon do círculo): cai no corte local da face. */
  bdroid_mesh_clear(mesh);
  bdroid_mesh_primitive_circle(mesh, 3, 1.0f, 1);
  BDROID_CHECK(bdroid_mesh_face_normal(mesh, 0, lc_c, lc_n) == 1);
  BDROID_CHECK(bdroid_mesh_loop_cut(mesh, 0, lc_c, 1) == 1);
  bdroid_mesh_counts(mesh, &gv, &ge, &gf);
  BDROID_LOG_INFO("[api] loop cut n-gon(3): v=%d e=%d f=%d", gv, ge, gf);
  BDROID_CHECK(gv > 3 && gf > 1);

  /* --- exportação STL / GLB e importação OBJ (só no host) --- */
#if !defined(__ANDROID__)
  bdroid_mesh_clear(mesh);
  bdroid_mesh_primitive_cube(mesh, 2.0f);

  const char *stl_path = "bdroid_export_test.stl";
  BDROID_CHECK(bdroid_mesh_export_stl(mesh, stl_path, "teste") == 1);
  {
    std::ifstream stl(stl_path, std::ios::binary | std::ios::ate);
    BDROID_CHECK(stl.good());
    const std::streamoff size = stl.tellg();
    stl.seekg(80, std::ios::beg);
    uint32_t tris = 0;
    stl.read(reinterpret_cast<char *>(&tris), sizeof(tris));
    stl.close();
    std::remove(stl_path);
    BDROID_LOG_INFO("[api] export stl: tris=%u bytes=%lld", tris, (long long)size);
    BDROID_CHECK(tris == 12);
    BDROID_CHECK(size == (std::streamoff)(84 + 50 * 12));
  }

  const char *glb_path = "bdroid_export_test.glb";
  BDROID_CHECK(bdroid_mesh_export_glb(mesh, glb_path, "teste") == 1);
  {
    std::ifstream glb(glb_path, std::ios::binary | std::ios::ate);
    BDROID_CHECK(glb.good());
    const std::streamoff size = glb.tellg();
    glb.seekg(0, std::ios::beg);
    uint32_t header[3] = {0, 0, 0};
    glb.read(reinterpret_cast<char *>(header), sizeof(header));
    uint32_t json_len = 0, json_type = 0;
    glb.read(reinterpret_cast<char *>(&json_len), sizeof(json_len));
    glb.read(reinterpret_cast<char *>(&json_type), sizeof(json_type));
    std::string json(json_len, '\0');
    glb.read(&json[0], (std::streamsize)json_len);
    glb.close();
    std::remove(glb_path);
    BDROID_LOG_INFO("[api] export glb: bytes=%lld magic=%08x v=%u total=%u json=%u",
                    (long long)size,
                    header[0],
                    header[1],
                    header[2],
                    json_len);
    BDROID_CHECK(header[0] == 0x46546C67u);
    BDROID_CHECK(header[1] == 2);
    BDROID_CHECK((std::streamoff)header[2] == size);
    BDROID_CHECK(json_type == 0x4E4F534Au);
    BDROID_CHECK(json.find("\"POSITION\"") != std::string::npos);
    BDROID_CHECK(json.find("\"indices\"") != std::string::npos);
  }

  /* Arestas para o wireframe do viewport: 12 no cubo; buffer curto falha. */
  {
    bdroid_mesh_clear(mesh);
    bdroid_mesh_primitive_cube(mesh, 2.0f);
    float edge_buf[12 * 6];
    BDROID_CHECK(bdroid_mesh_edges(mesh, edge_buf, 11) == -1);
    BDROID_CHECK(bdroid_mesh_edges(mesh, edge_buf, 12) == 12);
    BDROID_LOG_INFO("[api] edges cubo: 12 arestas, primeira=(%.1f,%.1f,%.1f)",
                    (double)edge_buf[0],
                    (double)edge_buf[1],
                    (double)edge_buf[2]);
  }

  /* Exportação só da seleção: uma face do cubo -> 4 v / 1 f / 2 triângulos. */
  {
    bdroid_mesh_clear(mesh);
    bdroid_mesh_primitive_cube(mesh, 2.0f);
    bdroid_mesh_face_select(mesh, 0, 1);
    BDROID_CHECK(bdroid_mesh_selected_count(mesh) == 1);

    const char *sel_obj = "bdroid_export_selected.obj";
    BDROID_CHECK(bdroid_mesh_export_obj_ex(mesh, sel_obj, "sel", 1) == 1);
    int sel_v = 0, sel_f = 0;
    {
      std::ifstream in(sel_obj);
      BDROID_CHECK(in.good());
      std::string line;
      while (std::getline(in, line)) {
        if (line.rfind("v ", 0) == 0) sel_v++;
        else if (line.rfind("f ", 0) == 0) sel_f++;
      }
    }
    std::remove(sel_obj);
    BDROID_LOG_INFO("[api] export selecao obj: v=%d f=%d", sel_v, sel_f);
    BDROID_CHECK(sel_v == 4 && sel_f == 1);

    const char *sel_stl = "bdroid_export_selected.stl";
    BDROID_CHECK(bdroid_mesh_export_stl_ex(mesh, sel_stl, "sel", 1) == 1);
    {
      std::ifstream stl(sel_stl, std::ios::binary);
      BDROID_CHECK(stl.good());
      stl.seekg(80, std::ios::beg);
      uint32_t tris = 0;
      stl.read(reinterpret_cast<char *>(&tris), sizeof(tris));
      stl.close();
      std::remove(sel_stl);
      BDROID_LOG_INFO("[api] export selecao stl: tris=%u", tris);
      BDROID_CHECK(tris == 2);
    }

    const char *sel_glb = "bdroid_export_selected.glb";
    BDROID_CHECK(bdroid_mesh_export_glb_ex(mesh, sel_glb, "sel", 1) == 1);
    {
      std::ifstream glb(sel_glb, std::ios::binary);
      BDROID_CHECK(glb.good());
      uint32_t header[3] = {0, 0, 0};
      glb.read(reinterpret_cast<char *>(header), sizeof(header));
      glb.close();
      std::remove(sel_glb);
      BDROID_CHECK(header[0] == 0x46546C67u);
    }

    /* Sem seleção, a exportação filtrada não gera arquivo nenhum. */
    bdroid_mesh_select_clear(mesh);
    BDROID_CHECK(bdroid_mesh_export_obj_ex(mesh, "bdroid_export_empty.obj", "sel", 1) == 0);
  }

  /* Escala por eixo: só o X dobra, Y e Z ficam como estavam. */
  {
    bdroid_mesh_clear(mesh);
    bdroid_mesh_primitive_cube(mesh, 2.0f);
    bdroid_mesh_select_all(mesh, 1);
    BDROID_CHECK(bdroid_mesh_scale_selected_axis(mesh, 2.0f, 0) == 1);
    float bb_min[3] = {0}, bb_max[3] = {0};
    BDROID_CHECK(bdroid_mesh_bounds(mesh, bb_min, bb_max) == 1);
    BDROID_LOG_INFO("[api] scale eixo x2: bounds=[%.2f,%.2f,%.2f]..[%.2f,%.2f,%.2f]",
                    (double)bb_min[0],
                    (double)bb_min[1],
                    (double)bb_min[2],
                    (double)bb_max[0],
                    (double)bb_max[1],
                    (double)bb_max[2]);
    BDROID_CHECK(std::fabs(bb_max[0] - 2.0f) < 1e-4f);
    BDROID_CHECK(std::fabs(bb_max[1] - 1.0f) < 1e-4f);
    BDROID_CHECK(std::fabs(bb_max[2] - 1.0f) < 1e-4f);
  }

  /* Importação: 5 vértices, 1 quad + 1 triângulo; importa duas vezes para
   * conferir que a geometria é acrescentada, não substituída. */
  const char *obj_in_path = "bdroid_import_test.obj";
  {
    std::ofstream obj_in(obj_in_path);
    obj_in << "# teste de importacao\n"
           << "v -1 -1 0\n"
           << "v  1 -1 0\n"
           << "v  1  1 0\n"
           << "v -1  1 0\n"
           << "v  0  0 1\n"
           << "f 1 2 3 4\n"
           << "f 1/1/1 2/2/2 5/3/3\n";
  }
  bdroid_mesh_clear(mesh);
  BDROID_CHECK(bdroid_mesh_import_obj(mesh, obj_in_path) == 2);
  bdroid_mesh_counts(mesh, &gv, &ge, &gf);
  BDROID_LOG_INFO("[api] import obj: v=%d e=%d f=%d", gv, ge, gf);
  BDROID_CHECK(gv == 5 && gf == 2);
  BDROID_CHECK(bdroid_mesh_import_obj(mesh, obj_in_path) == 2);
  bdroid_mesh_counts(mesh, &gv, &ge, &gf);
  BDROID_CHECK(gv == 10 && gf == 4);
  std::remove(obj_in_path);
#endif

  /* Camada de script (só quando o build tem Python). */
#if BDROID_WITH_PYTHON
  {
    bdroid_mesh_clear(mesh);
    BDROID_CHECK(bdroid_python_available() == 1);
    /* O app no Android passa o diretório da biblioteca padrão; aqui usamos o
     * diretório atual para exercitar o mesmo caminho (PyConfig). */
    BDROID_CHECK(bdroid_python_init(mesh, nullptr) == 1);

    char err[512] = "";
    const char *script =
        "import bdroid\n"
        "bdroid.clear()\n"
        "bdroid.cube(2.0)\n"
        "bdroid.select_all(True)\n"
        "bdroid.scale(2.0, 'X')\n"
        "c = bdroid.counts()\n"
        "print('script v=%d f=%d sel=%d' % (c['verts'], c['faces'], c['selected']))\n"
        "lo, hi = bdroid.bounds()\n"
        "assert abs(hi[0] - 2.0) < 1e-4, hi\n"
        "assert abs(hi[1] - 1.0) < 1e-4, hi\n"
        "assert c['verts'] == 8 and c['faces'] == 6, c\n";
    BDROID_CHECK(bdroid_python_run(script, "cubo.py", err, (int)sizeof(err)) == 1);

    char out[256] = "";
    bdroid_python_output(out, (int)sizeof(out));
    BDROID_LOG_INFO("[py] saida: %s", out[0] != 0 ? out : "(vazia)");
    BDROID_CHECK(std::strstr(out, "script v=8 f=6 sel=6") != nullptr);

    /* O mesmo caminho do botão PY do app: exportar pelo script. */
    const char *py_obj = "bdroid_python_test.obj";
    const char *export_script =
        "import bdroid\n"
        "bdroid.export('bdroid_python_test.obj', 'obj')\n";
    BDROID_CHECK(bdroid_python_run(export_script, "exporta.py", err, (int)sizeof(err)) == 1);
    {
      std::ifstream exported(py_obj);
      BDROID_CHECK(exported.good());
      exported.close();
      std::remove(py_obj);
    }

    /* Exceção do script vira erro de uma linha, sem derrubar o app. */
    err[0] = 0;
    BDROID_CHECK(bdroid_python_run("def (", "quebrado.py", err, (int)sizeof(err)) == 0);
    BDROID_LOG_INFO("[py] erro capturado: %s", err);
    BDROID_CHECK(err[0] != 0);

    bdroid_python_shutdown();
  }
#endif

  bdroid_mesh_free(mesh);
}
