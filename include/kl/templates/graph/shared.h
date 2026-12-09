#ifndef KL_GRAPH_SHARED
#define KL_GRAPH_SHARED
#include <stdint.h>
#include <kl/memory/allocator.h>

typedef struct {
  int64_t node_capacity;
  int64_t edge_capacity;
  KL_Allocator* allocator;
} KL_GraphConfig;

/* Hashed and compared as raw bytes by the edge hashmap, so the layout must
   have no implicit padding: every byte is a named member, and a designated
   initializer zeroes `_pad`. */
typedef struct {
  int64_t from;
  int64_t to;
  uint32_t type;
  uint32_t _pad;
} KL_GraphEdgeKey;

_Static_assert(sizeof(KL_GraphEdgeKey) == 2 * sizeof(int64_t) + 2 * sizeof(uint32_t),
               "KL_GraphEdgeKey must not contain implicit padding");

#endif
