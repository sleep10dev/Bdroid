/* SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Substituto de blender/source/blender/bmesh/operators/bmo_mesh_convert.cc.
 *
 * Os operadores originais convertem entre #Mesh (DNA) e #BMesh, o que exige
 * depsgraph, Main e o sistema de atributos completo. No Bdroid a malha vive
 * em bmesh e a conversão para Mesh só fará sentido quando existir salvamento
 * (.blend), então por ora os operadores apenas falham de forma explícita em
 * vez de arrastar meio Blender para o link.
 */

#include "bmesh.hh"
#include "intern/bmesh_operators_private.hh"

namespace blender {

static void bdroid_convert_unavailable(BMesh *bm, BMOperator *op)
{
  BMO_error_raise(bm,
                  op,
                  BMO_ERROR_CANCEL,
                  "Bdroid: conversão Mesh <-> BMesh não faz parte deste build");
}

void bmo_mesh_to_bmesh_exec(BMesh *bm, BMOperator *op)
{
  bdroid_convert_unavailable(bm, op);
}

void bmo_object_load_bmesh_exec(BMesh *bm, BMOperator *op)
{
  bdroid_convert_unavailable(bm, op);
}

void bmo_bmesh_to_mesh_exec(BMesh *bm, BMOperator *op)
{
  bdroid_convert_unavailable(bm, op);
}

}  // namespace blender
