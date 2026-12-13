#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <malloc.h>

extern "C" {
void __real_free(void *ptr);
void *__real_realloc(void *ptr, size_t size);
}

namespace {

inline void scrub_bytes(void *ptr, size_t size) noexcept {
  if (ptr == nullptr || size == 0)
    return;
  uintptr_t addr = reinterpret_cast<uintptr_t>(ptr);
  size_t remaining = size;
  if ((addr & 7U) == 0U) {
    volatile uint64_t *w = reinterpret_cast<volatile uint64_t *>(addr);
    size_t words = remaining >> 3U;
    while (words-- > 0)
      *w++ = 0ULL;
    addr = reinterpret_cast<uintptr_t>(w);
    remaining &= 7U;
  }
  volatile uint8_t *b = reinterpret_cast<volatile uint8_t *>(addr);
  while (remaining-- > 0)
    *b++ = 0U;
}

} // namespace

extern "C" __attribute__((used, noinline, visibility("hidden"))) void
__wrap_free(void *ptr) {
  if (ptr != nullptr)
    scrub_bytes(ptr, malloc_usable_size(ptr));
  __real_free(ptr);
}

extern "C" __attribute__((used, noinline, visibility("hidden"))) void *
__wrap_realloc(void *ptr, size_t new_size) {
  if (ptr == nullptr)
    return __real_realloc(nullptr, new_size);
  if (new_size == 0) {
    __wrap_free(ptr);
    return nullptr;
  }
  const size_t old_usable = malloc_usable_size(ptr);
  void *fresh = std::malloc(new_size);
  if (fresh == nullptr)
    return nullptr;
  const size_t copy_size = old_usable < new_size ? old_usable : new_size;
  if (copy_size != 0)
    std::memcpy(fresh, ptr, copy_size);
  scrub_bytes(ptr, old_usable);
  __real_free(ptr);
  return fresh;
}
