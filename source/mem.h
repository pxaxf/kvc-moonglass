// Big buffers. The app takes them from its heap; the outside module takes them
// from the system's memory, and only while it records.
#pragma once
#include <3ds.h>
#ifdef MOONGLASS_MODULE
void *big_alloc(u32 size);
static inline void big_free(void *p) { (void)p; }   // big_free_all() frees everything
void  big_free_all(void);
#else
#include <malloc.h>
#include <stdlib.h>
static inline void *big_alloc(u32 size) { return memalign(0x1000, size); }
static inline void  big_free(void *p)   { free(p); }
#endif
