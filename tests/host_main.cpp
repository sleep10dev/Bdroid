// Entry point do smoke test no host (Windows/Linux).
//
// No Android o mesmo código é chamado pelo app (libmain.so) e o resultado vai
// para o logcat. Aqui rodamos direto no terminal para validar o núcleo sem
// precisar de aparelho ou emulador.

#include <cstdio>

extern "C" void bdroid_bmesh_smoke();
extern "C" void bdroid_api_smoke();

int main()
{
  /* Sem buffer: se algo abortar/crashar, as linhas ja impressas nao se perdem. */
  setvbuf(stdout, nullptr, _IONBF, 0);
  setvbuf(stderr, nullptr, _IONBF, 0);
  bdroid_bmesh_smoke();
  bdroid_api_smoke();
  return 0;
}
