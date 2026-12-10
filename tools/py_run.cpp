/* SPDX-License-Identifier: GPL-3.0-or-later */
/** \file
 * \ingroup bdroid
 *
 * Executa um script do Bdroid no host, sem aparelho — o equivalente a
 * `blender -b -P script.py`. Útil para testar scripts e o próprio módulo
 * `bdroid` antes de mandar para o celular.
 *
 *   py_run caminho/script.py [malha-inicial]
 *
 * `malha-inicial` aceita `cubo` (padrão), `vazio` ou `monkey`.
 */

#include "bdroid_api.hh"
#include "bdroid_python.hh"

#include <cstdio>
#include <cstring>

int main(int argc, char **argv)
{
  if (argc < 2) {
    std::printf("uso: py_run script.py [cubo|vazio|monkey]\n");
    return 2;
  }

  if (!bdroid_python_available()) {
    std::printf("este build nao tem Python (use -DBDROID_WITH_PYTHON=ON)\n");
    return 2;
  }

  BdroidMesh *mesh = bdroid_mesh_new();
  const char *initial = (argc > 2) ? argv[2] : "cubo";
  if (std::strcmp(initial, "monkey") == 0) {
    bdroid_mesh_primitive_monkey(mesh, 2.0f);
  }
  else if (std::strcmp(initial, "vazio") != 0) {
    bdroid_mesh_primitive_cube(mesh, 2.0f);
  }

  int status = 0;
  const char *home = (argc > 3) ? argv[3] : nullptr;
  if (!bdroid_python_init(mesh, home)) {
    std::printf("falha ao iniciar o interpretador\n");
    status = 1;
  }
  else {
    char err[512] = "";
    const int ok = bdroid_python_run_file(argv[1], err, (int)sizeof(err));

    char out[4096] = "";
    bdroid_python_output(out, (int)sizeof(out));
    if (out[0] != '\0') {
      std::printf("%s", out);
    }

    int verts = 0, faces = 0, selected = 0;
    bdroid_mesh_counts(mesh, &verts, nullptr, &faces);
    selected = bdroid_mesh_selected_count(mesh);
    std::printf("[py_run] %s: v=%d f=%d sel=%d\n",
                ok ? "ok" : "falhou",
                verts,
                faces,
                selected);

    if (!ok) {
      std::printf("[py_run] erro: %s\n", err);
      status = 1;
    }
  }

  bdroid_python_shutdown();
  bdroid_mesh_free(mesh);
  return status;
}
