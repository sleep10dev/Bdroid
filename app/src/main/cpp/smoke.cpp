// Prova de vida do M1: usa funções reais do blenlib do Blender dentro do app
// Android. Se isto logar no logcat, o núcleo do Blender compilou p/ arm64.

#include <android/log.h>

#include "BLI_math_matrix_c.hh"
#include "BLI_math_vector_c.hh"

extern "C" void bdroid_blenlib_smoke()
{
  float a[3] = {1.0f, 2.0f, 3.0f};
  float b[3] = {4.0f, 5.0f, 6.0f};
  float r[3] = {0.0f, 0.0f, 0.0f};
  blender::add_v3_v3v3(r, a, b);

  float m[4][4];
  blender::unit_m4(m);

  __android_log_print(ANDROID_LOG_INFO,
                      "Bdroid",
                      "[blenlib] (1,2,3)+(4,5,6) = (%.1f, %.1f, %.1f) | unit_m4[0][0]=%.1f",
                      r[0],
                      r[1],
                      r[2],
                      m[0][0]);
}
