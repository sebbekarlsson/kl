#ifndef KL_GRAPH_NAME_H
#define KL_GRAPH_NAME_H
#include <stdint.h>
#include <stdbool.h>
#include <kl/memory/allocator.h>
#include <kl/templates/x__shared.h>
#include <kl/templates/graph/shared.h>
#include <kl/templates/sparse_set/binary_sparse_set.h>
#include <kl/templates/hashmap/hashmap.h>
#include <kl/templates/list/list.h>
#include <kl/templates/list/int64_list.h>

/*
  A graph of typed nodes and typed, directed edges (in the spirit of
  React Flow). T is the per-node payload, U the per-edge payload.

  - Nodes are keyed by a non-negative id. Ids index a sparse array, so keep
    them dense-ish (0..N) rather than hashes or timestamps.
  - Edges are keyed by (type, from, to): two nodes can be linked by several
    edges as long as their types differ.
  - Every edge's endpoints exist: create_edge refuses unknown nodes and
    delete_node also deletes every edge touching the node.

  Pointer stability: node/edge pointers returned by this API are only valid
  until the next create/delete/reset on the same graph (storage may grow, and
  deletes swap the last element into the freed slot). Through such a pointer
  only `data` may be modified: `id`, `type`, `from` and `to` are index keys.

  Iteration order of node_at / edge_at is unspecified and changes on delete.

  Cost: node/edge create, get and delete_edge are O(1) (expected);
  delete_node and the neighbourhood queries are O(degree of the node).
*/

typedef struct {
  T_Y data;
  uint32_t type;
  int64_t from;
  int64_t to;
} KL_NAME_GraphEdge;


typedef struct {
  T_X data;
  uint32_t type;
  int64_t id;
} KL_NAME_GraphNode;

/*
  Internal: what the edge hashmap stores per edge. An edge is identified by
  its hashmap slot index, which stays fixed for as long as the edge exists.
  Each edge is threaded into two doubly-linked lists: its target's incoming
  list (prev_in/next_in) and its source's outgoing list (prev_out/next_out).
  -1 ends a list.
*/
typedef struct {
  KL_NAME_GraphEdge edge;
  int64_t prev_in;
  int64_t next_in;
  int64_t prev_out;
  int64_t next_out;
  /* position of this edge's slot index in edges.dense */
  int64_t dense_index;
} KL_NAME_GraphEdgeRecord;

/* Internal: what the node sparse set stores per node. */
typedef struct {
  KL_NAME_GraphNode node;
  /* first edge (slot index) of the incoming / outgoing list, or -1 */
  int64_t in_head;
  int64_t out_head;
} KL_NAME_GraphNodeRecord;

KL_DEFINE_HASHMAP(NAME_GraphEdgeRecord, KL_NAME_GraphEdgeRecord);
KL_DEFINE_LIST(NAME_GraphNode, KL_NAME_GraphNode);
KL_DEFINE_LIST(NAME_GraphEdge, KL_NAME_GraphEdge);

typedef struct {
  KL_GraphConfig config;

  struct {
    /* of KL_NAME_GraphNodeRecord, keyed by node id */
    KL_BinarySparseSet set;
  } nodes;

  struct {
    /* KL_GraphEdgeKey -> KL_NAME_GraphEdgeRecord */
    KL_NAME_GraphEdgeRecord_Hashmap map;
    /* slot indices of all live edges, for edge_count / edge_at */
    KL_int64_List dense;
  } edges;

  bool initialized;
} KL_NAME_Graph;

bool kl_NAME_graph_init(KL_NAME_Graph* graph, KL_GraphConfig cfg);

void kl_NAME_graph_destroy(KL_NAME_Graph* graph);

void kl_NAME_graph_reset(KL_NAME_Graph* graph);

/* Returns 0 if `id` is negative or a node with this id already exists. */
KL_NAME_GraphNode* kl_NAME_graph_create_node(KL_NAME_Graph* graph, uint32_t type, int64_t id);

KL_NAME_GraphNode* kl_NAME_graph_get_node(KL_NAME_Graph* graph, int64_t id);

/* Also deletes every edge whose `from` or `to` is `id` (O(degree)). */
bool kl_NAME_graph_delete_node(KL_NAME_Graph* graph, int64_t id);

int64_t kl_NAME_graph_node_count(KL_NAME_Graph* graph);

/* 0 <= i < node_count */
KL_NAME_GraphNode* kl_NAME_graph_node_at(KL_NAME_Graph* graph, int64_t i);

/* Returns 0 if the edge already exists or if `from` / `to` is not a node. */
KL_NAME_GraphEdge* kl_NAME_graph_create_edge(KL_NAME_Graph* graph, uint32_t type, int64_t from, int64_t to);

KL_NAME_GraphEdge* kl_NAME_graph_get_edge(KL_NAME_Graph* graph, uint32_t type, int64_t from, int64_t to);

bool kl_NAME_graph_delete_edge(KL_NAME_Graph* graph, uint32_t type, int64_t from, int64_t to);

int64_t kl_NAME_graph_edge_count(KL_NAME_Graph* graph);

/* 0 <= i < edge_count */
KL_NAME_GraphEdge* kl_NAME_graph_edge_at(KL_NAME_Graph* graph, int64_t i);

/*
  Neighbourhood queries. Each one appends copies to `out`, which the caller
  must have initialized (it is not cleared first), and returns how many items
  were appended. O(degree). An unknown `node_id` appends nothing.

  input/output nodes are the endpoints of incoming/outgoing edges, one per
  edge: a node linked by several edges (of different types) is appended once
  per edge, and a self loop makes a node its own input and output.
*/

/* Edges with `to == node_id`. */
int64_t kl_NAME_graph_get_incoming_edges(KL_NAME_Graph* graph, int64_t node_id, KL_NAME_GraphEdge_List* out);

/* Edges with `from == node_id`. */
int64_t kl_NAME_graph_get_outgoing_edges(KL_NAME_Graph* graph, int64_t node_id, KL_NAME_GraphEdge_List* out);

/* get_node(edge.from) for each incoming edge. */
int64_t kl_NAME_graph_get_input_nodes(KL_NAME_Graph* graph, int64_t node_id, KL_NAME_GraphNode_List* out);

/* get_node(edge.to) for each outgoing edge. */
int64_t kl_NAME_graph_get_output_nodes(KL_NAME_Graph* graph, int64_t node_id, KL_NAME_GraphNode_List* out);

/*
  A node with no incoming edges (start) / no outgoing edges (exit), or 0 if
  there is none. A self loop is both incoming and outgoing, so its node is
  neither. When several nodes qualify, which one is returned follows node_at
  order and is unspecified. O(node count), allocates nothing.
*/
KL_NAME_GraphNode* kl_NAME_graph_get_start_node(KL_NAME_Graph* graph);

KL_NAME_GraphNode* kl_NAME_graph_get_exit_node(KL_NAME_Graph* graph);

#endif
