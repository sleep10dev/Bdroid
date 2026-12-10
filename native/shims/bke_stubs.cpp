/* SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Implementações mínimas para o link do núcleo do Bdroid.
 *
 * Todas as funções abaixo pertencem a subsistemas que o Bdroid não usa
 * (multires, curvas, skinning/vertex groups, tradução). Elas só aparecem
 * porque `customdata.cc` guarda as funções de leitura/escrita de cada camada
 * numa tabela — e a tabela é referenciada por código que sobrevive ao GC.
 * Em vez de arrastar `multires.cc`, `curve.cc` e `deform.cc` (que dependem de
 * Mesh/DNA/depsgraph), fornecemos versões pequenas e honestas:
 *  - o bezier é a implementação real (matemática pura, 20 linhas);
 *  - o resto é no-op documentado, pois essas camadas nunca existem aqui.
 */

#include <cmath>

#include "MEM_guardedalloc.h"

#include "BLI_math_base.hh"
#include "BLI_string_ref.hh"
#include "BLI_utildefines.hh"

#include "BLT_translation.hh"

#include "BKE_curve.hh"
#include "BKE_deform.hh"
#include "BKE_mesh.h"
#include "BKE_multires.hh"

namespace blender {

/* -------------------------------------------------------------------- */
/** \name Multires
 * O Bdroid não tem multires: essas camadas nunca são criadas.
 * \{ */

int multires_mdisp_corners(const MDisps *s)
{
  /* Mesmo cálculo do original, mas sem depender de DNA do objeto. */
  int lvl = 13;
  while (lvl > 0) {
    const int side = (1 << (lvl - 1)) + 1;
    if ((s->totdisp % (side * side)) == 0) {
      return side;
    }
    lvl--;
  }
  return 0;
}

void old_mdisps_bilinear(float out[3], float (*disps)[3], const int st, float u, float v)
{
  /* Sem multires não há deslocamentos para interpolar. */
  (void)disps;
  (void)st;
  (void)u;
  (void)v;
  out[0] = out[1] = out[2] = 0.0f;
}

void BKE_mesh_mdisp_flip(MDisps *md, bool use_loop_mdisp_flip)
{
  (void)md;
  (void)use_loop_mdisp_flip;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Curvas
 * Implementação real (usada por `bmo_subdivide_edgering`).
 * \{ */

void BKE_curve_forward_diff_bezier(
    float q0, float q1, float q2, float q3, float *p, int it, int stride)
{
  float rt0, rt1, rt2, rt3, f;
  int a;

  f = float(it);
  rt0 = q0;
  rt1 = 3.0f * (q1 - q0) / f;
  f *= f;
  rt2 = 3.0f * (q0 - 2.0f * q1 + q2) / f;
  f *= it;
  rt3 = (q3 - q0 + 3.0f * (q1 - q2)) / f;

  q0 = rt0;
  q1 = rt1 + rt2 + rt3;
  q2 = 2 * rt2 + 6 * rt3;
  q3 = 6 * rt3;

  for (a = 0; a <= it; a++) {
    *p = q0;
    p = static_cast<float *>(POINTER_OFFSET(p, stride));
    q0 += q1;
    q1 += q2;
    q2 += q3;
  }
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Vertex groups / skinning
 * Camadas MDeformVert não existem no Bdroid; salvar/carregar .blend também não.
 * \{ */

float BKE_defvert_find_weight(const MDeformVert *dvert, int defgroup)
{
  (void)dvert;
  (void)defgroup;
  /* Sem grupos de vértices, todo peso é zero. */
  return 0.0f;
}

void BKE_defvert_blend_write(BlendWriter *writer, int count, const MDeformVert *dvlist)
{
  (void)writer;
  (void)count;
  (void)dvlist;
}

void BKE_defvert_blend_read(BlendDataReader *reader, int count, MDeformVert *mdverts)
{
  (void)reader;
  (void)count;
  (void)mdverts;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Tradução
 * Sem catálogo de tradução: devolve o texto original (mesmo nome dos dados).
 * \{ */

const char *BLT_translate_do_new_dataname(const char *msgctxt, const char *msgid)
{
  (void)msgctxt;
  return msgid;
}

StringRef BLT_translate_do_new_dataname(StringRef msgctxt, StringRef msgid)
{
  (void)msgctxt;
  return msgid;
}

/** \} */

}  // namespace blender
