/* Board-budget stand-in for the simulator: once the live heap passes the cap, further
   allocations fail, the way internal RAM runs out on the keychain. */
#include <malloc.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

static size_t live, cap;
void *__real_malloc(size_t n);
void *__real_calloc(size_t n, size_t sz);
void __real_free(void *p);

void sim_heap_cap(size_t bytes) { cap = bytes; }

void *__wrap_malloc(size_t n)
{
    if (cap && live + n > cap) return NULL;
    void *p = __real_malloc(n);
    if (p) live += malloc_usable_size(p);
    return p;
}

void *__wrap_calloc(size_t n, size_t sz)
{
    size_t bytes = n * sz;
    void *p = __wrap_malloc(bytes);
    if (p) memset(p, 0, bytes);
    return p;
}

void __wrap_free(void *p)
{
    if (p && live >= malloc_usable_size(p)) live -= malloc_usable_size(p);
    __real_free(p);
}
