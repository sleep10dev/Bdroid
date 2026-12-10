/* SPDX-License-Identifier: GPL-3.0-or-later */
/** \file
 * \ingroup bdroid
 *
 * Implementação da API C do Bdroid sobre o bmesh do Blender.
 *
 * Tudo que cria geometria passa por **operadores do bmesh** (`BMO_op_*`), os
 * mesmos que o Blender usa. Assim as primitivas, bevel, extrusão etc. que já
 * existem na árvore ficam disponíveis sem reimplementar nada.
 */

#include "bdroid_api.hh"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "BLI_array.hh"
#include "BLI_math_geom_c.hh"
#include "BLI_math_matrix_c.hh"
#include "BLI_math_rotation_c.hh"
#include "BLI_math_vector.hh"
#include "bmesh.hh"
#include "bmesh_construct.hh"
#include "bmesh_operators.hh"
#include "bmesh_polygon.hh"

using namespace blender;

constexpr size_t kMaxUndoSnapshots = 24;

struct BdroidMesh {
  BMesh *bm;
  std::vector<BMesh *> undo_stack;
  std::vector<BMesh *> redo_stack;
};

/* -------------------------------------------------------------------- */
/** \name Utilidades internas
 * \{ */

namespace {

bool op_run(BMesh *bm, const char *fmt, ...)
{
  BMOperator op;
  va_list args;
  va_start(args, fmt);
  const bool ok = BMO_op_vinitf(bm, &op, BMO_FLAG_DEFAULTS, fmt, args);
  va_end(args);
  if (!ok) {
    return false;
  }
  BMO_op_exec(bm, &op);
  BMO_op_finish(bm, &op);
  return true;
}

/* Matriz identidade no layout column-major usado pelo Blender. */
void matrix_identity(float r_mat[4][4])
{
  for (int i = 0; i < 4; i++) {
    for (int j = 0; j < 4; j++) {
      r_mat[i][j] = (i == j) ? 1.0f : 0.0f;
    }
  }
}

/** Índice da face na tabela de elementos (a tabela precisa estar atualizada). */
int face_index_of(const BMesh *bm, const BMFace *f)
{
  if (f == nullptr) {
    return -1;
  }
  for (int i = 0; i < bm->totface; i++) {
    if (bm->ftable[i] == f) {
      return i;
    }
  }
  return -1;
}

void free_snapshot_stack(std::vector<BMesh *> &stack)
{
  for (BMesh *snap : stack) {
    if (snap != nullptr) {
      BM_mesh_free(snap);
    }
  }
  stack.clear();
}

/** Escreve os triângulos de `f` usando normal da face (flat) ou de vértice (smooth). */
int append_face_triangles(BMFace *f, bool use_vert_normals, float *&out, int remaining_tris)
{
  const int ntri = f->len - 2;
  if (ntri <= 0) {
    return 0;
  }
  if (ntri > remaining_tris) {
    return -1;
  }

  Array<BMLoop *, BM_DEFAULT_NGON_STACK_SIZE> loops(f->len);
  Array<std::array<uint, 3>, BM_DEFAULT_NGON_STACK_SIZE> indices(ntri);
  BM_face_calc_tessellation(f, false, loops.data(), reinterpret_cast<uint(*)[3]>(indices.data()));

  for (int t = 0; t < ntri; t++) {
    for (int k = 0; k < 3; k++) {
      const BMVert *v = loops[indices[t][k]]->v;
      const float *no = use_vert_normals ? v->no : f->no;
      out[0] = v->co[0];
      out[1] = v->co[1];
      out[2] = v->co[2];
      out[3] = no[0];
      out[4] = no[1];
      out[5] = no[2];
      out += 6;
    }
  }
  return ntri;
}

/** Marca faces selecionadas (e opcionalmente arestas/vértices delas) com BM_ELEM_TAG. */
int tag_selected_faces(BMesh *bm, bool include_edges, bool include_verts)
{
  BM_mesh_elem_hflag_disable_all(bm, BM_VERT | BM_EDGE | BM_FACE, BM_ELEM_TAG, false);
  int count = 0;
  BMIter iter;
  BMFace *f;
  BM_ITER_MESH (f, &iter, bm, BM_FACES_OF_MESH) {
    if (!BM_elem_flag_test(f, BM_ELEM_SELECT)) {
      continue;
    }
    count++;
    BM_elem_flag_enable(f, BM_ELEM_TAG);
    if (include_edges || include_verts) {
      BMLoop *l_first = BM_FACE_FIRST_LOOP(f);
      BMLoop *l_iter = l_first;
      do {
        if (include_edges) {
          BM_elem_flag_enable(l_iter->e, BM_ELEM_TAG);
        }
        if (include_verts) {
          BM_elem_flag_enable(l_iter->v, BM_ELEM_TAG);
        }
        l_iter = l_iter->next;
      } while (l_iter != l_first);
    }
  }
  return count;
}

bool compute_selected_avg_normal(BMesh *bm, float r_no[3])
{
  r_no[0] = r_no[1] = r_no[2] = 0.0f;
  int count = 0;
  BMIter iter;
  BMFace *f;
  BM_ITER_MESH (f, &iter, bm, BM_FACES_OF_MESH) {
    if (!BM_elem_flag_test(f, BM_ELEM_SELECT)) {
      continue;
    }
    BM_face_normal_update(f);
    r_no[0] += f->no[0];
    r_no[1] += f->no[1];
    r_no[2] += f->no[2];
    count++;
  }
  if (count == 0) {
    return false;
  }
  const float len = std::sqrt(r_no[0] * r_no[0] + r_no[1] * r_no[1] + r_no[2] * r_no[2]);
  if (len < 1e-8f) {
    r_no[0] = 0.0f;
    r_no[1] = 0.0f;
    r_no[2] = 1.0f;
    return true;
  }
  r_no[0] /= len;
  r_no[1] /= len;
  r_no[2] /= len;
  return true;
}

void select_faces_from_slot(BMesh *bm, BMOpSlot *slots_out, const char *slot_name)
{
  BM_mesh_elem_hflag_disable_all(bm, BM_FACE, BM_ELEM_SELECT, false);
  BMOIter oiter;
  for (BMFace *f = static_cast<BMFace *>(BMO_iter_new(&oiter, slots_out, slot_name, BM_FACE));
       f != nullptr;
       f = static_cast<BMFace *>(BMO_iter_step(&oiter)))
  {
    BM_elem_flag_enable(f, BM_ELEM_SELECT);
  }
}

/** Igual a `select_faces_from_slot`, mas sem limpar a seleção existente. */
void select_faces_from_slot_add(BMesh *bm, BMOpSlot *slots_out, const char *slot_name)
{
  BMOIter oiter;
  for (BMFace *f = static_cast<BMFace *>(BMO_iter_new(&oiter, slots_out, slot_name, BM_FACE));
       f != nullptr;
       f = static_cast<BMFace *>(BMO_iter_step(&oiter)))
  {
    BM_elem_flag_enable(f, BM_ELEM_SELECT);
  }
}

/** Eixo 0/1/2 -> caractere 'X'/'Y'/'Z' usado pelas funções de rotação. */
char axis_char(int axis)
{
  return (axis == 1) ? 'Y' : (axis == 2) ? 'Z' : 'X';
}

/**
 * Itera os triângulos de todas as faces, entregando os três `BMLoop *` de cada
 * um. Centraliza a tesselação usada por STL/GLB (a mesma de `append_face_triangles`).
 */
template<typename Func> void for_each_triangle(BMesh *bm, Func fn)
{
  BMIter iter;
  BMFace *f;
  BM_ITER_MESH (f, &iter, bm, BM_FACES_OF_MESH) {
    if (f->len < 3) {
      continue;
    }
    Array<BMLoop *, BM_DEFAULT_NGON_STACK_SIZE> loops(f->len);
    Array<std::array<uint, 3>, BM_DEFAULT_NGON_STACK_SIZE> indices(f->len - 2);
    BM_face_calc_tessellation(f, false, loops.data(), reinterpret_cast<uint(*)[3]>(indices.data()));
    for (int t = 0; t < f->len - 2; t++) {
      fn(f, loops[indices[t][0]], loops[indices[t][1]], loops[indices[t][2]]);
    }
  }
}

/**
 * Malha pronta para exportação: só os vértices usados pelas faces exportadas,
 * remapeados a partir de zero (o mesmo formato que OBJ/STL/GLB esperam).
 */
struct ExportMesh {
  std::vector<float> verts;                  /* xyz por vértice */
  std::vector<float> normals;                /* normal suave por vértice */
  std::vector<std::vector<uint32_t>> polys;  /* faces originais, na ordem */
  std::vector<std::array<uint32_t, 3>> tris; /* tesselação das faces */
  std::vector<std::array<float, 3>> tri_normals;
  float bb_min[3] = {0.0f, 0.0f, 0.0f};
  float bb_max[3] = {0.0f, 0.0f, 0.0f};

  int vert_count() const
  {
    return (int)(verts.size() / 3);
  }
  int tri_count() const
  {
    return (int)tris.size();
  }
};

/**
 * Monta o `ExportMesh`. Com `selected_only`, só entram as faces marcadas com
 * `BM_ELEM_SELECT`; sem nenhuma, a malha fica vazia e a exportação falha.
 */
bool build_export_mesh(BMesh *bm, bool selected_only, ExportMesh &out)
{
  BM_mesh_normals_update(bm);
  BM_mesh_elem_index_ensure(bm, BM_VERT);

  std::vector<int> remap((size_t)bm->totvert, -1);
  for (int i = 0; i < 3; i++) {
    out.bb_min[i] = 1e30f;
    out.bb_max[i] = -1e30f;
  }

  BMIter iter;
  BMFace *f;
  BM_ITER_MESH (f, &iter, bm, BM_FACES_OF_MESH) {
    if (selected_only && !BM_elem_flag_test(f, BM_ELEM_SELECT)) {
      continue;
    }
    if (f->len < 3) {
      continue;
    }

    std::vector<uint32_t> poly;
    poly.reserve((size_t)f->len);
    BMLoop *l_first = BM_FACE_FIRST_LOOP(f);
    BMLoop *l_iter = l_first;
    do {
      const int vidx = BM_elem_index_get(l_iter->v);
      int &target = remap[(size_t)vidx];
      if (target < 0) {
        target = out.vert_count();
        const BMVert *v = l_iter->v;
        for (int i = 0; i < 3; i++) {
          out.verts.push_back(v->co[i]);
          out.normals.push_back(v->no[i]);
          out.bb_min[i] = std::min(out.bb_min[i], v->co[i]);
          out.bb_max[i] = std::max(out.bb_max[i], v->co[i]);
        }
      }
      poly.push_back((uint32_t)target);
      l_iter = l_iter->next;
    } while (l_iter != l_first);

    Array<BMLoop *, BM_DEFAULT_NGON_STACK_SIZE> loops(f->len);
    Array<std::array<uint, 3>, BM_DEFAULT_NGON_STACK_SIZE> tess(f->len - 2);
    BM_face_calc_tessellation(f, false, loops.data(), reinterpret_cast<uint(*)[3]>(tess.data()));

    for (int t = 0; t < f->len - 2; t++) {
      std::array<uint32_t, 3> tri;
      for (int k = 0; k < 3; k++) {
        tri[(size_t)k] = (uint32_t)remap[(size_t)BM_elem_index_get(loops[tess[(size_t)t][k]]->v)];
      }
      out.tris.push_back(tri);
      out.tri_normals.push_back({f->no[0], f->no[1], f->no[2]});
    }
    out.polys.push_back(std::move(poly));
  }

  return !out.polys.empty();
}

}  // namespace

/** \} */

/* -------------------------------------------------------------------- */
/** \name Ciclo de vida
 * \{ */

BdroidMesh *bdroid_mesh_new(void)
{
  /* `use_toolflags = true` é obrigatório: os operadores do bmesh guardam
   * flags de trabalho em `BMFlagLayer` e as funções `BMO_*_flag_*` acessam
   * `bm->vtoolflagpool` (nulo sem toolflags). É o mesmo modo que o Blender
   * usa na malha de edição. */
  const BMeshCreateParams create_params = {
      .use_toolflags = true,
  };
  BdroidMesh *mesh = new BdroidMesh();
  mesh->bm = BM_mesh_create(&bm_mesh_allocsize_default, &create_params);
  return mesh;
}

void bdroid_mesh_free(BdroidMesh *mesh)
{
  if (mesh == nullptr) {
    return;
  }
  free_snapshot_stack(mesh->undo_stack);
  free_snapshot_stack(mesh->redo_stack);
  BM_mesh_free(mesh->bm);
  delete mesh;
}

void bdroid_mesh_clear(BdroidMesh *mesh)
{
  BM_mesh_clear(mesh->bm);
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Primitivas
 * \{ */

int bdroid_mesh_primitive_cube(BdroidMesh *mesh, float size)
{
  float mat[4][4];
  matrix_identity(mat);
  return op_run(mesh->bm, "create_cube matrix=%m4 size=%f calc_uvs=%b", (float *)mat, (double)size, 0)
             ? 1
             : 0;
}

int bdroid_mesh_primitive_uvsphere(BdroidMesh *mesh,
                                   int u_segments,
                                   int v_segments,
                                   float radius)
{
  float mat[4][4];
  matrix_identity(mat);
  return op_run(mesh->bm,
                "create_uvsphere matrix=%m4 radius=%f u_segments=%i v_segments=%i calc_uvs=%b",
                (float *)mat,
                (double)radius,
                u_segments,
                v_segments,
                0)
             ? 1
             : 0;
}

int bdroid_mesh_primitive_icosphere(BdroidMesh *mesh, int subdivisions, float radius)
{
  float mat[4][4];
  matrix_identity(mat);
  return op_run(mesh->bm,
                "create_icosphere matrix=%m4 radius=%f subdivisions=%i calc_uvs=%b",
                (float *)mat,
                (double)radius,
                subdivisions,
                0)
             ? 1
             : 0;
}

int bdroid_mesh_primitive_cone(BdroidMesh *mesh,
                               int segments,
                               float radius1,
                               float radius2,
                               float depth)
{
  float mat[4][4];
  matrix_identity(mat);
  return op_run(mesh->bm,
                "create_cone matrix=%m4 radius1=%f radius2=%f depth=%f segments=%i cap_ends=%b "
                "cap_tris=%b calc_uvs=%b",
                (float *)mat,
                (double)radius1,
                (double)radius2,
                (double)depth,
                segments,
                1,
                0,
                0)
             ? 1
             : 0;
}

int bdroid_mesh_primitive_circle(BdroidMesh *mesh, int segments, float radius, int cap_ends)
{
  float mat[4][4];
  matrix_identity(mat);
  return op_run(mesh->bm,
                "create_circle matrix=%m4 radius=%f segments=%i cap_ends=%b cap_tris=%b calc_uvs=%b",
                (float *)mat,
                (double)radius,
                segments,
                cap_ends ? 1 : 0,
                0,
                0)
             ? 1
             : 0;
}

int bdroid_mesh_primitive_grid(BdroidMesh *mesh, int x_segments, int y_segments, float size)
{
  float mat[4][4];
  matrix_identity(mat);
  return op_run(mesh->bm,
                "create_grid matrix=%m4 x_segments=%i y_segments=%i size=%f calc_uvs=%b",
                (float *)mat,
                std::max(1, x_segments),
                std::max(1, y_segments),
                (double)size,
                0)
             ? 1
             : 0;
}

int bdroid_mesh_primitive_monkey(BdroidMesh *mesh, float size)
{
  /* O `create_monkey` nasce com ~2 unidades de largura; a matriz de escala
   * deixa o tamanho consistente com as outras primitivas. */
  float mat[4][4];
  unit_m4(mat);
  const float scale = (size > 0.0f) ? size * 0.5f : 1.0f;
  mat[0][0] = scale;
  mat[1][1] = scale;
  mat[2][2] = scale;
  return op_run(
             mesh->bm, "create_monkey matrix=%m4 calc_uvs=%b", (float *)mat, 0)
             ? 1
             : 0;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Consulta e tesselação
 * \{ */

void bdroid_mesh_counts(const BdroidMesh *mesh, int *r_verts, int *r_edges, int *r_faces)
{
  if (r_verts != nullptr) {
    *r_verts = mesh->bm->totvert;
  }
  if (r_edges != nullptr) {
    *r_edges = mesh->bm->totedge;
  }
  if (r_faces != nullptr) {
    *r_faces = mesh->bm->totface;
  }
}

int bdroid_mesh_triangle_count(const BdroidMesh *mesh)
{
  int tris = 0;
  BMIter iter;
  BMFace *f;
  BM_ITER_MESH (f, &iter, const_cast<BMesh *>(mesh->bm), BM_FACES_OF_MESH) {
    tris += f->len - 2;
  }
  return tris;
}

int bdroid_mesh_triangles(BdroidMesh *mesh, float *out, int max_tris)
{
  BMesh *bm = mesh->bm;
  if (bm->totface == 0) {
    return 0;
  }

  /* Normais de vértice/face usadas no sombreamento e na tesselação de n-gons. */
  BM_mesh_normals_update(bm);

  const int needed = bdroid_mesh_triangle_count(mesh);
  if (needed > max_tris) {
    return -1;
  }

  int written = 0;
  BMIter iter;
  BMFace *f;
  BM_ITER_MESH (f, &iter, bm, BM_FACES_OF_MESH) {
    const int ntri = append_face_triangles(f, true, out, max_tris - written);
    if (ntri < 0) {
      return -1;
    }
    written += ntri;
  }
  return written;
}

int bdroid_mesh_bounds(const BdroidMesh *mesh, float r_min[3], float r_max[3])
{
  const BMesh *bm = mesh->bm;
  if (bm->totvert == 0) {
    return 0;
  }

  for (int i = 0; i < 3; i++) {
    r_min[i] = 1e30f;
    r_max[i] = -1e30f;
  }

  BMIter iter;
  BMVert *v;
  BM_ITER_MESH (v, &iter, const_cast<BMesh *>(bm), BM_VERTS_OF_MESH) {
    for (int i = 0; i < 3; i++) {
      if (v->co[i] < r_min[i]) {
        r_min[i] = v->co[i];
      }
      if (v->co[i] > r_max[i]) {
        r_max[i] = v->co[i];
      }
    }
  }
  return 1;
}

int bdroid_mesh_edges(const BdroidMesh *mesh, float *out, int max_edges)
{
  BMesh *bm = const_cast<BMesh *>(mesh->bm);
  if (out == nullptr || max_edges <= 0) {
    return -1;
  }
  if (bm->totedge > max_edges) {
    return -1;
  }

  int written = 0;
  BMIter iter;
  BMEdge *e;
  BM_ITER_MESH (e, &iter, bm, BM_EDGES_OF_MESH) {
    copy_v3_v3(out + 0, e->v1->co);
    copy_v3_v3(out + 3, e->v2->co);
    out += 6;
    written++;
  }
  return written;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Seleção por raio
 * \{ */

int bdroid_mesh_pick_face(BdroidMesh *mesh,
                          const float origin[3],
                          const float dir[3],
                          float r_hit[3],
                          float r_normal[3])
{
  BMesh *bm = mesh->bm;
  if (bm->totface == 0) {
    return -1;
  }

  /* A tesselação de n-gons depende da normal da face. */
  BM_mesh_normals_update(bm);
  BM_mesh_elem_table_ensure(bm, BM_FACE);

  float best_lambda = FLT_MAX;
  int best_face = -1;
  float best_hit[3] = {0.0f, 0.0f, 0.0f};

  for (int fi = 0; fi < bm->totface; fi++) {
    BMFace *f = BM_face_at_index(bm, fi);
    Array<BMLoop *, BM_DEFAULT_NGON_STACK_SIZE> loops(f->len);
    Array<std::array<uint, 3>, BM_DEFAULT_NGON_STACK_SIZE> indices(f->len - 2);
    BM_face_calc_tessellation(f, false, loops.data(), reinterpret_cast<uint(*)[3]>(indices.data()));

    for (int t = 0; t < f->len - 2; t++) {
      const float *v0 = loops[indices[t][0]]->v->co;
      const float *v1 = loops[indices[t][1]]->v->co;
      const float *v2 = loops[indices[t][2]]->v->co;

      float lambda = 0.0f;
      float uv[2];
      if (!isect_ray_tri_v3(origin, dir, v0, v1, v2, &lambda, uv)) {
        continue;
      }
      if (lambda < 0.0f || lambda >= best_lambda) {
        continue;
      }

      best_lambda = lambda;
      best_face = fi;
      for (int i = 0; i < 3; i++) {
        best_hit[i] = origin[i] + dir[i] * lambda;
      }
    }
  }

  if (best_face < 0) {
    return -1;
  }

  if (r_hit != nullptr) {
    copy_v3_v3(r_hit, best_hit);
  }
  if (r_normal != nullptr) {
    copy_v3_v3(r_normal, BM_face_at_index(bm, best_face)->no);
  }
  return best_face;
}

int bdroid_mesh_face_normal(BdroidMesh *mesh,
                            int face_index,
                            float r_center[3],
                            float r_normal[3])
{
  BMesh *bm = mesh->bm;
  if (face_index < 0 || face_index >= bm->totface) {
    return 0;
  }
  BM_mesh_elem_table_ensure(bm, BM_FACE);
  BMFace *f = BM_face_at_index(bm, face_index);
  BM_face_normal_update(f);
  if (r_center != nullptr) {
    BM_face_calc_center_median(f, r_center);
  }
  if (r_normal != nullptr) {
    copy_v3_v3(r_normal, f->no);
  }
  return 1;
}

int bdroid_mesh_face_triangles(BdroidMesh *mesh, int face_index, float *out, int max_tris)
{
  BMesh *bm = mesh->bm;
  if (face_index < 0 || face_index >= bm->totface) {
    return 0;
  }
  BM_mesh_elem_table_ensure(bm, BM_FACE);
  BMFace *f = BM_face_at_index(bm, face_index);
  BM_face_normal_update(f);
  return append_face_triangles(f, false, out, max_tris);
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Seleção múltipla
 * \{ */

void bdroid_mesh_select_clear(BdroidMesh *mesh)
{
  BM_mesh_elem_hflag_disable_all(mesh->bm, BM_VERT | BM_EDGE | BM_FACE, BM_ELEM_SELECT, false);
}

void bdroid_mesh_select_all(BdroidMesh *mesh, int selected)
{
  if (selected) {
    BM_mesh_elem_hflag_enable_all(mesh->bm, BM_FACE, BM_ELEM_SELECT, false);
  } else {
    bdroid_mesh_select_clear(mesh);
  }
}

int bdroid_mesh_face_select(BdroidMesh *mesh, int face_index, int selected)
{
  BMesh *bm = mesh->bm;
  if (face_index < 0 || face_index >= bm->totface) {
    return 0;
  }
  BM_mesh_elem_table_ensure(bm, BM_FACE);
  BMFace *f = BM_face_at_index(bm, face_index);
  BM_elem_flag_set(f, BM_ELEM_SELECT, selected != 0);
  return 1;
}

int bdroid_mesh_face_is_selected(const BdroidMesh *mesh, int face_index)
{
  BMesh *bm = const_cast<BMesh *>(mesh->bm);
  if (face_index < 0 || face_index >= bm->totface) {
    return 0;
  }
  BM_mesh_elem_table_ensure(bm, BM_FACE);
  return BM_elem_flag_test(BM_face_at_index(bm, face_index), BM_ELEM_SELECT) ? 1 : 0;
}

int bdroid_mesh_selected_count(const BdroidMesh *mesh)
{
  int count = 0;
  BMIter iter;
  BMFace *f;
  BM_ITER_MESH (f, &iter, const_cast<BMesh *>(mesh->bm), BM_FACES_OF_MESH) {
    if (BM_elem_flag_test(f, BM_ELEM_SELECT)) {
      count++;
    }
  }
  return count;
}

int bdroid_mesh_selected_triangles(BdroidMesh *mesh, float *out, int max_tris)
{
  BMesh *bm = mesh->bm;
  int written = 0;
  BMIter iter;
  BMFace *f;
  BM_ITER_MESH (f, &iter, bm, BM_FACES_OF_MESH) {
    if (!BM_elem_flag_test(f, BM_ELEM_SELECT)) {
      continue;
    }
    BM_face_normal_update(f);
    const int ntri = append_face_triangles(f, false, out, max_tris - written);
    if (ntri < 0) {
      return -1;
    }
    written += ntri;
  }
  return written;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Histórico (undo / redo)
 * \{ */

int bdroid_mesh_push_undo(BdroidMesh *mesh)
{
  BMesh *snap = BM_mesh_copy(mesh->bm);
  if (snap == nullptr) {
    return 0;
  }
  free_snapshot_stack(mesh->redo_stack);
  if (mesh->undo_stack.size() >= kMaxUndoSnapshots) {
    BM_mesh_free(mesh->undo_stack.front());
    mesh->undo_stack.erase(mesh->undo_stack.begin());
  }
  mesh->undo_stack.push_back(snap);
  return 1;
}

int bdroid_mesh_undo(BdroidMesh *mesh)
{
  if (mesh->undo_stack.empty()) {
    return 0;
  }
  mesh->redo_stack.push_back(mesh->bm);
  mesh->bm = mesh->undo_stack.back();
  mesh->undo_stack.pop_back();
  return 1;
}

int bdroid_mesh_redo(BdroidMesh *mesh)
{
  if (mesh->redo_stack.empty()) {
    return 0;
  }
  mesh->undo_stack.push_back(mesh->bm);
  mesh->bm = mesh->redo_stack.back();
  mesh->redo_stack.pop_back();
  return 1;
}

int bdroid_mesh_can_undo(const BdroidMesh *mesh)
{
  return mesh->undo_stack.empty() ? 0 : 1;
}

int bdroid_mesh_can_redo(const BdroidMesh *mesh)
{
  return mesh->redo_stack.empty() ? 0 : 1;
}

void bdroid_mesh_clear_history(BdroidMesh *mesh)
{
  free_snapshot_stack(mesh->undo_stack);
  free_snapshot_stack(mesh->redo_stack);
}

int bdroid_mesh_restore_undo_peek(BdroidMesh *mesh)
{
  if (mesh->undo_stack.empty()) {
    return 0;
  }
  BMesh *copy = BM_mesh_copy(mesh->undo_stack.back());
  if (copy == nullptr) {
    return 0;
  }
  BM_mesh_free(mesh->bm);
  mesh->bm = copy;
  return 1;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Ferramentas
 * \{ */

int bdroid_mesh_extrude_face(BdroidMesh *mesh,
                             int face_index,
                             float offset,
                             int *r_new_face)
{
  if (r_new_face != nullptr) {
    *r_new_face = -1;
  }

  BMesh *bm = mesh->bm;
  if (face_index < 0 || face_index >= bm->totface) {
    return 0;
  }
  BM_mesh_elem_table_ensure(bm, BM_FACE);
  BMFace *f = BM_face_at_index(bm, face_index);
  BM_face_normal_update(f);
  float no[3];
  copy_v3_v3(no, f->no);

  /* Mesma preparação de `edbm_extrude_ex` (editmesh_extrude.cc): além da
   * face, as bordas dela precisam entrar no slot `geom`, senão o operador não
   * remove a face original e sobra uma face interna. Usamos BM_ELEM_TAG como
   * flag de trabalho e limpamos no fim. */
  BM_elem_flag_enable(f, BM_ELEM_TAG);
  {
    BMLoop *l_first = BM_FACE_FIRST_LOOP(f);
    BMLoop *l_iter = l_first;
    do {
      BM_elem_flag_enable(l_iter->e, BM_ELEM_TAG);
      l_iter = l_iter->next;
    } while (l_iter != l_first);
  }

  BMOperator extop;
  if (!BMO_op_initf(
          bm, &extop, BMO_FLAG_DEFAULTS, "extrude_face_region geom=%hef", (int)BM_ELEM_TAG))
  {
    BM_mesh_elem_hflag_disable_all(bm, BM_EDGE | BM_FACE, BM_ELEM_TAG, false);
    return 0;
  }
  BMO_op_exec(bm, &extop);

  /* A tampa nova é a única face em `geom.out` (no caso de uma face só). */
  BMFace *new_face = nullptr;
  BMOIter oiter;
  for (BMFace *nf = static_cast<BMFace *>(
           BMO_iter_new(&oiter, extop.slots_out, "geom.out", BM_FACE));
       nf != nullptr;
       nf = static_cast<BMFace *>(BMO_iter_step(&oiter)))
  {
    new_face = nf;
  }

  if (offset != 0.0f) {
    const float dvec[3] = {no[0] * offset, no[1] * offset, no[2] * offset};
    BMO_op_callf(bm, BMO_FLAG_DEFAULTS, "translate vec=%v verts=%S", dvec, &extop, "geom.out");
  }

  BMO_op_finish(bm, &extop);

  BM_mesh_elem_hflag_disable_all(bm, BM_EDGE | BM_FACE, BM_ELEM_TAG, false);

  if (new_face != nullptr && r_new_face != nullptr) {
    BM_mesh_elem_table_ensure(bm, BM_FACE);
    *r_new_face = face_index_of(bm, new_face);
  }
  return 1;
}

int bdroid_mesh_extrude_selected(BdroidMesh *mesh, float offset)
{
  BMesh *bm = mesh->bm;
  float avg_no[3];
  if (!compute_selected_avg_normal(bm, avg_no)) {
    return 0;
  }

  tag_selected_faces(bm, true, false);
  BMOperator extop;
  if (!BMO_op_initf(
          bm, &extop, BMO_FLAG_DEFAULTS, "extrude_face_region geom=%hef", (int)BM_ELEM_TAG))
  {
    BM_mesh_elem_hflag_disable_all(bm, BM_EDGE | BM_FACE, BM_ELEM_TAG, false);
    return 0;
  }
  BMO_op_exec(bm, &extop);

  if (offset != 0.0f) {
    const float dvec[3] = {avg_no[0] * offset, avg_no[1] * offset, avg_no[2] * offset};
    BMO_op_callf(bm, BMO_FLAG_DEFAULTS, "translate vec=%v verts=%S", dvec, &extop, "geom.out");
  }

  select_faces_from_slot(bm, extop.slots_out, "geom.out");
  BMO_op_finish(bm, &extop);
  BM_mesh_elem_hflag_disable_all(bm, BM_EDGE | BM_FACE, BM_ELEM_TAG, false);
  return 1;
}

int bdroid_mesh_move_selected_normal(BdroidMesh *mesh, float offset)
{
  BMesh *bm = mesh->bm;
  float avg_no[3];
  if (!compute_selected_avg_normal(bm, avg_no)) {
    return 0;
  }
  if (offset == 0.0f) {
    return 1;
  }

  tag_selected_faces(bm, false, true);
  const float dvec[3] = {avg_no[0] * offset, avg_no[1] * offset, avg_no[2] * offset};
  const bool ok = op_run(bm, "translate vec=%v verts=%hv", dvec, (int)BM_ELEM_TAG);
  BM_mesh_elem_hflag_disable_all(bm, BM_VERT | BM_FACE, BM_ELEM_TAG, false);
  return ok ? 1 : 0;
}

int bdroid_mesh_inset_selected(BdroidMesh *mesh, float thickness, float depth)
{
  BMesh *bm = mesh->bm;
  if (tag_selected_faces(bm, false, false) == 0) {
    return 0;
  }
  const float safe_thickness = std::max(0.0f, thickness);
  const bool ok = op_run(bm,
                         "inset_region faces=%hf thickness=%f depth=%f use_boundary=%b "
                         "use_even_offset=%b use_interpolate=%b use_relative_offset=%b "
                         "use_edge_rail=%b use_outset=%b",
                         (int)BM_ELEM_TAG,
                         (double)safe_thickness,
                         (double)depth,
                         1,
                         1,
                         1,
                         0,
                         0,
                         0);
  BM_mesh_elem_hflag_disable_all(bm, BM_FACE, BM_ELEM_TAG, false);
  return ok ? 1 : 0;
}

int bdroid_mesh_bevel_selected(BdroidMesh *mesh, float offset, int segments)
{
  BMesh *bm = mesh->bm;
  if (offset <= 0.0f) {
    return 0;
  }
  if (tag_selected_faces(bm, true, false) == 0) {
    return 0;
  }
  const int safe_segments = std::max(1, segments);

  BMOperator bop;
  if (!BMO_op_initf(bm,
                    &bop,
                    BMO_FLAG_DEFAULTS,
                    "bevel geom=%he offset=%f offset_type=%i profile_type=%i segments=%i "
                    "profile=%f affect=%i clamp_overlap=%b material=%i loop_slide=%b",
                    (int)BM_ELEM_TAG,
                    (double)offset,
                    0 /* BEVEL_AMT_OFFSET */,
                    0 /* BEVEL_PROFILE_SUPERELLIPSE */,
                    safe_segments,
                    (double)0.5f,
                    1 /* BEVEL_AFFECT_EDGES */,
                    1,
                    -1,
                    1))
  {
    BM_mesh_elem_hflag_disable_all(bm, BM_EDGE | BM_FACE, BM_ELEM_TAG, false);
    return 0;
  }
  BMO_op_exec(bm, &bop);
  select_faces_from_slot(bm, bop.slots_out, "faces.out");
  BMO_op_finish(bm, &bop);
  BM_mesh_elem_hflag_disable_all(bm, BM_VERT | BM_EDGE | BM_FACE, BM_ELEM_TAG, false);
  return 1;
}

int bdroid_mesh_subdivide_selected(BdroidMesh *mesh, int cuts)
{
  BMesh *bm = mesh->bm;
  if (tag_selected_faces(bm, true, false) == 0) {
    return 0;
  }
  const int safe_cuts = std::max(1, cuts);

  BMOperator sop;
  if (!BMO_op_initf(bm,
                    &sop,
                    BMO_FLAG_DEFAULTS,
                    "subdivide_edges edges=%he cuts=%i use_grid_fill=%b use_single_edge=%b",
                    (int)BM_ELEM_TAG,
                    safe_cuts,
                    1,
                    1))
  {
    BM_mesh_elem_hflag_disable_all(bm, BM_EDGE | BM_FACE, BM_ELEM_TAG, false);
    return 0;
  }
  BMO_op_exec(bm, &sop);
  select_faces_from_slot(bm, sop.slots_out, "geom.out");
  BMO_op_finish(bm, &sop);
  BM_mesh_elem_hflag_disable_all(bm, BM_EDGE | BM_FACE, BM_ELEM_TAG, false);
  return 1;
}

namespace {

/**
 * Anel de arestas paralelas à aresta `seed` (o "edge ring" do loop cut):
 * atravessa as faces quádruplas em volta e recolhe a aresta oposta de cada uma.
 * Para no contorno da malha, em faces que não sejam quads e quando o anel fecha.
 */
void collect_edge_ring(BMEdge *seed, std::vector<BMEdge *> &r_ring)
{
  r_ring.clear();
  r_ring.push_back(seed);
  constexpr size_t kMaxRing = 4096;

  auto already_in_ring = [&](const BMEdge *e) {
    return std::find(r_ring.begin(), r_ring.end(), e) != r_ring.end();
  };

  /* Cresce a partir das duas pontas do anel; o limite evita laços patológicos
   * em malhas não-manifold. */
  for (size_t i = 0; i < r_ring.size() && r_ring.size() < kMaxRing; i++) {
    BMEdge *e = r_ring[i];
    if (e->l == nullptr) {
      continue;
    }
    BMLoop *l_first = e->l;
    BMLoop *l = l_first;
    do {
      BMFace *f = l->f;
      if (f != nullptr && f->len == 4) {
        /* Num quad, a aresta oposta está dois passos à frente no loop. */
        BMEdge *opposite = l->next->next->e;
        if (!already_in_ring(opposite)) {
          r_ring.push_back(opposite);
        }
      }
      l = l->radial_next;
    } while (l != l_first);
  }
}

}  // namespace

int bdroid_mesh_loop_cut(BdroidMesh *mesh, int face_index, const float local_point[3], int cuts)
{
  BMesh *bm = mesh->bm;
  BM_mesh_elem_table_ensure(bm, BM_FACE);
  if (face_index < 0 || face_index >= bm->totface) {
    return 0;
  }
  BMFace *f = bm->ftable[face_index];
  if (f == nullptr || f->len < 3) {
    return 0;
  }
  const int safe_cuts = std::clamp(cuts, 1, 32);

  BM_mesh_elem_hflag_disable_all(bm, BM_VERT | BM_EDGE | BM_FACE, BM_ELEM_TAG, false);

  if (f->len != 4) {
    /* Sem anel em triângulos/n-gons: corta a própria face subdividindo as
     * arestas dela (o subdivide com grid fill fecha o padrão). */
    BMLoop *l_first = BM_FACE_FIRST_LOOP(f);
    BMLoop *l = l_first;
    do {
      BM_elem_flag_enable(l->e, BM_ELEM_TAG);
      l = l->next;
    } while (l != l_first);
  }
  else {
    /* A aresta escolhida é a mais próxima do ponto tocado na face. */
    float best_dist = FLT_MAX;
    BMEdge *best_edge = nullptr;
    BMLoop *l_first = BM_FACE_FIRST_LOOP(f);
    BMLoop *l = l_first;
    do {
      const float d = dist_squared_to_line_segment_v3(local_point, l->v->co, l->next->v->co);
      if (d < best_dist) {
        best_dist = d;
        best_edge = l->e;
      }
      l = l->next;
    } while (l != l_first);

    if (best_edge == nullptr) {
      return 0;
    }

    std::vector<BMEdge *> ring;
    collect_edge_ring(best_edge, ring);
    for (BMEdge *e : ring) {
      BM_elem_flag_enable(e, BM_ELEM_TAG);
    }
  }

  BMOperator sop;
  if (!BMO_op_initf(bm,
                    &sop,
                    BMO_FLAG_DEFAULTS,
                    "subdivide_edges edges=%he cuts=%i use_grid_fill=%b use_single_edge=%b",
                    (int)BM_ELEM_TAG,
                    safe_cuts,
                    1,
                    1))
  {
    BM_mesh_elem_hflag_disable_all(bm, BM_VERT | BM_EDGE | BM_FACE, BM_ELEM_TAG, false);
    return 0;
  }
  BMO_op_exec(bm, &sop);
  select_faces_from_slot(bm, sop.slots_out, "geom.out");
  BMO_op_finish(bm, &sop);
  BM_mesh_elem_hflag_disable_all(bm, BM_VERT | BM_EDGE | BM_FACE, BM_ELEM_TAG, false);
  return 1;
}

int bdroid_mesh_smooth_selected(BdroidMesh *mesh, float factor)
{
  BMesh *bm = mesh->bm;
  if (tag_selected_faces(bm, false, true) == 0) {
    return 0;
  }
  const float safe_factor = std::clamp(factor, 0.0f, 1.0f);
  const bool ok = op_run(bm,
                         "smooth_vert verts=%hv factor=%f use_axis_x=%b use_axis_y=%b use_axis_z=%b",
                         (int)BM_ELEM_TAG,
                         (double)safe_factor,
                         1,
                         1,
                         1);
  BM_mesh_elem_hflag_disable_all(bm, BM_VERT | BM_FACE, BM_ELEM_TAG, false);
  return ok ? 1 : 0;
}

int bdroid_mesh_delete_selected(BdroidMesh *mesh)
{
  BMesh *bm = mesh->bm;
  if (tag_selected_faces(bm, false, false) == 0) {
    return 0;
  }
  const bool ok = op_run(bm, "delete geom=%hf context=%i", (int)BM_ELEM_TAG, 5 /* DEL_FACES */);
  BM_mesh_elem_hflag_disable_all(bm, BM_VERT | BM_EDGE | BM_FACE, BM_ELEM_TAG, false);
  if (ok) {
    bdroid_mesh_select_clear(mesh);
  }
  return ok ? 1 : 0;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Pivô e transformações
 * \{ */

int bdroid_mesh_selection_center(const BdroidMesh *mesh, float r_center[3])
{
  BMesh *bm = const_cast<BMesh *>(mesh->bm);
  float sum[3] = {0.0f, 0.0f, 0.0f};
  int count = 0;
  BMIter iter;
  BMFace *f;
  BM_ITER_MESH (f, &iter, bm, BM_FACES_OF_MESH) {
    if (!BM_elem_flag_test(f, BM_ELEM_SELECT)) {
      continue;
    }
    float center[3];
    BM_face_calc_center_median(f, center);
    add_v3_v3(sum, center);
    count++;
  }
  if (count > 0) {
    mul_v3_fl(sum, 1.0f / (float)count);
    copy_v3_v3(r_center, sum);
    return 1;
  }

  float bb_min[3], bb_max[3];
  if (bdroid_mesh_bounds(mesh, bb_min, bb_max)) {
    for (int i = 0; i < 3; i++) {
      r_center[i] = (bb_min[i] + bb_max[i]) * 0.5f;
    }
  }
  else {
    zero_v3(r_center);
  }
  return 0;
}

int bdroid_mesh_rotate_selected(BdroidMesh *mesh, float angle_rad, int axis)
{
  BMesh *bm = mesh->bm;
  float cent[3];
  if (bdroid_mesh_selection_center(mesh, cent) == 0) {
    return 0;
  }
  if (tag_selected_faces(bm, false, true) == 0) {
    return 0;
  }

  float mat[4][4], space[4][4];
  axis_angle_to_mat4_single(mat, axis_char(axis), angle_rad);
  unit_m4(space);

  const bool ok = op_run(bm,
                         "rotate cent=%v matrix=%m4 verts=%hv space=%m4 use_shapekey=%b",
                         cent,
                         (float *)mat,
                         (int)BM_ELEM_TAG,
                         (float *)space,
                         0);
  BM_mesh_elem_hflag_disable_all(bm, BM_VERT, BM_ELEM_TAG, false);
  return ok ? 1 : 0;
}

int bdroid_mesh_scale_selected(BdroidMesh *mesh, float factor)
{
  BMesh *bm = mesh->bm;
  if (!(factor > 0.0f) || !std::isfinite(factor)) {
    return 0;
  }
  float cent[3];
  if (bdroid_mesh_selection_center(mesh, cent) == 0) {
    return 0;
  }
  if (tag_selected_faces(bm, false, true) == 0) {
    return 0;
  }

  /* T(cent) * S * T(-cent), sem precisar de matrizes temporárias: a translação
   * já embute o pivô. */
  float mat[4][4], space[4][4];
  unit_m4(mat);
  unit_m4(space);
  mat[0][0] = mat[1][1] = mat[2][2] = factor;
  mat[3][0] = cent[0] * (1.0f - factor);
  mat[3][1] = cent[1] * (1.0f - factor);
  mat[3][2] = cent[2] * (1.0f - factor);

  const bool ok = op_run(bm,
                         "transform matrix=%m4 verts=%hv space=%m4 use_shapekey=%b",
                         (float *)mat,
                         (int)BM_ELEM_TAG,
                         (float *)space,
                         0);
  BM_mesh_elem_hflag_disable_all(bm, BM_VERT, BM_ELEM_TAG, false);
  return ok ? 1 : 0;
}

int bdroid_mesh_scale_selected_axis(BdroidMesh *mesh, float factor, int axis)
{
  BMesh *bm = mesh->bm;
  if (!(factor > 0.0f) || !std::isfinite(factor)) {
    return 0;
  }
  const int safe_axis = std::clamp(axis, 0, 2);
  float cent[3];
  if (bdroid_mesh_selection_center(mesh, cent) == 0) {
    return 0;
  }
  if (tag_selected_faces(bm, false, true) == 0) {
    return 0;
  }

  float mat[4][4], space[4][4];
  unit_m4(mat);
  unit_m4(space);
  mat[safe_axis][safe_axis] = factor;
  mat[3][safe_axis] = cent[safe_axis] * (1.0f - factor);

  const bool ok = op_run(bm,
                         "transform matrix=%m4 verts=%hv space=%m4 use_shapekey=%b",
                         (float *)mat,
                         (int)BM_ELEM_TAG,
                         (float *)space,
                         0);
  BM_mesh_elem_hflag_disable_all(bm, BM_VERT, BM_ELEM_TAG, false);
  return ok ? 1 : 0;
}

int bdroid_mesh_mirror_selected(BdroidMesh *mesh, int axis, float merge_dist)
{
  BMesh *bm = mesh->bm;
  if (tag_selected_faces(bm, true, true) == 0) {
    return 0;
  }

  float mat[4][4];
  unit_m4(mat);

  BMOperator op;
  if (!BMO_op_initf(bm,
                    &op,
                    BMO_FLAG_DEFAULTS,
                    "mirror geom=%hef matrix=%m4 merge_dist=%f axis=%i mirror_u=%b "
                    "mirror_v=%b mirror_udim=%b use_shapekey=%b",
                    (int)BM_ELEM_TAG,
                    (float *)mat,
                    (double)std::max(0.0f, merge_dist),
                    axis,
                    0,
                    0,
                    0,
                    0))
  {
    BM_mesh_elem_hflag_disable_all(bm, BM_VERT | BM_EDGE | BM_FACE, BM_ELEM_TAG, false);
    return 0;
  }
  BMO_op_exec(bm, &op);
  select_faces_from_slot(bm, op.slots_out, "geom.out");
  BMO_op_finish(bm, &op);
  BM_mesh_elem_hflag_disable_all(bm, BM_VERT | BM_EDGE | BM_FACE, BM_ELEM_TAG, false);
  return 1;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Ferramentas adicionais
 * \{ */

int bdroid_mesh_solidify_selected(BdroidMesh *mesh, float thickness)
{
  BMesh *bm = mesh->bm;
  if (thickness == 0.0f) {
    return 0;
  }
  if (tag_selected_faces(bm, false, false) == 0) {
    return 0;
  }

  BMOperator op;
  if (!BMO_op_initf(
          bm, &op, BMO_FLAG_DEFAULTS, "solidify geom=%hf thickness=%f", (int)BM_ELEM_TAG, (double)thickness))
  {
    BM_mesh_elem_hflag_disable_all(bm, BM_FACE, BM_ELEM_TAG, false);
    return 0;
  }
  BMO_op_exec(bm, &op);
  /* A casca nova entra na seleção, junto com a região original. */
  select_faces_from_slot_add(bm, op.slots_out, "geom.out");
  BMO_op_finish(bm, &op);
  BM_mesh_elem_hflag_disable_all(bm, BM_FACE, BM_ELEM_TAG, false);
  return 1;
}

int bdroid_mesh_triangulate_selected(BdroidMesh *mesh)
{
  BMesh *bm = mesh->bm;
  if (tag_selected_faces(bm, false, false) == 0) {
    return 0;
  }

  BMOperator op;
  if (!BMO_op_initf(bm,
                    &op,
                    BMO_FLAG_DEFAULTS,
                    "triangulate faces=%hf quad_method=%i ngon_method=%i",
                    (int)BM_ELEM_TAG,
                    0 /* MOD_TRIANGULATE_QUAD_BEAUTY */,
                    0 /* MOD_TRIANGULATE_NGON_BEAUTY */))
  {
    BM_mesh_elem_hflag_disable_all(bm, BM_FACE, BM_ELEM_TAG, false);
    return 0;
  }
  BMO_op_exec(bm, &op);
  select_faces_from_slot(bm, op.slots_out, "faces.out");
  BMO_op_finish(bm, &op);
  BM_mesh_elem_hflag_disable_all(bm, BM_FACE, BM_ELEM_TAG, false);
  return 1;
}

int bdroid_mesh_wireframe_selected(BdroidMesh *mesh, float thickness)
{
  BMesh *bm = mesh->bm;
  if (thickness <= 0.0f) {
    return 0;
  }
  if (tag_selected_faces(bm, false, false) == 0) {
    return 0;
  }

  BMOperator op;
  if (!BMO_op_initf(bm,
                    &op,
                    BMO_FLAG_DEFAULTS,
                    "wireframe faces=%hf thickness=%f offset=%f use_replace=%b "
                    "use_boundary=%b use_even_offset=%b use_crease=%b crease_weight=%f "
                    "use_relative_offset=%b material_offset=%i",
                    (int)BM_ELEM_TAG,
                    (double)thickness,
                    (double)0.0f,
                    1,
                    1,
                    1,
                    0,
                    (double)0.0f,
                    0,
                    0))
  {
    BM_mesh_elem_hflag_disable_all(bm, BM_FACE, BM_ELEM_TAG, false);
    return 0;
  }
  BMO_op_exec(bm, &op);
  select_faces_from_slot(bm, op.slots_out, "faces.out");
  BMO_op_finish(bm, &op);
  BM_mesh_elem_hflag_disable_all(bm, BM_FACE, BM_ELEM_TAG, false);
  return 1;
}

int bdroid_mesh_spin_selected(BdroidMesh *mesh, float angle_rad, int steps, int axis)
{
  BMesh *bm = mesh->bm;
  float cent[3];
  if (bdroid_mesh_selection_center(mesh, cent) == 0) {
    return 0;
  }
  if (tag_selected_faces(bm, true, true) == 0) {
    return 0;
  }

  const int safe_steps = std::max(2, steps);
  float axis_vec[3] = {0.0f, 0.0f, 0.0f};
  axis_vec[std::clamp(axis, 0, 2)] = 1.0f;
  const float dvec[3] = {0.0f, 0.0f, 0.0f};
  const bool full_turn = std::fabs(std::fabs(angle_rad) - 6.28318530718f) < 1e-3f;

  BMOperator op;
  if (!BMO_op_initf(bm,
                    &op,
                    BMO_FLAG_DEFAULTS,
                    "spin geom=%hef cent=%v axis=%v dvec=%v angle=%f steps=%i "
                    "use_merge=%b use_normal_flip=%b use_duplicate=%b",
                    (int)BM_ELEM_TAG,
                    cent,
                    axis_vec,
                    dvec,
                    (double)angle_rad,
                    safe_steps,
                    full_turn ? 1 : 0,
                    0,
                    0))
  {
    BM_mesh_elem_hflag_disable_all(bm, BM_VERT | BM_EDGE | BM_FACE, BM_ELEM_TAG, false);
    return 0;
  }
  BMO_op_exec(bm, &op);
  select_faces_from_slot(bm, op.slots_out, "geom_last.out");
  BMO_op_finish(bm, &op);
  BM_mesh_elem_hflag_disable_all(bm, BM_VERT | BM_EDGE | BM_FACE, BM_ELEM_TAG, false);
  return 1;
}

int bdroid_mesh_flatten_selected(BdroidMesh *mesh, float factor)
{
  BMesh *bm = mesh->bm;
  if (tag_selected_faces(bm, true, false) == 0) {
    return 0;
  }
  const float safe_factor = std::clamp(factor, 0.0f, 1.0f);
  const float view_normal[3] = {0.0f, 0.0f, 1.0f};
  const bool ok = op_run(bm,
                         "flatten geom=%hef factor=%f method=%i view_normal=%v "
                         "lock_x=%b lock_y=%b lock_z=%b",
                         (int)BM_ELEM_TAG,
                         (double)safe_factor,
                         0 /* FLATTEN_BEST_FIT */,
                         view_normal,
                         0,
                         0,
                         0);
  BM_mesh_elem_hflag_disable_all(bm, BM_EDGE | BM_FACE, BM_ELEM_TAG, false);
  return ok ? 1 : 0;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Exportação
 * \{ */

/** Escreve o `ExportMesh` em Wavefront OBJ (v, vn e f com índices 1-based). */
static int write_obj(const ExportMesh &em, const char *path, const char *object_name)
{
  std::FILE *file = std::fopen(path, "wb");
  if (file == nullptr) {
    return 0;
  }

  std::fprintf(file, "# Bdroid OBJ export\n");
  std::fprintf(file, "# verts: %d faces: %d\n", em.vert_count(), (int)em.polys.size());
  std::fprintf(file,
               "o %s\n",
               (object_name != nullptr && object_name[0] != '\0') ? object_name : "BdroidMesh");

  for (int i = 0; i < em.vert_count(); i++) {
    std::fprintf(file,
                 "v %.6f %.6f %.6f\n",
                 (double)em.verts[(size_t)i * 3 + 0],
                 (double)em.verts[(size_t)i * 3 + 1],
                 (double)em.verts[(size_t)i * 3 + 2]);
  }
  for (int i = 0; i < em.vert_count(); i++) {
    std::fprintf(file,
                 "vn %.6f %.6f %.6f\n",
                 (double)em.normals[(size_t)i * 3 + 0],
                 (double)em.normals[(size_t)i * 3 + 1],
                 (double)em.normals[(size_t)i * 3 + 2]);
  }
  for (const std::vector<uint32_t> &poly : em.polys) {
    std::fprintf(file, "f");
    for (uint32_t v : poly) {
      const int index = (int)v + 1;
      std::fprintf(file, " %d//%d", index, index);
    }
    std::fprintf(file, "\n");
  }

  const bool failed = std::ferror(file) != 0;
  std::fclose(file);
  return failed ? 0 : 1;
}

/** Escreve o `ExportMesh` em STL binário (triângulos com normal da face). */
static int write_stl(const ExportMesh &em, const char *path, const char *solid_name)
{
  if (em.tris.empty()) {
    return 0;
  }

  std::FILE *file = std::fopen(path, "wb");
  if (file == nullptr) {
    return 0;
  }

  /* Cabeçalho de 80 bytes + contagem de triângulos (uint32 LE). Cada triângulo
   * ocupa 50 bytes: normal (3f), 3 vértices (9f) e atributo (uint16). */
  char header[80];
  std::memset(header, 0, sizeof(header));
  std::snprintf(header,
                sizeof(header),
                "Bdroid binary STL - %s",
                (solid_name != nullptr && solid_name[0] != '\0') ? solid_name : "BdroidMesh");
  const uint32_t tri_count = (uint32_t)em.tris.size();
  std::fwrite(header, 1, sizeof(header), file);
  std::fwrite(&tri_count, sizeof(tri_count), 1, file);

  const uint16_t attribute = 0;
  for (size_t t = 0; t < em.tris.size(); t++) {
    std::fwrite(em.tri_normals[t].data(), sizeof(float), 3, file);
    for (int k = 0; k < 3; k++) {
      std::fwrite(&em.verts[(size_t)em.tris[t][(size_t)k] * 3], sizeof(float), 3, file);
    }
    std::fwrite(&attribute, sizeof(attribute), 1, file);
  }

  const bool failed = std::ferror(file) != 0;
  std::fclose(file);
  return failed ? 0 : 1;
}

/** Escreve o `ExportMesh` em glTF 2.0 binário (`.glb`). */
static int write_glb(const ExportMesh &em, const char *path, const char *name)
{
  const int vert_count = em.vert_count();
  if (vert_count == 0 || em.tris.empty()) {
    return 0;
  }

  const size_t pos_bytes = em.verts.size() * sizeof(float);
  const size_t nrm_bytes = em.normals.size() * sizeof(float);
  const size_t idx_bytes = em.tris.size() * 3 * sizeof(uint32_t);
  const size_t bin_bytes = pos_bytes + nrm_bytes + idx_bytes;

  char object_name[64];
  std::snprintf(object_name,
                sizeof(object_name),
                "%s",
                (name != nullptr && name[0] != '\0') ? name : "BdroidMesh");

  char json[2048];
  const int json_len = std::snprintf(
      json,
      sizeof(json),
      "{\"asset\":{\"version\":\"2.0\",\"generator\":\"Bdroid\"},"
      "\"scene\":0,\"scenes\":[{\"nodes\":[0]}],"
      "\"nodes\":[{\"mesh\":0,\"name\":\"%s\"}],"
      "\"meshes\":[{\"name\":\"%s\",\"primitives\":[{\"attributes\":{\"POSITION\":0,"
      "\"NORMAL\":1},\"indices\":2,\"mode\":4}]}],"
      "\"buffers\":[{\"byteLength\":%zu}],"
      "\"bufferViews\":["
      "{\"buffer\":0,\"byteOffset\":0,\"byteLength\":%zu,\"target\":34962},"
      "{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu,\"target\":34962},"
      "{\"buffer\":0,\"byteOffset\":%zu,\"byteLength\":%zu,\"target\":34963}],"
      "\"accessors\":["
      "{\"bufferView\":0,\"componentType\":5126,\"count\":%d,\"type\":\"VEC3\","
      "\"min\":[%.6f,%.6f,%.6f],\"max\":[%.6f,%.6f,%.6f]},"
      "{\"bufferView\":1,\"componentType\":5126,\"count\":%d,\"type\":\"VEC3\"},"
      "{\"bufferView\":2,\"componentType\":5125,\"count\":%d,\"type\":\"SCALAR\"}]}",
      object_name,
      object_name,
      bin_bytes,
      pos_bytes,
      pos_bytes,
      nrm_bytes,
      pos_bytes + nrm_bytes,
      idx_bytes,
      vert_count,
      (double)em.bb_min[0],
      (double)em.bb_min[1],
      (double)em.bb_min[2],
      (double)em.bb_max[0],
      (double)em.bb_max[1],
      (double)em.bb_max[2],
      vert_count,
      (int)(em.tris.size() * 3));
  if (json_len <= 0 || json_len >= (int)sizeof(json)) {
    return 0;
  }

  /* Os chunks do GLB são alinhados em 4 bytes: o JSON completa com espaços e o
   * BIN já nasce alinhado (floats e uint32). */
  const uint32_t json_chunk = (uint32_t)((json_len + 3) & ~3);
  const uint32_t bin_chunk = (uint32_t)bin_bytes;
  const uint32_t total = 12 + 8 + json_chunk + 8 + bin_chunk;

  std::FILE *file = std::fopen(path, "wb");
  if (file == nullptr) {
    return 0;
  }

  /* Android arm64/x86_64 e Windows são little-endian, o que o GLB exige. */
  const uint32_t magic = 0x46546C67u; /* "glTF" */
  const uint32_t version = 2;
  const uint32_t json_type = 0x4E4F534Au; /* "JSON" */
  const uint32_t bin_type = 0x004E4942u;  /* "BIN\0" */
  std::fwrite(&magic, 4, 1, file);
  std::fwrite(&version, 4, 1, file);
  std::fwrite(&total, 4, 1, file);
  std::fwrite(&json_chunk, 4, 1, file);
  std::fwrite(&json_type, 4, 1, file);
  std::fwrite(json, 1, (size_t)json_len, file);
  for (uint32_t i = (uint32_t)json_len; i < json_chunk; i++) {
    std::fputc(' ', file);
  }
  std::fwrite(&bin_chunk, 4, 1, file);
  std::fwrite(&bin_type, 4, 1, file);
  std::fwrite(em.verts.data(), 1, pos_bytes, file);
  std::fwrite(em.normals.data(), 1, nrm_bytes, file);
  for (const std::array<uint32_t, 3> &tri : em.tris) {
    std::fwrite(tri.data(), sizeof(uint32_t), 3, file);
  }

  const bool failed = std::ferror(file) != 0;
  std::fclose(file);
  return failed ? 0 : 1;
}

int bdroid_mesh_export_obj_ex(const BdroidMesh *mesh,
                              const char *path,
                              const char *object_name,
                              int selected_only)
{
  if (mesh == nullptr || path == nullptr) {
    return 0;
  }
  BMesh *bm = const_cast<BMesh *>(mesh->bm);
  if (bm->totface == 0) {
    return 0;
  }

  ExportMesh em;
  if (!build_export_mesh(bm, selected_only != 0, em)) {
    return 0;
  }
  return write_obj(em, path, object_name);
}

int bdroid_mesh_export_stl_ex(const BdroidMesh *mesh,
                              const char *path,
                              const char *solid_name,
                              int selected_only)
{
  if (mesh == nullptr || path == nullptr) {
    return 0;
  }
  BMesh *bm = const_cast<BMesh *>(mesh->bm);
  if (bm->totface == 0) {
    return 0;
  }

  ExportMesh em;
  if (!build_export_mesh(bm, selected_only != 0, em)) {
    return 0;
  }
  return write_stl(em, path, solid_name);
}

int bdroid_mesh_export_glb_ex(const BdroidMesh *mesh,
                              const char *path,
                              const char *name,
                              int selected_only)
{
  if (mesh == nullptr || path == nullptr) {
    return 0;
  }
  BMesh *bm = const_cast<BMesh *>(mesh->bm);
  if (bm->totvert == 0 || bm->totface == 0) {
    return 0;
  }

  ExportMesh em;
  if (!build_export_mesh(bm, selected_only != 0, em)) {
    return 0;
  }
  return write_glb(em, path, name);
}

int bdroid_mesh_export_obj(const BdroidMesh *mesh, const char *path, const char *object_name)
{
  return bdroid_mesh_export_obj_ex(mesh, path, object_name, 0);
}

int bdroid_mesh_export_stl(const BdroidMesh *mesh, const char *path, const char *solid_name)
{
  return bdroid_mesh_export_stl_ex(mesh, path, solid_name, 0);
}

int bdroid_mesh_export_glb(const BdroidMesh *mesh, const char *path, const char *name)
{
  return bdroid_mesh_export_glb_ex(mesh, path, name, 0);
}

int bdroid_mesh_import_obj(BdroidMesh *mesh, const char *path)
{
  if (path == nullptr) {
    return 0;
  }
  std::FILE *file = std::fopen(path, "rb");
  if (file == nullptr) {
    return 0;
  }

  BMesh *bm = mesh->bm;
  std::vector<BMVert *> verts;
  std::vector<BMVert *> face_verts;
  int imported_faces = 0;

  char line[1024];
  while (std::fgets(line, sizeof(line), file) != nullptr) {
    char *p = line;
    while (*p == ' ' || *p == '\t') {
      p++;
    }

    if (p[0] == 'v' && (p[1] == ' ' || p[1] == '\t')) {
      double x = 0.0, y = 0.0, z = 0.0;
      if (std::sscanf(p + 1, "%lf %lf %lf", &x, &y, &z) == 3) {
        const float co[3] = {(float)x, (float)y, (float)z};
        verts.push_back(BM_vert_create(bm, co, nullptr, BM_CREATE_NOP));
      }
      continue;
    }

    if (p[0] == 'f' && (p[1] == ' ' || p[1] == '\t')) {
      face_verts.clear();
      char *tok = p + 1;
      const int available = (int)verts.size();
      while (*tok != '\0') {
        while (*tok == ' ' || *tok == '\t' || *tok == '\r' || *tok == '\n') {
          tok++;
        }
        if (*tok == '\0') {
          break;
        }
        char *end = nullptr;
        const long index = std::strtol(tok, &end, 10);
        if (end == tok) {
          break;
        }
        while (*end != '\0' && *end != ' ' && *end != '\t' && *end != '\r' && *end != '\n') {
          end++;
        }
        /* OBJ é 1-based; índices negativos contam a partir do fim. */
        const long resolved = (index > 0) ? (index - 1) : (long)available + index;
        if (resolved >= 0 && resolved < (long)available) {
          BMVert *v = verts[(size_t)resolved];
          if (face_verts.empty() || face_verts.back() != v) {
            face_verts.push_back(v);
          }
        }
        tok = end;
      }

      if (face_verts.size() >= 3) {
        if (BM_face_create_verts(
                bm, face_verts.data(), (int)face_verts.size(), nullptr, BM_CREATE_NOP, true) !=
            nullptr)
        {
          imported_faces++;
        }
      }
    }
  }
  std::fclose(file);

  if (imported_faces == 0) {
    /* Arquivo sem faces válidas: não deixa vértices soltos para trás. */
    for (BMVert *v : verts) {
      BM_vert_kill(bm, v);
    }
    return 0;
  }

  BM_mesh_normals_update(bm);
  return imported_faces;
}

/** \} */
