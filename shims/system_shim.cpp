// Stubs de subsistemas do Blender que o núcleo (blenlib/bmesh) referencia mas
// não usa de fato no Bdroid. Cada função aqui existe só para o linker fechar.

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "BLI_system.hh"

namespace blender {

/* ---- BLI_system ---- */

void BLI_system_backtrace(FILE * /*fp*/)
{
  /* Sem backtrace no Android por enquanto. */
}

void BLI_system_backtrace_with_os_info(FILE * /*fp*/, const void * /*os_info*/)
{
  /* Sem backtrace no Android por enquanto. */
}

}  // namespace blender
