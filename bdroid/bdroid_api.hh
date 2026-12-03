/* SPDX-License-Identifier: GPL-3.0-or-later */
/** \file
 * \ingroup bdroid
 *
 * API C do Bdroid: a malha do app vive em BMesh. Este é o único ponto que o
 * código do app (gameplay/UI/render) usa para falar com o núcleo do Blender.
 *
 * Tudo aqui é C ABI (nomes estáveis, tipos opacos) para sobreviver a mudanças
 * internas do Blender e para poder ser consumido por JNI.
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef struct BdroidMesh BdroidMesh;

/* -------- ciclo de vida -------- */

BdroidMesh *bdroid_mesh_new(void);
void bdroid_mesh_free(BdroidMesh *mesh);
/** Remove toda a geometria, mantendo o objeto. */
void bdroid_mesh_clear(BdroidMesh *mesh);

/* -------- primitivas (operadores bmesh: BMO_op_exec) -------- */
/* Todas acrescentam geometria à malha e devolvem 1 em caso de sucesso. */

int bdroid_mesh_primitive_cube(BdroidMesh *mesh, float size);
int bdroid_mesh_primitive_uvsphere(BdroidMesh *mesh,
                                   int u_segments,
                                   int v_segments,
                                   float radius);
int bdroid_mesh_primitive_icosphere(BdroidMesh *mesh, int subdivisions, float radius);
int bdroid_mesh_primitive_cone(BdroidMesh *mesh,
                               int segments,
                               float radius1,
                               float radius2,
                               float depth);
int bdroid_mesh_primitive_circle(BdroidMesh *mesh,
                                 int segments,
                                 float radius,
                                 int cap_ends);

/* -------- consulta -------- */

/** Preenche as contagens (qualquer ponteiro pode ser nullptr). */
void bdroid_mesh_counts(const BdroidMesh *mesh, int *r_verts, int *r_edges, int *r_faces);

/** Número de triângulos que `bdroid_mesh_triangles` vai escrever. */
int bdroid_mesh_triangle_count(const BdroidMesh *mesh);

/**
 * Tessela todas as faces e escreve `6 * 3` floats por triângulo em `out`
 * (posição xyz + normal xyz, três vértices).
 *
 * \param max_tris: capacidade de `out`, em triângulos.
 * \return número de triângulos escritos, ou -1 se `max_tris` for insuficiente.
 */
int bdroid_mesh_triangles(BdroidMesh *mesh, float *out, int max_tris);

/** Limites da malha (AABB). Devolve 0 se a malha estiver vazia. */
int bdroid_mesh_bounds(const BdroidMesh *mesh, float r_min[3], float r_max[3]);

/* -------- seleção (toque no viewport) -------- */

/**
 * Lança um raio (no espaço local da malha) e devolve o índice da face mais
 * próxima atingida, ou -1.
 *
 * \param r_hit: ponto de impacto (pode ser nullptr).
 * \param r_normal: normal da face atingida (pode ser nullptr).
 */
int bdroid_mesh_pick_face(BdroidMesh *mesh,
                          const float origin[3],
                          const float dir[3],
                          float r_hit[3],
                          float r_normal[3]);

/** Centro e normal de uma face. Devolve 0 se o índice for inválido. */
int bdroid_mesh_face_normal(BdroidMesh *mesh,
                            int face_index,
                            float r_center[3],
                            float r_normal[3]);

/**
 * Escreve os triângulos de uma única face (posição xyz + normal xyz por
 * vértice), para desenhar o destaque da seleção.
 *
 * \return número de triângulos escritos, ou -1 se `max_tris` for insuficiente.
 */
int bdroid_mesh_face_triangles(BdroidMesh *mesh, int face_index, float *out, int max_tris);

/* -------- seleção múltipla persistente (BM_ELEM_SELECT) -------- */

void bdroid_mesh_select_clear(BdroidMesh *mesh);
void bdroid_mesh_select_all(BdroidMesh *mesh, int selected);
int bdroid_mesh_face_select(BdroidMesh *mesh, int face_index, int selected);
int bdroid_mesh_face_is_selected(const BdroidMesh *mesh, int face_index);
int bdroid_mesh_selected_count(const BdroidMesh *mesh);

/**
 * Tessela todas as faces atualmente selecionadas (`BM_ELEM_SELECT`) e escreve
 * `6 * 3` floats por triângulo em `out` (posição + normal da face).
 *
 * \return número de triângulos escritos, ou -1 se `max_tris` for insuficiente.
 */
int bdroid_mesh_selected_triangles(BdroidMesh *mesh, float *out, int max_tris);

/* -------- histórico (undo / redo via snapshots BM_mesh_copy) -------- */

int bdroid_mesh_push_undo(BdroidMesh *mesh);
int bdroid_mesh_undo(BdroidMesh *mesh);
int bdroid_mesh_redo(BdroidMesh *mesh);
int bdroid_mesh_can_undo(const BdroidMesh *mesh);
int bdroid_mesh_can_redo(const BdroidMesh *mesh);
void bdroid_mesh_clear_history(BdroidMesh *mesh);
/** Restaura o snapshot do topo do undo sem removê-lo (útil para preview ao arrastar). */
int bdroid_mesh_restore_undo_peek(BdroidMesh *mesh);

/* -------- ferramentas de modelagem (operadores bmesh) -------- */

/**
 * Extruda uma face ao longo da normal dela (`offset` em unidades locais).
 * É o operador `extrude_face_region` do Blender: a face original vira a tampa
 * móvel e as laterais são criadas automaticamente.
 *
 * \param r_new_face: recebe o índice da nova face (tampa), ou -1.
 * \return 1 em caso de sucesso.
 */
int bdroid_mesh_extrude_face(BdroidMesh *mesh,
                             int face_index,
                             float offset,
                             int *r_new_face);

/** Extruda todas as faces selecionadas ao longo da normal média, atualizando a seleção para a tampa. */
int bdroid_mesh_extrude_selected(BdroidMesh *mesh, float offset);

/** Move os vértices das faces selecionadas ao longo da normal média. */
int bdroid_mesh_move_selected_normal(BdroidMesh *mesh, float offset);

/** Aplica `inset_region` nas faces selecionadas e mantém a seleção nas faces internas resultantes. */
int bdroid_mesh_inset_selected(BdroidMesh *mesh, float thickness, float depth);

/** Aplica `bevel` nas arestas das faces selecionadas. */
int bdroid_mesh_bevel_selected(BdroidMesh *mesh, float offset, int segments);

/** Subdivide as arestas das faces selecionadas (`subdivide_edges` com grid fill). */
int bdroid_mesh_subdivide_selected(BdroidMesh *mesh, int cuts);

/** Suaviza os vértices das faces selecionadas (`smooth_vert`). */
int bdroid_mesh_smooth_selected(BdroidMesh *mesh, float factor);

/** Remove as faces selecionadas (`delete`, contexto `DEL_FACES`). */
int bdroid_mesh_delete_selected(BdroidMesh *mesh);

/* -------- exportação -------- */

/**
 * Exporta a malha inteira para Wavefront OBJ (v, vn e f), sem UVs nem
 * materiais. É o formato que praticamente todo modelador/impressora aceita e
 * não depende de `blenloader`/DNA.
 *
 * \param path: caminho do arquivo a criar/sobrescrever.
 * \param object_name: nome do objeto no OBJ (nullptr ou "" -> "BdroidMesh").
 * \return 1 em caso de sucesso; 0 se a malha estiver vazia ou o arquivo não
 *         puder ser aberto.
 */
int bdroid_mesh_export_obj(const BdroidMesh *mesh, const char *path, const char *object_name);

#ifdef __cplusplus
} /* extern "C" */
#endif
