#include <kl/templates/graph/dummy.h>
#include <kl/binary/blob.h>
#include <kl/macros.h>
#include <assert.h>
#include <stdalign.h>
#include <string.h>

KL_IMPL_LIST(NAME_GraphNode, KL_NAME_GraphNode);
KL_IMPL_LIST(NAME_GraphEdge, KL_NAME_GraphEdge);
KL_IMPL_HASHMAP(NAME_GraphEdgeRecord, KL_NAME_GraphEdgeRecord);

static inline KL_NAME_GraphNodeRecord* kl_NAME_graph_node_record(KL_NAME_Graph* graph, int64_t id) {
  return (KL_NAME_GraphNodeRecord*)kl_binary_sparseset_get(&graph->nodes.set, id);
}

static inline KL_NAME_GraphEdgeRecord* kl_NAME_graph_edge_record(KL_NAME_Graph* graph, int64_t slot) {
  return &graph->edges.map.slots.items[slot].value;
}

/* Slot index of the edge, or -1. */
static int64_t kl_NAME_graph_find_edge_slot(KL_NAME_Graph* graph, uint32_t type, int64_t from, int64_t to) {
  KL_GraphEdgeKey key = { .from = from, .to = to, .type = type };
  KL_Blob blob = KL_BLOB_RAW_AUTO(key);
  KL_HashmapHash hash = kl_NAME_GraphEdgeRecord_hashmap_get_hash(&graph->edges.map, blob);
  KL_NAME_GraphEdgeRecord_HashmapSlot* slot =
    kl_NAME_GraphEdgeRecord_hashmap_get_slot(&graph->edges.map, blob, hash, hash.index);
  if (slot == 0) return -1;
  return (int64_t)(slot - graph->edges.map.slots.items);
}

/* Unlinks the edge from both adjacency lists and the dense list, then drops
   it from the hashmap. O(1). */
static void kl_NAME_graph_remove_edge_slot(KL_NAME_Graph* graph, int64_t slot) {
  KL_NAME_GraphEdgeRecord* rec = kl_NAME_graph_edge_record(graph, slot);
  KL_NAME_GraphNodeRecord* src = kl_NAME_graph_node_record(graph, rec->edge.from);
  KL_NAME_GraphNodeRecord* dst = kl_NAME_graph_node_record(graph, rec->edge.to);
  assert(src != 0);
  assert(dst != 0);

  if (rec->prev_out >= 0) {
    kl_NAME_graph_edge_record(graph, rec->prev_out)->next_out = rec->next_out;
  } else {
    assert(src->out_head == slot);
    src->out_head = rec->next_out;
  }
  if (rec->next_out >= 0) {
    kl_NAME_graph_edge_record(graph, rec->next_out)->prev_out = rec->prev_out;
  }

  if (rec->prev_in >= 0) {
    kl_NAME_graph_edge_record(graph, rec->prev_in)->next_in = rec->next_in;
  } else {
    assert(dst->in_head == slot);
    dst->in_head = rec->next_in;
  }
  if (rec->next_in >= 0) {
    kl_NAME_graph_edge_record(graph, rec->next_in)->prev_in = rec->prev_in;
  }

  /* Swap-pop from the dense list; the edge moved into `pos` learns its new
     position. */
  int64_t pos = rec->dense_index;
  assert(graph->edges.dense.items[pos] == slot);
  kl_int64_list_pop_unordered_at(&graph->edges.dense, pos, 0);
  if (pos < graph->edges.dense.length) {
    kl_NAME_graph_edge_record(graph, graph->edges.dense.items[pos])->dense_index = pos;
  }

  KL_GraphEdgeKey key = { .from = rec->edge.from, .to = rec->edge.to, .type = rec->edge.type };
  int unset = kl_NAME_GraphEdgeRecord_hashmap_unset(&graph->edges.map, KL_BLOB_RAW_AUTO(key));
  assert(unset == 1);
  (void)unset;
}

bool kl_NAME_graph_init(KL_NAME_Graph* graph, KL_GraphConfig cfg) {
  if (graph->initialized) return true;
  assert(cfg.allocator != 0);
  assert(cfg.node_capacity > 0);
  assert(cfg.edge_capacity > 0);
  graph->config = cfg;

  kl_binary_sparseset_init(&graph->nodes.set, (KL_BinarySparseSetConfig){
    .sparse_capacity = cfg.node_capacity,
    .dense_capacity = cfg.node_capacity,
    .allocator = cfg.allocator,
    .element_size = sizeof(KL_NAME_GraphNodeRecord),
    .element_alignment = alignof(KL_NAME_GraphNodeRecord)
  });

  /* No track_used_slots: its unset() is a linear scan. edges.dense does the
     same job in O(1). */
  kl_NAME_GraphEdgeRecord_hashmap_init(&graph->edges.map, (KL_HashmapConfig){
    .allocator = cfg.allocator,
    .capacity = KL_MAX(cfg.edge_capacity, cfg.node_capacity) + 103,
    .collision_capacity = 4,
    .track_used_slots = false,
  });

  kl_int64_list_init(&graph->edges.dense, (KL_ListConfig){
    .capacity = cfg.edge_capacity,
    .allocator = cfg.allocator,
  });

  graph->initialized = true;

  return true;
}

void kl_NAME_graph_destroy(KL_NAME_Graph* graph) {
  if (!graph->initialized) return;

  kl_binary_sparseset_destroy(&graph->nodes.set);

  kl_NAME_GraphEdgeRecord_hashmap_destroy(&graph->edges.map);

  kl_int64_list_destroy(&graph->edges.dense);

  memset(graph, 0, sizeof(*graph));
}

void kl_NAME_graph_reset(KL_NAME_Graph* graph) {
  if (!graph->initialized) return;

  kl_binary_sparseset_reset(&graph->nodes.set);

  kl_NAME_GraphEdgeRecord_hashmap_reset(&graph->edges.map);

  kl_int64_list_reset_fast(&graph->edges.dense);
}

KL_NAME_GraphNode* kl_NAME_graph_create_node(KL_NAME_Graph* graph, uint32_t type, int64_t id) {
  assert(graph->initialized);

  if (id < 0) return 0;

  if (kl_binary_sparseset_has(&graph->nodes.set, id)) {
    return 0;
  }

  KL_NAME_GraphNodeRecord* rec = (KL_NAME_GraphNodeRecord*)kl_binary_sparseset_set(&graph->nodes.set, id, 0);
  assert(rec != 0);
  rec->node.id = id;
  rec->node.type = type;
  rec->in_head = -1;
  rec->out_head = -1;

  return &rec->node;
}

KL_NAME_GraphNode* kl_NAME_graph_get_node(KL_NAME_Graph* graph, int64_t id) {
  assert(graph->initialized);
  KL_NAME_GraphNodeRecord* rec = kl_NAME_graph_node_record(graph, id);
  return rec ? &rec->node : 0;
}

bool kl_NAME_graph_delete_node(KL_NAME_Graph* graph, int64_t id) {
  assert(graph->initialized);

  KL_NAME_GraphNodeRecord* rec = kl_NAME_graph_node_record(graph, id);
  if (rec == 0) return false;

  /* Removing edges only touches the hashmap and the dense list, never the
     node set, so `rec` stays valid. A self loop sits in both lists and goes
     with the first. */
  while (rec->out_head >= 0) kl_NAME_graph_remove_edge_slot(graph, rec->out_head);
  while (rec->in_head >= 0) kl_NAME_graph_remove_edge_slot(graph, rec->in_head);

  bool removed = kl_binary_sparseset_remove(&graph->nodes.set, id);
  assert(removed);
  return removed;
}

int64_t kl_NAME_graph_node_count(KL_NAME_Graph* graph) {
  assert(graph->initialized);
  return graph->nodes.set.length;
}

KL_NAME_GraphNode* kl_NAME_graph_node_at(KL_NAME_Graph* graph, int64_t i) {
  assert(graph->initialized);
  assert(i >= 0 && i < graph->nodes.set.length);
  return &((KL_NAME_GraphNodeRecord*)kl_binary_sparseset_at(&graph->nodes.set, i))->node;
}

KL_NAME_GraphEdge* kl_NAME_graph_create_edge(KL_NAME_Graph* graph, uint32_t type, int64_t from, int64_t to) {
  assert(graph->initialized);

  KL_NAME_GraphNodeRecord* src = kl_NAME_graph_node_record(graph, from);
  if (src == 0) return 0;
  KL_NAME_GraphNodeRecord* dst = kl_NAME_graph_node_record(graph, to);
  if (dst == 0) return 0;

  if (kl_NAME_graph_find_edge_slot(graph, type, from, to) >= 0) return 0;

  /* Push-front into src's outgoing list and dst's incoming list. Both heads
     are read before either is written, so a self loop (src == dst) works. */
  KL_NAME_GraphEdgeRecord rec = {
    .edge = { .from = from, .to = to, .type = type },
    .prev_in = -1,
    .next_in = dst->in_head,
    .prev_out = -1,
    .next_out = src->out_head,
    .dense_index = graph->edges.dense.length,
  };

  KL_GraphEdgeKey key = { .from = from, .to = to, .type = type };
  int64_t slot = kl_NAME_GraphEdgeRecord_hashmap_set(&graph->edges.map, KL_BLOB_RAW_AUTO(key), rec);
  if (slot < 0) return 0;

  if (rec.next_out >= 0) kl_NAME_graph_edge_record(graph, rec.next_out)->prev_out = slot;
  src->out_head = slot;
  if (rec.next_in >= 0) kl_NAME_graph_edge_record(graph, rec.next_in)->prev_in = slot;
  dst->in_head = slot;

  kl_int64_list_push(&graph->edges.dense, slot);

  return &kl_NAME_graph_edge_record(graph, slot)->edge;
}

KL_NAME_GraphEdge* kl_NAME_graph_get_edge(KL_NAME_Graph* graph, uint32_t type, int64_t from, int64_t to) {
  assert(graph->initialized);

  int64_t slot = kl_NAME_graph_find_edge_slot(graph, type, from, to);
  if (slot < 0) return 0;

  KL_NAME_GraphEdge* edge = &kl_NAME_graph_edge_record(graph, slot)->edge;
  assert(edge->from == from);
  assert(edge->to == to);
  assert(edge->type == type);

  return edge;
}

bool kl_NAME_graph_delete_edge(KL_NAME_Graph* graph, uint32_t type, int64_t from, int64_t to) {
  assert(graph->initialized);

  int64_t slot = kl_NAME_graph_find_edge_slot(graph, type, from, to);
  if (slot < 0) return false;

  kl_NAME_graph_remove_edge_slot(graph, slot);
  return true;
}

int64_t kl_NAME_graph_edge_count(KL_NAME_Graph* graph) {
  assert(graph->initialized);
  return graph->edges.dense.length;
}

KL_NAME_GraphEdge* kl_NAME_graph_edge_at(KL_NAME_Graph* graph, int64_t i) {
  assert(graph->initialized);
  assert(i >= 0 && i < graph->edges.dense.length);
  return &kl_NAME_graph_edge_record(graph, graph->edges.dense.items[i])->edge;
}

int64_t kl_NAME_graph_get_incoming_edges(KL_NAME_Graph* graph, int64_t node_id, KL_NAME_GraphEdge_List* out) {
  assert(graph->initialized);
  assert(out != 0 && out->initialized);

  KL_NAME_GraphNodeRecord* node = kl_NAME_graph_node_record(graph, node_id);
  if (node == 0) return 0;

  int64_t n = 0;
  for (int64_t s = node->in_head; s >= 0;) {
    KL_NAME_GraphEdgeRecord* rec = kl_NAME_graph_edge_record(graph, s);
    assert(rec->edge.to == node_id);
    kl_NAME_GraphEdge_list_push(out, rec->edge);
    n++;
    s = rec->next_in;
  }
  return n;
}

int64_t kl_NAME_graph_get_outgoing_edges(KL_NAME_Graph* graph, int64_t node_id, KL_NAME_GraphEdge_List* out) {
  assert(graph->initialized);
  assert(out != 0 && out->initialized);

  KL_NAME_GraphNodeRecord* node = kl_NAME_graph_node_record(graph, node_id);
  if (node == 0) return 0;

  int64_t n = 0;
  for (int64_t s = node->out_head; s >= 0;) {
    KL_NAME_GraphEdgeRecord* rec = kl_NAME_graph_edge_record(graph, s);
    assert(rec->edge.from == node_id);
    kl_NAME_GraphEdge_list_push(out, rec->edge);
    n++;
    s = rec->next_out;
  }
  return n;
}

int64_t kl_NAME_graph_get_input_nodes(KL_NAME_Graph* graph, int64_t node_id, KL_NAME_GraphNode_List* out) {
  assert(graph->initialized);
  assert(out != 0 && out->initialized);

  KL_NAME_GraphNodeRecord* node = kl_NAME_graph_node_record(graph, node_id);
  if (node == 0) return 0;

  int64_t n = 0;
  for (int64_t s = node->in_head; s >= 0;) {
    KL_NAME_GraphEdgeRecord* rec = kl_NAME_graph_edge_record(graph, s);
    KL_NAME_GraphNodeRecord* other = kl_NAME_graph_node_record(graph, rec->edge.from);
    assert(other != 0);
    kl_NAME_GraphNode_list_push(out, other->node);
    n++;
    s = rec->next_in;
  }
  return n;
}

int64_t kl_NAME_graph_get_output_nodes(KL_NAME_Graph* graph, int64_t node_id, KL_NAME_GraphNode_List* out) {
  assert(graph->initialized);
  assert(out != 0 && out->initialized);

  KL_NAME_GraphNodeRecord* node = kl_NAME_graph_node_record(graph, node_id);
  if (node == 0) return 0;

  int64_t n = 0;
  for (int64_t s = node->out_head; s >= 0;) {
    KL_NAME_GraphEdgeRecord* rec = kl_NAME_graph_edge_record(graph, s);
    KL_NAME_GraphNodeRecord* other = kl_NAME_graph_node_record(graph, rec->edge.to);
    assert(other != 0);
    kl_NAME_GraphNode_list_push(out, other->node);
    n++;
    s = rec->next_out;
  }
  return n;
}

/* A node has no incoming (outgoing) edges exactly when its incoming
   (outgoing) list is empty, so no edge needs to be visited. */
KL_NAME_GraphNode* kl_NAME_graph_get_start_node(KL_NAME_Graph* graph) {
  assert(graph->initialized);

  for (int64_t i = 0; i < graph->nodes.set.length; i++) {
    KL_NAME_GraphNodeRecord* rec = (KL_NAME_GraphNodeRecord*)kl_binary_sparseset_at(&graph->nodes.set, i);
    if (rec->in_head < 0) return &rec->node;
  }

  return 0;
}

KL_NAME_GraphNode* kl_NAME_graph_get_exit_node(KL_NAME_Graph* graph) {
  assert(graph->initialized);

  for (int64_t i = 0; i < graph->nodes.set.length; i++) {
    KL_NAME_GraphNodeRecord* rec = (KL_NAME_GraphNodeRecord*)kl_binary_sparseset_at(&graph->nodes.set, i);
    if (rec->out_head < 0) return &rec->node;
  }

  return 0;
}
