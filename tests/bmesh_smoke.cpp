// Smoke test do bmesh (núcleo de modelagem do Blender).
//
// Cria um cubo na mão via API pública do bmesh, valida a tabela de elementos,
// calcula a tesselação de cada face e imprime/loga o resultado.
//
// - No Android: aparece no logcat como tag "Bdroid".
// - No host (MSVC/Linux): imprime no stdout (usado por bmesh_smoke_host).

#include "bmesh.hh"
#include "bmesh_polygon.hh"

#if defined(__ANDROID__)
#  include <android/log.h>
#  define BDROID_LOG_INFO(...) __android_log_print(ANDROID_LOG_INFO, "Bdroid", __VA_ARGS__)
#elif defined(_MSC_VER)
#  include <cstdio>
#  define BDROID_LOG_INFO(...) ((void)std::printf(__VA_ARGS__), (void)std::printf("\n"))
#else
#  include <cstdio>
#  define BDROID_LOG_INFO(...) ((void)std::printf(__VA_ARGS__), (void)std::printf("\n"))
#endif

#if defined(_MSC_VER)
#  define BDROID_EXPORT extern "C" __declspec(dllexport)
#else
#  define BDROID_EXPORT extern "C" __attribute__((visibility("default")))
#endif

using namespace blender;

namespace {

void add_quad(BMesh *bm, BMVert *v0, BMVert *v1, BMVert *v2, BMVert *v3)
{
  BMVert *verts[4] = {v0, v1, v2, v3};
  BM_face_create_verts(bm, verts, 4, nullptr, BM_CREATE_NOP, true);
}

}  // namespace

BDROID_EXPORT void bdroid_bmesh_smoke()
{
  const BMeshCreateParams create_params = {
      .use_toolflags = false,
  };
  BMesh *bm = BM_mesh_create(&bm_mesh_allocsize_default, &create_params);

  /* Cubo unitário centrado na origem. */
  const float co[8][3] = {
      {-0.5f, -0.5f, -0.5f},
      {+0.5f, -0.5f, -0.5f},
      {+0.5f, +0.5f, -0.5f},
      {-0.5f, +0.5f, -0.5f},
      {-0.5f, -0.5f, +0.5f},
      {+0.5f, -0.5f, +0.5f},
      {+0.5f, +0.5f, +0.5f},
      {-0.5f, +0.5f, +0.5f},
  };

  BMVert *v[8];
  for (int i = 0; i < 8; i++) {
    v[i] = BM_vert_create(bm, co[i], nullptr, BM_CREATE_NOP);
  }

  add_quad(bm, v[0], v[1], v[2], v[3]); /* -Z */
  add_quad(bm, v[7], v[6], v[5], v[4]); /* +Z */
  add_quad(bm, v[0], v[4], v[5], v[1]); /* -Y */
  add_quad(bm, v[1], v[5], v[6], v[2]); /* +X */
  add_quad(bm, v[2], v[6], v[7], v[3]); /* +Y */
  add_quad(bm, v[3], v[7], v[4], v[0]); /* -X */

  BM_mesh_elem_table_ensure(bm, BM_VERT | BM_EDGE | BM_FACE);

  int tri_count = 0;
  float first_tri[3][3] = {{0}};
  bool have_first = false;

  BMIter iter;
  BMFace *f = nullptr;
  BM_ITER_MESH (f, &iter, bm, BM_FACES_OF_MESH) {
    BMLoop *loops[4];
    uint tri_indices[4][3];
    BM_face_calc_tessellation(f, false, loops, tri_indices);

    const int ntri = f->len - 2;
    tri_count += ntri;

    if (!have_first && ntri > 0) {
      for (int t = 0; t < 3; t++) {
        const BMLoop *l = loops[tri_indices[0][t]];
        first_tri[t][0] = l->v->co[0];
        first_tri[t][1] = l->v->co[1];
        first_tri[t][2] = l->v->co[2];
      }
      have_first = true;
    }
  }

  BDROID_LOG_INFO("[bmesh] cubo: v=%d e=%d f=%d | triangulos=%d | tri0=(%.2f,%.2f,%.2f)",
                  bm->totvert,
                  bm->totedge,
                  bm->totface,
                  tri_count,
                  first_tri[0][0],
                  first_tri[0][1],
                  first_tri[0][2]);

  BM_mesh_free(bm);
}
