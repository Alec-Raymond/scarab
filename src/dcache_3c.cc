#include <list>
#include <unordered_map>
#include <unordered_set>

extern "C" {
#include "dcache_3c.h"

#include "globals/assert.h"
#include "globals/global_defs.h"
}

namespace {

struct Per_Proc_3C_State {
  bool initialized = false;
  uns64 line_size_bytes = 64;
  size_t capacity_lines = 0;

  std::unordered_set<Addr> ever_seen;
  std::list<Addr> fa_lru;
  std::unordered_map<Addr, std::list<Addr>::iterator> fa_index;
};

Per_Proc_3C_State g_state[MAX_NUM_PROCS];

inline Addr line_align(Addr addr, uns64 line_size_bytes) {
  if (line_size_bytes == 0)
    return addr;
  return addr - (addr % line_size_bytes);
}

inline void promote_to_mru(Per_Proc_3C_State& s,
                           std::unordered_map<Addr, std::list<Addr>::iterator>::iterator it) {
  if (it->second != s.fa_lru.begin()) {
    s.fa_lru.splice(s.fa_lru.begin(), s.fa_lru, it->second);
    it->second = s.fa_lru.begin();
  }
}

inline void insert_with_eviction(Per_Proc_3C_State& s, Addr line_addr) {
  auto existing = s.fa_index.find(line_addr);
  if (existing != s.fa_index.end()) {
    promote_to_mru(s, existing);
    return;
  }
  if (s.fa_lru.size() >= s.capacity_lines) {
    Addr victim = s.fa_lru.back();
    s.fa_lru.pop_back();
    s.fa_index.erase(victim);
  }
  s.fa_lru.push_front(line_addr);
  s.fa_index[line_addr] = s.fa_lru.begin();
}

}  // namespace

extern "C" void dcache_3c_init(uns8 proc_id, uns64 cache_size_bytes, uns64 line_size_bytes) {
  ASSERT(proc_id, proc_id < MAX_NUM_PROCS);
  ASSERT(proc_id, line_size_bytes > 0);

  Per_Proc_3C_State& s = g_state[proc_id];
  s.ever_seen.clear();
  s.fa_lru.clear();
  s.fa_index.clear();
  s.line_size_bytes = line_size_bytes;
  s.capacity_lines = static_cast<size_t>(cache_size_bytes / line_size_bytes);
  s.initialized = true;
}

extern "C" Dcache_3C_Result dcache_3c_classify_access(uns8 proc_id, Addr line_addr, Flag is_real_hit) {
  ASSERT(proc_id, proc_id < MAX_NUM_PROCS);
  Per_Proc_3C_State& s = g_state[proc_id];

  if (!s.initialized || s.capacity_lines == 0) {
    return DCACHE_3C_HIT;
  }

  Addr aligned = line_align(line_addr, s.line_size_bytes);
  Dcache_3C_Result result = DCACHE_3C_HIT;

  bool seen_before = s.ever_seen.count(aligned) > 0;
  auto fa_it = s.fa_index.find(aligned);
  bool fa_hit = (fa_it != s.fa_index.end());

  if (is_real_hit) {
    if (fa_hit) {
      promote_to_mru(s, fa_it);
    } else {
      insert_with_eviction(s, aligned);
    }
    result = DCACHE_3C_HIT;
  } else {
    if (!seen_before) {
      result = DCACHE_3C_COMPULSORY;
    } else if (fa_hit) {
      result = DCACHE_3C_CONFLICT;
    } else {
      result = DCACHE_3C_CAPACITY;
    }
    // Insert is deferred to record_fill so the shadow tracks the real cache's
    // fill latency, otherwise an FA real cache would still show conflicts.
  }

  s.ever_seen.insert(aligned);
  return result;
}

extern "C" void dcache_3c_record_fill(uns8 proc_id, Addr line_addr) {
  ASSERT(proc_id, proc_id < MAX_NUM_PROCS);
  Per_Proc_3C_State& s = g_state[proc_id];
  if (!s.initialized || s.capacity_lines == 0)
    return;
  insert_with_eviction(s, line_align(line_addr, s.line_size_bytes));
}
