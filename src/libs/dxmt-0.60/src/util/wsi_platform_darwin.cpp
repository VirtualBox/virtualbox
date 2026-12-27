#include "wsi_platform.hpp"
#include <cstdlib>

namespace dxmt::wsi {

void *aligned_malloc(size_t size, size_t alignment) {
  /* not aligned_alloc(), which requires size to be a multiple of alignment */
  void *ptr = nullptr;
  if (posix_memalign(&ptr, alignment, size))
    return nullptr;
  return ptr;
}

void aligned_free(void *ptr) { return free(ptr); }

} // namespace dxmt::wsi