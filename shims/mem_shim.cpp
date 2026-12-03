// Shim mínimo do alocador do Blender (MEM_guardedalloc) para o Bdroid.
//
// Motivo: o guardedalloc completo usa std::atomic_ref, que a libc++ do NDK r27
// não implementa. O blenlib (containers BLI_vector/BLI_array) usa apenas:
//   - MEM_new_uninitialized_aligned
//   - MEM_new_zeroed
//   - MEM_delete_void
// Então implementamos essas três sobre malloc/calloc/free. Trocar pelo
// guardedalloc real quando migrarmos para um NDK com atomic_ref (r28+).

#include <cstdlib>

#include "MEM_guardedalloc.h"

extern "C" {

void *MEM_new_uninitialized_aligned(size_t len, size_t alignment, const char * /*str*/)
{
  if (alignment < sizeof(void *)) {
    alignment = sizeof(void *);
  }
  void *ptr = nullptr;
  if (posix_memalign(&ptr, alignment, len) != 0) {
    return nullptr;
  }
  return ptr;
}

void *MEM_new_zeroed(size_t len, const char * /*str*/)
{
  return std::calloc(1, len);
}

void MEM_delete_void(void *vmemh)
{
  std::free(vmemh);
}

}  // extern "C"
