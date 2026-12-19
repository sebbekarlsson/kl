/*
This file was automatically generated and must not be modified directly.
*/


#include <stdint.h>
#include <stdbool.h>
#include <kl/memory/allocator.h>
#include <kl/templates/x__shared.h>
#include <kl/templates/graph/shared.h>
#include <kl/templates/sparse_set/binary_sparse_set.h>
#include <kl/templates/hashmap/hashmap.h>
#include <kl/templates/list/list.h>
#include <kl/templates/list/int64_list.h>
#include <kl/templates/graph/dummy.h>
#include <kl/binary/blob.h>
#include <kl/macros.h>
#include <assert.h>
#include <stdalign.h>
#include <string.h>


#define KL_DEFINE_GRAPH(NAME, T, U)                                                                                          \
  /*                                                                                                                         \
    A graph of typed nodes and typed, directed edges (in the spirit of                                                       \
    React Flow). T is the per-node payload, U the per-edge payload.                                                          \
    - Nodes are keyed by a non-negative id. Ids index a sparse array, so keep                                                \
      them dense-ish (0..N) rather than hashes or timestamps.                                                                \
    - Edges are keyed by (type, from, to): two nodes can be linked by several                                                \
      edges as long as their types differ.                                                                                   \
    - Every edge's endpoints exist: create_edge refuses unknown nodes and                                                    \
      delete_node also deletes every edge touching the node.                                                                 \
    Pointer stability: node/edge pointers returned by this API are only valid                                                \
    until the next create/delete/reset on the same graph (storage may grow, and                                              \
    deletes swap the last element into the freed slot). Through such a pointer                                               \
    only `data` may be modified: `id`, `type`, `from` and `to` are index keys.                                               \
    Iteration order of node_at / edge_at is unspecified and changes on delete.                                               \
    Cost: node/edge create, get and delete_edge are O(1) (expected);                                                         \
    delete_node and the neighbourhood queries are O(degree of the node).                                                     \
  */                                                                                                                         \
  typedef struct {                                                                                                           \
    U data;                                                                                                                  \
    uint32_t type;                                                                                                           \
    int64_t from;                                                                                                            \
    int64_t to;                                                                                                              \
  } KL_##NAME##_GraphEdge;                                                                                                   \
  typedef struct {                                                                                                           \
    T data;                                                                                                                  \
    uint32_t type;                                                                                                           \
    int64_t id;                                                                                                              \
  } KL_##NAME##_GraphNode;                                                                                                   \
  /*                                                                                                                         \
    Internal: what the edge hashmap stores per edge. An edge is identified by                                                \
    its hashmap slot index, which stays fixed for as long as the edge exists.                                                \
    Each edge is threaded into two doubly-linked lists: its target's incoming                                                \
    list (prev_in/next_in) and its source's outgoing list (prev_out/next_out).                                               \
    -1 ends a list.                                                                                                          \
  */                                                                                                                         \
  typedef struct {                                                                                                           \
    KL_##NAME##_GraphEdge edge;                                                                                              \
    int64_t prev_in;                                                                                                         \
    int64_t next_in;                                                                                                         \
    int64_t prev_out;                                                                                                        \
    int64_t next_out;                                                                                                        \
    /* position of this edge's slot index in edges.dense */                                                                  \
    int64_t dense_index;                                                                                                     \
  } KL_##NAME##_GraphEdgeRecord;                                                                                             \
  /* Internal: what the node sparse set stores per node. */                                                                  \
  typedef struct {                                                                                                           \
    KL_##NAME##_GraphNode node;                                                                                              \
    /* first edge (slot index) of the incoming / outgoing list, or -1 */                                                     \
    int64_t in_head;                                                                                                         \
    int64_t out_head;                                                                                                        \
  } KL_##NAME##_GraphNodeRecord;                                                                                             \
  KL_DEFINE_HASHMAP(NAME##_GraphEdgeRecord, KL_##NAME##_GraphEdgeRecord);                                                    \
  KL_DEFINE_LIST(NAME##_GraphNode, KL_##NAME##_GraphNode);                                                                   \
  KL_DEFINE_LIST(NAME##_GraphEdge, KL_##NAME##_GraphEdge);                                                                   \
  typedef struct {                                                                                                           \
    KL_GraphConfig config;                                                                                                   \
    struct {                                                                                                                 \
      /* of KL_##NAME##_GraphNodeRecord, keyed by node id */                                                                 \
      KL_BinarySparseSet set;                                                                                                \
    } nodes;                                                                                                                 \
    struct {                                                                                                                 \
      /* KL_GraphEdgeKey -> KL_##NAME##_GraphEdgeRecord */                                                                   \
      KL_##NAME##_GraphEdgeRecord_Hashmap map;                                                                               \
      /* slot indices of all live edges, for edge_count / edge_at */                                                         \
      KL_int64_List dense;                                                                                                   \
    } edges;                                                                                                                 \
    bool initialized;                                                                                                        \
  } KL_##NAME##_Graph;                                                                                                       \
  bool kl_##NAME##_graph_init(KL_##NAME##_Graph* graph, KL_GraphConfig cfg);                                                 \
  void kl_##NAME##_graph_destroy(KL_##NAME##_Graph* graph);                                                                  \
  void kl_##NAME##_graph_reset(KL_##NAME##_Graph* graph);                                                                    \
  /* Returns 0 if `id` is negative or a node with this id already exists. */                                                 \
  KL_##NAME##_GraphNode* kl_##NAME##_graph_create_node(KL_##NAME##_Graph* graph, uint32_t type, int64_t id);                 \
  KL_##NAME##_GraphNode* kl_##NAME##_graph_get_node(KL_##NAME##_Graph* graph, int64_t id);                                   \
  /* Also deletes every edge whose `from` or `to` is `id` (O(degree)). */                                                    \
  bool kl_##NAME##_graph_delete_node(KL_##NAME##_Graph* graph, int64_t id);                                                  \
  int64_t kl_##NAME##_graph_node_count(KL_##NAME##_Graph* graph);                                                            \
  /* 0 <= i < node_count */                                                                                                  \
  KL_##NAME##_GraphNode* kl_##NAME##_graph_node_at(KL_##NAME##_Graph* graph, int64_t i);                                     \
  /* Returns 0 if the edge already exists or if `from` / `to` is not a node. */                                              \
  KL_##NAME##_GraphEdge* kl_##NAME##_graph_create_edge(KL_##NAME##_Graph* graph, uint32_t type, int64_t from, int64_t to);   \
  KL_##NAME##_GraphEdge* kl_##NAME##_graph_get_edge(KL_##NAME##_Graph* graph, uint32_t type, int64_t from, int64_t to);      \
  bool kl_##NAME##_graph_delete_edge(KL_##NAME##_Graph* graph, uint32_t type, int64_t from, int64_t to);                     \
  int64_t kl_##NAME##_graph_edge_count(KL_##NAME##_Graph* graph);                                                            \
  /* 0 <= i < edge_count */                                                                                                  \
  KL_##NAME##_GraphEdge* kl_##NAME##_graph_edge_at(KL_##NAME##_Graph* graph, int64_t i);                                     \
  /*                                                                                                                         \
    Neighbourhood queries. Each one appends copies to `out`, which the caller                                                \
    must have initialized (it is not cleared first), and returns how many items                                              \
    were appended. O(degree). An unknown `node_id` appends nothing.                                                          \
    input/output nodes are the endpoints of incoming/outgoing edges, one per                                                 \
    edge: a node linked by several edges (of different types) is appended once                                               \
    per edge, and a self loop makes a node its own input and output.                                                         \
  */                                                                                                                         \
  /* Edges with `to == node_id`. */                                                                                          \
  int64_t kl_##NAME##_graph_get_incoming_edges(KL_##NAME##_Graph* graph, int64_t node_id, KL_##NAME##_GraphEdge_List* out);  \
  /* Edges with `from == node_id`. */                                                                                        \
  int64_t kl_##NAME##_graph_get_outgoing_edges(KL_##NAME##_Graph* graph, int64_t node_id, KL_##NAME##_GraphEdge_List* out);  \
  /* get_node(edge.from) for each incoming edge. */                                                                          \
  int64_t kl_##NAME##_graph_get_input_nodes(KL_##NAME##_Graph* graph, int64_t node_id, KL_##NAME##_GraphNode_List* out);     \
  /* get_node(edge.to) for each outgoing edge. */                                                                            \
  int64_t kl_##NAME##_graph_get_output_nodes(KL_##NAME##_Graph* graph, int64_t node_id, KL_##NAME##_GraphNode_List* out);    \
  /*                                                                                                                         \
    A node with no incoming edges (start) / no outgoing edges (exit), or 0 if                                                \
    there is none. A self loop is both incoming and outgoing, so its node is                                                 \
    neither. When several nodes qualify, which one is returned follows node_at                                               \
    order and is unspecified. O(node count), allocates nothing.                                                              \
  */                                                                                                                         \
  KL_##NAME##_GraphNode* kl_##NAME##_graph_get_start_node(KL_##NAME##_Graph* graph);                                         \
  KL_##NAME##_GraphNode* kl_##NAME##_graph_get_exit_node(KL_##NAME##_Graph* graph);



#define KL_IMPL_GRAPH(NAME, T, U)                                                                                             \
  KL_IMPL_LIST(NAME##_GraphNode, KL_##NAME##_GraphNode);                                                                      \
  KL_IMPL_LIST(NAME##_GraphEdge, KL_##NAME##_GraphEdge);                                                                      \
  KL_IMPL_HASHMAP(NAME##_GraphEdgeRecord, KL_##NAME##_GraphEdgeRecord);                                                       \
  static inline KL_##NAME##_GraphNodeRecord* kl_##NAME##_graph_node_record(KL_##NAME##_Graph* graph, int64_t id) {            \
    return (KL_##NAME##_GraphNodeRecord*)kl_binary_sparseset_get(&graph->nodes.set, id);                                      \
  }                                                                                                                           \
  static inline KL_##NAME##_GraphEdgeRecord* kl_##NAME##_graph_edge_record(KL_##NAME##_Graph* graph, int64_t slot) {          \
    return &graph->edges.map.slots.items[slot].value;                                                                         \
  }                                                                                                                           \
  /* Slot index of the edge, or -1. */                                                                                        \
  static int64_t kl_##NAME##_graph_find_edge_slot(KL_##NAME##_Graph* graph, uint32_t type, int64_t from, int64_t to) {        \
    KL_GraphEdgeKey key = { .from = from, .to = to, .type = type };                                                           \
    KL_Blob blob = KL_BLOB_RAW_AUTO(key);                                                                                     \
    KL_HashmapHash hash = kl_##NAME##_GraphEdgeRecord_hashmap_get_hash(&graph->edges.map, blob);                              \
    KL_##NAME##_GraphEdgeRecord_HashmapSlot* slot =                                                                           \
      kl_##NAME##_GraphEdgeRecord_hashmap_get_slot(&graph->edges.map, blob, hash, hash.index);                                \
    if (slot == 0) return -1;                                                                                                 \
    return (int64_t)(slot - graph->edges.map.slots.items);                                                                    \
  }                                                                                                                           \
  /* Unlinks the edge from both adjacency lists and the dense list, then drops                                                \
     it from the hashmap. O(1). */                                                                                            \
  static void kl_##NAME##_graph_remove_edge_slot(KL_##NAME##_Graph* graph, int64_t slot) {                                    \
    KL_##NAME##_GraphEdgeRecord* rec = kl_##NAME##_graph_edge_record(graph, slot);                                            \
    KL_##NAME##_GraphNodeRecord* src = kl_##NAME##_graph_node_record(graph, rec->edge.from);                                  \
    KL_##NAME##_GraphNodeRecord* dst = kl_##NAME##_graph_node_record(graph, rec->edge.to);                                    \
    assert(src != 0);                                                                                                         \
    assert(dst != 0);                                                                                                         \
    if (rec->prev_out >= 0) {                                                                                                 \
      kl_##NAME##_graph_edge_record(graph, rec->prev_out)->next_out = rec->next_out;                                          \
    } else {                                                                                                                  \
      assert(src->out_head == slot);                                                                                          \
      src->out_head = rec->next_out;                                                                                          \
    }                                                                                                                         \
    if (rec->next_out >= 0) {                                                                                                 \
      kl_##NAME##_graph_edge_record(graph, rec->next_out)->prev_out = rec->prev_out;                                          \
    }                                                                                                                         \
    if (rec->prev_in >= 0) {                                                                                                  \
      kl_##NAME##_graph_edge_record(graph, rec->prev_in)->next_in = rec->next_in;                                             \
    } else {                                                                                                                  \
      assert(dst->in_head == slot);                                                                                           \
      dst->in_head = rec->next_in;                                                                                            \
    }                                                                                                                         \
    if (rec->next_in >= 0) {                                                                                                  \
      kl_##NAME##_graph_edge_record(graph, rec->next_in)->prev_in = rec->prev_in;                                             \
    }                                                                                                                         \
    /* Swap-pop from the dense list; the edge moved into `pos` learns its new                                                 \
       position. */                                                                                                           \
    int64_t pos = rec->dense_index;                                                                                           \
    assert(graph->edges.dense.items[pos] == slot);                                                                            \
    kl_int64_list_pop_unordered_at(&graph->edges.dense, pos, 0);                                                              \
    if (pos < graph->edges.dense.length) {                                                                                    \
      kl_##NAME##_graph_edge_record(graph, graph->edges.dense.items[pos])->dense_index = pos;                                 \
    }                                                                                                                         \
    KL_GraphEdgeKey key = { .from = rec->edge.from, .to = rec->edge.to, .type = rec->edge.type };                             \
    int unset = kl_##NAME##_GraphEdgeRecord_hashmap_unset(&graph->edges.map, KL_BLOB_RAW_AUTO(key));                          \
    assert(unset == 1);                                                                                                       \
    (void)unset;                                                                                                              \
  }                                                                                                                           \
  bool kl_##NAME##_graph_init(KL_##NAME##_Graph* graph, KL_GraphConfig cfg) {                                                 \
    if (graph->initialized) return true;                                                                                      \
    assert(cfg.allocator != 0);                                                                                               \
    assert(cfg.node_capacity > 0);                                                                                            \
    assert(cfg.edge_capacity > 0);                                                                                            \
    graph->config = cfg;                                                                                                      \
    kl_binary_sparseset_init(&graph->nodes.set, (KL_BinarySparseSetConfig){                                                   \
      .sparse_capacity = cfg.node_capacity,                                                                                   \
      .dense_capacity = cfg.node_capacity,                                                                                    \
      .allocator = cfg.allocator,                                                                                             \
      .element_size = sizeof(KL_##NAME##_GraphNodeRecord),                                                                    \
      .element_alignment = alignof(KL_##NAME##_GraphNodeRecord)                                                               \
    });                                                                                                                       \
    /* No track_used_slots: its unset() is a linear scan. edges.dense does the                                                \
       same job in O(1). */                                                                                                   \
    kl_##NAME##_GraphEdgeRecord_hashmap_init(&graph->edges.map, (KL_HashmapConfig){                                           \
      .allocator = cfg.allocator,                                                                                             \
      .capacity = KL_MAX(cfg.edge_capacity, cfg.node_capacity) + 103,                                                         \
      .collision_capacity = 4,                                                                                                \
      .track_used_slots = false,                                                                                              \
    });                                                                                                                       \
    kl_int64_list_init(&graph->edges.dense, (KL_ListConfig){                                                                  \
      .capacity = cfg.edge_capacity,                                                                                          \
      .allocator = cfg.allocator,                                                                                             \
    });                                                                                                                       \
    graph->initialized = true;                                                                                                \
    return true;                                                                                                              \
  }                                                                                                                           \
  void kl_##NAME##_graph_destroy(KL_##NAME##_Graph* graph) {                                                                  \
    if (!graph->initialized) return;                                                                                          \
    kl_binary_sparseset_destroy(&graph->nodes.set);                                                                           \
    kl_##NAME##_GraphEdgeRecord_hashmap_destroy(&graph->edges.map);                                                           \
    kl_int64_list_destroy(&graph->edges.dense);                                                                               \
    memset(graph, 0, sizeof(*graph));                                                                                         \
  }                                                                                                                           \
  void kl_##NAME##_graph_reset(KL_##NAME##_Graph* graph) {                                                                    \
    if (!graph->initialized) return;                                                                                          \
    kl_binary_sparseset_reset(&graph->nodes.set);                                                                             \
    kl_##NAME##_GraphEdgeRecord_hashmap_reset(&graph->edges.map);                                                             \
    kl_int64_list_reset_fast(&graph->edges.dense);                                                                            \
  }                                                                                                                           \
  KL_##NAME##_GraphNode* kl_##NAME##_graph_create_node(KL_##NAME##_Graph* graph, uint32_t type, int64_t id) {                 \
    assert(graph->initialized);                                                                                               \
    if (id < 0) return 0;                                                                                                     \
    if (kl_binary_sparseset_has(&graph->nodes.set, id)) {                                                                     \
      return 0;                                                                                                               \
    }                                                                                                                         \
    KL_##NAME##_GraphNodeRecord* rec = (KL_##NAME##_GraphNodeRecord*)kl_binary_sparseset_set(&graph->nodes.set, id, 0);       \
    assert(rec != 0);                                                                                                         \
    rec->node.id = id;                                                                                                        \
    rec->node.type = type;                                                                                                    \
    rec->in_head = -1;                                                                                                        \
    rec->out_head = -1;                                                                                                       \
    return &rec->node;                                                                                                        \
  }                                                                                                                           \
  KL_##NAME##_GraphNode* kl_##NAME##_graph_get_node(KL_##NAME##_Graph* graph, int64_t id) {                                   \
    assert(graph->initialized);                                                                                               \
    KL_##NAME##_GraphNodeRecord* rec = kl_##NAME##_graph_node_record(graph, id);                                              \
    return rec ? &rec->node : 0;                                                                                              \
  }                                                                                                                           \
  bool kl_##NAME##_graph_delete_node(KL_##NAME##_Graph* graph, int64_t id) {                                                  \
    assert(graph->initialized);                                                                                               \
    KL_##NAME##_GraphNodeRecord* rec = kl_##NAME##_graph_node_record(graph, id);                                              \
    if (rec == 0) return false;                                                                                               \
    /* Removing edges only touches the hashmap and the dense list, never the                                                  \
       node set, so `rec` stays valid. A self loop sits in both lists and goes                                                \
       with the first. */                                                                                                     \
    while (rec->out_head >= 0) kl_##NAME##_graph_remove_edge_slot(graph, rec->out_head);                                      \
    while (rec->in_head >= 0) kl_##NAME##_graph_remove_edge_slot(graph, rec->in_head);                                        \
    bool removed = kl_binary_sparseset_remove(&graph->nodes.set, id);                                                         \
    assert(removed);                                                                                                          \
    return removed;                                                                                                           \
  }                                                                                                                           \
  int64_t kl_##NAME##_graph_node_count(KL_##NAME##_Graph* graph) {                                                            \
    assert(graph->initialized);                                                                                               \
    return graph->nodes.set.length;                                                                                           \
  }                                                                                                                           \
  KL_##NAME##_GraphNode* kl_##NAME##_graph_node_at(KL_##NAME##_Graph* graph, int64_t i) {                                     \
    assert(graph->initialized);                                                                                               \
    assert(i >= 0 && i < graph->nodes.set.length);                                                                            \
    return &((KL_##NAME##_GraphNodeRecord*)kl_binary_sparseset_at(&graph->nodes.set, i))->node;                               \
  }                                                                                                                           \
  KL_##NAME##_GraphEdge* kl_##NAME##_graph_create_edge(KL_##NAME##_Graph* graph, uint32_t type, int64_t from, int64_t to) {   \
    assert(graph->initialized);                                                                                               \
    KL_##NAME##_GraphNodeRecord* src = kl_##NAME##_graph_node_record(graph, from);                                            \
    if (src == 0) return 0;                                                                                                   \
    KL_##NAME##_GraphNodeRecord* dst = kl_##NAME##_graph_node_record(graph, to);                                              \
    if (dst == 0) return 0;                                                                                                   \
    if (kl_##NAME##_graph_find_edge_slot(graph, type, from, to) >= 0) return 0;                                               \
    /* Push-front into src's outgoing list and dst's incoming list. Both heads                                                \
       are read before either is written, so a self loop (src == dst) works. */                                               \
    KL_##NAME##_GraphEdgeRecord rec = {                                                                                       \
      .edge = { .from = from, .to = to, .type = type },                                                                       \
      .prev_in = -1,                                                                                                          \
      .next_in = dst->in_head,                                                                                                \
      .prev_out = -1,                                                                                                         \
      .next_out = src->out_head,                                                                                              \
      .dense_index = graph->edges.dense.length,                                                                               \
    };                                                                                                                        \
    KL_GraphEdgeKey key = { .from = from, .to = to, .type = type };                                                           \
    int64_t slot = kl_##NAME##_GraphEdgeRecord_hashmap_set(&graph->edges.map, KL_BLOB_RAW_AUTO(key), rec);                    \
    if (slot < 0) return 0;                                                                                                   \
    if (rec.next_out >= 0) kl_##NAME##_graph_edge_record(graph, rec.next_out)->prev_out = slot;                               \
    src->out_head = slot;                                                                                                     \
    if (rec.next_in >= 0) kl_##NAME##_graph_edge_record(graph, rec.next_in)->prev_in = slot;                                  \
    dst->in_head = slot;                                                                                                      \
    kl_int64_list_push(&graph->edges.dense, slot);                                                                            \
    return &kl_##NAME##_graph_edge_record(graph, slot)->edge;                                                                 \
  }                                                                                                                           \
  KL_##NAME##_GraphEdge* kl_##NAME##_graph_get_edge(KL_##NAME##_Graph* graph, uint32_t type, int64_t from, int64_t to) {      \
    assert(graph->initialized);                                                                                               \
    int64_t slot = kl_##NAME##_graph_find_edge_slot(graph, type, from, to);                                                   \
    if (slot < 0) return 0;                                                                                                   \
    KL_##NAME##_GraphEdge* edge = &kl_##NAME##_graph_edge_record(graph, slot)->edge;                                          \
    assert(edge->from == from);                                                                                               \
    assert(edge->to == to);                                                                                                   \
    assert(edge->type == type);                                                                                               \
    return edge;                                                                                                              \
  }                                                                                                                           \
  bool kl_##NAME##_graph_delete_edge(KL_##NAME##_Graph* graph, uint32_t type, int64_t from, int64_t to) {                     \
    assert(graph->initialized);                                                                                               \
    int64_t slot = kl_##NAME##_graph_find_edge_slot(graph, type, from, to);                                                   \
    if (slot < 0) return false;                                                                                               \
    kl_##NAME##_graph_remove_edge_slot(graph, slot);                                                                          \
    return true;                                                                                                              \
  }                                                                                                                           \
  int64_t kl_##NAME##_graph_edge_count(KL_##NAME##_Graph* graph) {                                                            \
    assert(graph->initialized);                                                                                               \
    return graph->edges.dense.length;                                                                                         \
  }                                                                                                                           \
  KL_##NAME##_GraphEdge* kl_##NAME##_graph_edge_at(KL_##NAME##_Graph* graph, int64_t i) {                                     \
    assert(graph->initialized);                                                                                               \
    assert(i >= 0 && i < graph->edges.dense.length);                                                                          \
    return &kl_##NAME##_graph_edge_record(graph, graph->edges.dense.items[i])->edge;                                          \
  }                                                                                                                           \
  int64_t kl_##NAME##_graph_get_incoming_edges(KL_##NAME##_Graph* graph, int64_t node_id, KL_##NAME##_GraphEdge_List* out) {  \
    assert(graph->initialized);                                                                                               \
    assert(out != 0 && out->initialized);                                                                                     \
    KL_##NAME##_GraphNodeRecord* node = kl_##NAME##_graph_node_record(graph, node_id);                                        \
    if (node == 0) return 0;                                                                                                  \
    int64_t n = 0;                                                                                                            \
    for (int64_t s = node->in_head; s >= 0;) {                                                                                \
      KL_##NAME##_GraphEdgeRecord* rec = kl_##NAME##_graph_edge_record(graph, s);                                             \
      assert(rec->edge.to == node_id);                                                                                        \
      kl_##NAME##_GraphEdge_list_push(out, rec->edge);                                                                        \
      n++;                                                                                                                    \
      s = rec->next_in;                                                                                                       \
    }                                                                                                                         \
    return n;                                                                                                                 \
  }                                                                                                                           \
  int64_t kl_##NAME##_graph_get_outgoing_edges(KL_##NAME##_Graph* graph, int64_t node_id, KL_##NAME##_GraphEdge_List* out) {  \
    assert(graph->initialized);                                                                                               \
    assert(out != 0 && out->initialized);                                                                                     \
    KL_##NAME##_GraphNodeRecord* node = kl_##NAME##_graph_node_record(graph, node_id);                                        \
    if (node == 0) return 0;                                                                                                  \
    int64_t n = 0;                                                                                                            \
    for (int64_t s = node->out_head; s >= 0;) {                                                                               \
      KL_##NAME##_GraphEdgeRecord* rec = kl_##NAME##_graph_edge_record(graph, s);                                             \
      assert(rec->edge.from == node_id);                                                                                      \
      kl_##NAME##_GraphEdge_list_push(out, rec->edge);                                                                        \
      n++;                                                                                                                    \
      s = rec->next_out;                                                                                                      \
    }                                                                                                                         \
    return n;                                                                                                                 \
  }                                                                                                                           \
  int64_t kl_##NAME##_graph_get_input_nodes(KL_##NAME##_Graph* graph, int64_t node_id, KL_##NAME##_GraphNode_List* out) {     \
    assert(graph->initialized);                                                                                               \
    assert(out != 0 && out->initialized);                                                                                     \
    KL_##NAME##_GraphNodeRecord* node = kl_##NAME##_graph_node_record(graph, node_id);                                        \
    if (node == 0) return 0;                                                                                                  \
    int64_t n = 0;                                                                                                            \
    for (int64_t s = node->in_head; s >= 0;) {                                                                                \
      KL_##NAME##_GraphEdgeRecord* rec = kl_##NAME##_graph_edge_record(graph, s);                                             \
      KL_##NAME##_GraphNodeRecord* other = kl_##NAME##_graph_node_record(graph, rec->edge.from);                              \
      assert(other != 0);                                                                                                     \
      kl_##NAME##_GraphNode_list_push(out, other->node);                                                                      \
      n++;                                                                                                                    \
      s = rec->next_in;                                                                                                       \
    }                                                                                                                         \
    return n;                                                                                                                 \
  }                                                                                                                           \
  int64_t kl_##NAME##_graph_get_output_nodes(KL_##NAME##_Graph* graph, int64_t node_id, KL_##NAME##_GraphNode_List* out) {    \
    assert(graph->initialized);                                                                                               \
    assert(out != 0 && out->initialized);                                                                                     \
    KL_##NAME##_GraphNodeRecord* node = kl_##NAME##_graph_node_record(graph, node_id);                                        \
    if (node == 0) return 0;                                                                                                  \
    int64_t n = 0;                                                                                                            \
    for (int64_t s = node->out_head; s >= 0;) {                                                                               \
      KL_##NAME##_GraphEdgeRecord* rec = kl_##NAME##_graph_edge_record(graph, s);                                             \
      KL_##NAME##_GraphNodeRecord* other = kl_##NAME##_graph_node_record(graph, rec->edge.to);                                \
      assert(other != 0);                                                                                                     \
      kl_##NAME##_GraphNode_list_push(out, other->node);                                                                      \
      n++;                                                                                                                    \
      s = rec->next_out;                                                                                                      \
    }                                                                                                                         \
    return n;                                                                                                                 \
  }                                                                                                                           \
  /* A node has no incoming (outgoing) edges exactly when its incoming                                                        \
     (outgoing) list is empty, so no edge needs to be visited. */                                                             \
  KL_##NAME##_GraphNode* kl_##NAME##_graph_get_start_node(KL_##NAME##_Graph* graph) {                                         \
    assert(graph->initialized);                                                                                               \
    for (int64_t i = 0; i < graph->nodes.set.length; i++) {                                                                   \
      KL_##NAME##_GraphNodeRecord* rec = (KL_##NAME##_GraphNodeRecord*)kl_binary_sparseset_at(&graph->nodes.set, i);          \
      if (rec->in_head < 0) return &rec->node;                                                                                \
    }                                                                                                                         \
    return 0;                                                                                                                 \
  }                                                                                                                           \
  KL_##NAME##_GraphNode* kl_##NAME##_graph_get_exit_node(KL_##NAME##_Graph* graph) {                                          \
    assert(graph->initialized);                                                                                               \
    for (int64_t i = 0; i < graph->nodes.set.length; i++) {                                                                   \
      KL_##NAME##_GraphNodeRecord* rec = (KL_##NAME##_GraphNodeRecord*)kl_binary_sparseset_at(&graph->nodes.set, i);          \
      if (rec->out_head < 0) return &rec->node;                                                                               \
    }                                                                                                                         \
    return 0;                                                                                                                 \
  }

/* generated */
