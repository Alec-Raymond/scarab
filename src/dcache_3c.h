#ifndef __DCACHE_3C_H__
#define __DCACHE_3C_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "globals/global_types.h"

typedef enum Dcache_3C_Result_enum {
  DCACHE_3C_HIT = 0,
  DCACHE_3C_COMPULSORY = 1,
  DCACHE_3C_CAPACITY = 2,
  DCACHE_3C_CONFLICT = 3,
} Dcache_3C_Result;

void dcache_3c_init(uns8 proc_id, uns64 cache_size_bytes, uns64 line_size_bytes);
Dcache_3C_Result dcache_3c_classify_access(uns8 proc_id, Addr line_addr, Flag is_real_hit);
void dcache_3c_record_fill(uns8 proc_id, Addr line_addr);

#ifdef __cplusplus
}
#endif

#endif
