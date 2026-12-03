/* SPDX-License-Identifier: GPL-3.0-or-later */
/** \file
 * \ingroup bdroid
 *
 * Teste de fumaça da API C do Bdroid (`bdroid_api.hh`): cria primitivas por
 * operador do bmesh, tesselas e confere as contagens. É o mesmo caminho que o
 * app vai usar para desenhar a malha.
 */

#include "bdroid_api.hh"

#include <cmath>
#include <cstdio>
#include <cstdlib>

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

  bdroid_mesh_free(mesh);
}
