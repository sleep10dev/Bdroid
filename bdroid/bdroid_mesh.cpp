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
#include <cfloat>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <vector>

#include "BLI_array.hh"
#include "BLI_math_geom_c.hh"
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
/** \name Exportação
 * \{ */

int bdroid_mesh_export_obj(const BdroidMesh *mesh, const char *path, const char *object_name)
{
  if (path == nullptr) {
    return 0;
  }
  BMesh *bm = const_cast<BMesh *>(mesh->bm);
  if (bm->totvert == 0) {
    return 0;
  }

  /* Normais suaves por vértice (as mesmas usadas no viewport). Sem isso
   * `vn` sairia zerado. */
  BM_mesh_normals_update(bm);
  BM_mesh_elem_index_ensure(bm, BM_VERT);

  std::FILE *file = std::fopen(path, "wb");
  if (file == nullptr) {
    return 0;
  }

  std::fprintf(file, "# Bdroid OBJ export\n");
  std::fprintf(file, "# verts: %d faces: %d\n", bm->totvert, bm->totface);
  std::fprintf(file,
               "o %s\n",
               (object_name != nullptr && object_name[0] != '\0') ? object_name : "BdroidMesh");

  BMIter iter;
  BMVert *v;
  BM_ITER_MESH (v, &iter, bm, BM_VERTS_OF_MESH) {
    std::fprintf(file, "v %.6f %.6f %.6f\n", (double)v->co[0], (double)v->co[1], (double)v->co[2]);
  }
  BM_ITER_MESH (v, &iter, bm, BM_VERTS_OF_MESH) {
    std::fprintf(file, "vn %.6f %.6f %.6f\n", (double)v->no[0], (double)v->no[1], (double)v->no[2]);
  }

  BMFace *f;
  BM_ITER_MESH (f, &iter, bm, BM_FACES_OF_MESH) {
    std::fprintf(file, "f");
    BMLoop *l_first = BM_FACE_FIRST_LOOP(f);
    BMLoop *l_iter = l_first;
    do {
      const int index = BM_elem_index_get(l_iter->v) + 1;
      std::fprintf(file, " %d//%d", index, index);
      l_iter = l_iter->next;
    } while (l_iter != l_first);
    std::fprintf(file, "\n");
  }

  const bool failed = std::ferror(file) != 0;
  std::fclose(file);
  return failed ? 0 : 1;
}

/** \} */
