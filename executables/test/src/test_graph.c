#include <test/tests.h>

// ---------- graph ----------

typedef enum {
  KL_TEST_NODE_INPUT = 1,
  KL_TEST_NODE_DEFAULT = 2,
  KL_TEST_NODE_OUTPUT = 3,
} KL_TestFlowNodeType;

typedef enum {
  KL_TEST_EDGE_DEFAULT = 1,
  KL_TEST_EDGE_STEP = 2,
} KL_TestFlowEdgeType;

// Distinct, non-int payload types for nodes and edges, so a mix-up between
// the T (node) and U (edge) template parameters fails to compile or fails
// the round-trip assertions below.
typedef struct {
  float x;
  float y;
  const char* label;
} KL_TestFlowNodeData;

typedef struct {
  double weight;
  bool animated;
} KL_TestFlowEdgeData;

KL_DEFINE_GRAPH(testflow, KL_TestFlowNodeData, KL_TestFlowEdgeData)
KL_IMPL_GRAPH(testflow, KL_TestFlowNodeData, KL_TestFlowEdgeData)

// Second instantiation with primitive payloads: exercises the macro with a
// different NAME in the same translation unit.
KL_DEFINE_GRAPH(testprim, int64_t, float)
KL_IMPL_GRAPH(testprim, int64_t, float)

#define KL_TEST_GRAPH_EXPECT_LABEL(A, B) \
  KL_TEST_ASSERT((A) != 0 && strcmp((A), (B)) == 0, "expected " KL_TEST_STR(A) " to be " KL_TEST_STR(B))

typedef struct {
  KL_Allocator a;
  KL_testflow_Graph g;
} KL_TestGraph;

static void kl_test_graph_setup_ex(KL_TestGraph* fx, int64_t node_capacity, int64_t edge_capacity, bool track_allocations) {
  kl_allocator_init(&fx->a, (KL_AllocatorConfig){
    .capacity = 256 * 1024,
    .track_allocations = track_allocations,
  });
  fx->g = (KL_testflow_Graph){0};
  bool ok = kl_testflow_graph_init(&fx->g, (KL_GraphConfig){
    .node_capacity = node_capacity,
    .edge_capacity = edge_capacity,
    .allocator = &fx->a,
  });
  assert(ok);
}

static void kl_test_graph_setup(KL_TestGraph* fx, int64_t node_capacity, int64_t edge_capacity) {
  kl_test_graph_setup_ex(fx, node_capacity, edge_capacity, false);
}

static void kl_test_graph_teardown(KL_TestGraph* fx) {
  kl_testflow_graph_destroy(&fx->g);
  kl_allocator_destroy(&fx->a);
}

// Counts how many times the edge (type, from, to) shows up via edge_at.
static int64_t kl_test_graph_count_edge_in_iteration(KL_testflow_Graph* g, uint32_t type, int64_t from, int64_t to) {
  int64_t n = 0;
  for (int64_t i = 0; i < kl_testflow_graph_edge_count(g); i++) {
    KL_testflow_GraphEdge* e = kl_testflow_graph_edge_at(g, i);
    if (e->type == type && e->from == from && e->to == to) n++;
  }
  return n;
}

void test_graph_init_destroy() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);

  KL_TEST_ASSERT(fx.g.initialized == true, "initialized after init");
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_node_count(&fx.g), 0);
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_edge_count(&fx.g), 0);

  kl_testflow_graph_destroy(&fx.g);
  KL_TEST_ASSERT(fx.g.initialized == false, "initialized cleared after destroy");

  // destroying twice is a no-op
  kl_testflow_graph_destroy(&fx.g);

  kl_allocator_destroy(&fx.a);
}

void test_graph_double_init_is_noop() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);

  KL_TEST_ASSERT(kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_INPUT, 1) != 0, "create node");

  bool ok = kl_testflow_graph_init(&fx.g, (KL_GraphConfig){
    .node_capacity = 9999,
    .edge_capacity = 9999,
    .allocator = &fx.a,
  });
  KL_TEST_ASSERT(ok, "second init reports success");
  KL_TEST_EXPECT_EQ_INT((int)fx.g.config.node_capacity, 8);
  KL_TEST_ASSERT(kl_testflow_graph_get_node(&fx.g, 1) != 0, "second init keeps existing nodes");

  kl_test_graph_teardown(&fx);
}

void test_graph_create_and_get_node() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);

  KL_testflow_GraphNode* n = kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_INPUT, 3);
  KL_TEST_ASSERT(n != 0, "create returns a node");
  KL_TEST_EXPECT_EQ_INT(n->id, 3);
  KL_TEST_EXPECT_EQ_INT((int)n->type, (int)KL_TEST_NODE_INPUT);
  KL_TEST_ASSERT(n->data.x == 0.0f && n->data.y == 0.0f && n->data.label == 0, "node data is zero-initialized");

  n->data = (KL_TestFlowNodeData){ .x = 10.5f, .y = -4.0f, .label = "Input" };

  KL_testflow_GraphNode* got = kl_testflow_graph_get_node(&fx.g, 3);
  KL_TEST_ASSERT(got != 0, "get finds the node");
  KL_TEST_EXPECT_EQ_INT(got->id, 3);
  KL_TEST_EXPECT_EQ_INT((int)got->type, (int)KL_TEST_NODE_INPUT);
  KL_TEST_ASSERT(got->data.x == 10.5f, "data.x round-trips");
  KL_TEST_ASSERT(got->data.y == -4.0f, "data.y round-trips");
  KL_TEST_GRAPH_EXPECT_LABEL(got->data.label, "Input");
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_node_count(&fx.g), 1);

  kl_test_graph_teardown(&fx);
}

void test_graph_create_node_rejects_duplicate_and_negative_id() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);

  KL_testflow_GraphNode* n = kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_INPUT, 1);
  KL_TEST_ASSERT(n != 0, "first create succeeds");
  n->data.label = "original";

  KL_TEST_ASSERT(kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_OUTPUT, 1) == 0, "duplicate id is rejected");
  KL_testflow_GraphNode* got = kl_testflow_graph_get_node(&fx.g, 1);
  KL_TEST_EXPECT_EQ_INT((int)got->type, (int)KL_TEST_NODE_INPUT);
  KL_TEST_GRAPH_EXPECT_LABEL(got->data.label, "original");

  KL_TEST_ASSERT(kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_INPUT, -1) == 0, "negative id is rejected");
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_node_count(&fx.g), 1);

  kl_test_graph_teardown(&fx);
}

void test_graph_get_missing_node_returns_null() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);

  KL_TEST_ASSERT(kl_testflow_graph_get_node(&fx.g, 0) == 0, "empty graph");
  kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_INPUT, 0);
  KL_TEST_ASSERT(kl_testflow_graph_get_node(&fx.g, 1) == 0, "unused id within capacity");
  KL_TEST_ASSERT(kl_testflow_graph_get_node(&fx.g, 100000) == 0, "id beyond capacity");
  KL_TEST_ASSERT(kl_testflow_graph_get_node(&fx.g, -5) == 0, "negative id");

  kl_test_graph_teardown(&fx);
}

void test_graph_node_ids_beyond_capacity_grow() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 2, 2);

  for (int64_t i = 0; i < 100; i++) {
    KL_testflow_GraphNode* n = kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, i * 7);
    KL_TEST_ASSERT(n != 0, "create node past initial capacity");
    n->data.x = (float)i;
  }
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_node_count(&fx.g), 100);

  for (int64_t i = 0; i < 100; i++) {
    KL_testflow_GraphNode* n = kl_testflow_graph_get_node(&fx.g, i * 7);
    KL_TEST_ASSERT(n != 0, "node survives growth");
    KL_TEST_EXPECT_EQ_INT(n->id, i * 7);
    KL_TEST_ASSERT(n->data.x == (float)i, "node data survives growth");
  }

  kl_test_graph_teardown(&fx);
}

void test_graph_delete_node() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);

  for (int64_t i = 0; i < 5; i++) {
    KL_testflow_GraphNode* n = kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, i);
    n->data.x = (float)(i * 10);
  }

  // Deleting a middle node swaps the last one into its slot: the moved
  // node must still be found by id with its data intact.
  KL_TEST_ASSERT(kl_testflow_graph_delete_node(&fx.g, 1), "delete existing node");
  KL_TEST_ASSERT(kl_testflow_graph_get_node(&fx.g, 1) == 0, "deleted node is gone");
  KL_TEST_ASSERT(!kl_testflow_graph_delete_node(&fx.g, 1), "deleting twice returns false");
  KL_TEST_ASSERT(!kl_testflow_graph_delete_node(&fx.g, 42), "deleting unknown id returns false");
  KL_TEST_ASSERT(!kl_testflow_graph_delete_node(&fx.g, -1), "deleting negative id returns false");
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_node_count(&fx.g), 4);

  int64_t remaining[] = { 0, 2, 3, 4 };
  for (size_t i = 0; i < KL_ARRAY_LEN(remaining); i++) {
    KL_testflow_GraphNode* n = kl_testflow_graph_get_node(&fx.g, remaining[i]);
    KL_TEST_ASSERT(n != 0, "other nodes survive");
    KL_TEST_EXPECT_EQ_INT(n->id, remaining[i]);
    KL_TEST_ASSERT(n->data.x == (float)(remaining[i] * 10), "other nodes keep their data");
  }

  // the id can be reused
  KL_testflow_GraphNode* again = kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_OUTPUT, 1);
  KL_TEST_ASSERT(again != 0, "deleted id can be reused");
  KL_TEST_ASSERT(again->data.x == 0.0f, "reused id starts with zeroed data");

  kl_test_graph_teardown(&fx);
}

void test_graph_node_iteration_visits_each_once() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 4, 4);

  enum { N = 50 };
  for (int64_t i = 0; i < N; i++) kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, i);
  for (int64_t i = 0; i < N; i += 3) kl_testflow_graph_delete_node(&fx.g, i);

  int seen[N] = {0};
  int64_t count = kl_testflow_graph_node_count(&fx.g);
  for (int64_t i = 0; i < count; i++) {
    KL_testflow_GraphNode* n = kl_testflow_graph_node_at(&fx.g, i);
    KL_TEST_ASSERT(n->id >= 0 && n->id < N, "iterated id is in range");
    seen[n->id]++;
  }
  for (int64_t i = 0; i < N; i++) {
    KL_TEST_EXPECT_EQ_INT(seen[i], (i % 3 == 0) ? 0 : 1);
  }

  kl_test_graph_teardown(&fx);
}

void test_graph_create_and_get_edge() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);
  kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_INPUT, 1);
  kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_OUTPUT, 2);

  KL_testflow_GraphEdge* e = kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 1, 2);
  KL_TEST_ASSERT(e != 0, "create returns an edge");
  KL_TEST_EXPECT_EQ_INT(e->from, 1);
  KL_TEST_EXPECT_EQ_INT(e->to, 2);
  KL_TEST_EXPECT_EQ_INT((int)e->type, (int)KL_TEST_EDGE_DEFAULT);
  KL_TEST_ASSERT(e->data.weight == 0.0 && e->data.animated == false, "edge data is zero-initialized");

  e->data = (KL_TestFlowEdgeData){ .weight = 0.25, .animated = true };

  KL_testflow_GraphEdge* got = kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 1, 2);
  KL_TEST_ASSERT(got != 0, "get finds the edge");
  KL_TEST_ASSERT(got->data.weight == 0.25, "data.weight round-trips");
  KL_TEST_ASSERT(got->data.animated == true, "data.animated round-trips");
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_edge_count(&fx.g), 1);

  kl_test_graph_teardown(&fx);
}

void test_graph_edge_requires_existing_endpoints() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);
  kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_INPUT, 1);

  KL_TEST_ASSERT(kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 1, 2) == 0, "missing target");
  KL_TEST_ASSERT(kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 2, 1) == 0, "missing source");
  KL_TEST_ASSERT(kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, -1, 1) == 0, "negative source");
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_edge_count(&fx.g), 0);

  kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_OUTPUT, 2);
  KL_TEST_ASSERT(kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 1, 2) != 0, "succeeds once both exist");

  kl_test_graph_teardown(&fx);
}

void test_graph_edge_identity_is_type_from_to(KL_TestFunctionContext* ctx) {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);
  kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_INPUT, 1);
  kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_OUTPUT, 2);

  KL_TEST_IT(ctx, "rejects an exact duplicate");
  {
    KL_testflow_GraphEdge* e = kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 1, 2);
    KL_TEST_ASSERT(e != 0, "first create succeeds");
    e->data.weight = 7.0;
    KL_TEST_ASSERT(kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 1, 2) == 0, "duplicate rejected");
    KL_TEST_ASSERT(kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 1, 2)->data.weight == 7.0, "duplicate attempt keeps data");
  }
  KL_TEST_IT_END(ctx);

  KL_TEST_IT(ctx, "direction matters");
  {
    KL_TEST_ASSERT(kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 2, 1) == 0, "reverse edge not implied");
    KL_testflow_GraphEdge* rev = kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 2, 1);
    KL_TEST_ASSERT(rev != 0, "reverse edge can be created");
    KL_TEST_ASSERT(rev->data.weight == 0.0, "reverse edge has its own data");
  }
  KL_TEST_IT_END(ctx);

  KL_TEST_IT(ctx, "type distinguishes parallel edges");
  {
    KL_TEST_ASSERT(kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_STEP, 1, 2) == 0, "other type not implied");
    KL_testflow_GraphEdge* step = kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_STEP, 1, 2);
    KL_TEST_ASSERT(step != 0, "same endpoints, different type");
    step->data.weight = 3.0;
    KL_TEST_ASSERT(kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 1, 2)->data.weight == 7.0, "default edge unaffected");
    KL_TEST_ASSERT(kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_STEP, 1, 2)->data.weight == 3.0, "step edge separate");
  }
  KL_TEST_IT_END(ctx);

  KL_TEST_IT(ctx, "self loops are allowed");
  {
    KL_TEST_ASSERT(kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 1, 1) != 0, "self loop");
    KL_TEST_ASSERT(kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 1, 1) != 0, "self loop found");
  }
  KL_TEST_IT_END(ctx);

  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_edge_count(&fx.g), 4);

  kl_test_graph_teardown(&fx);
}

void test_graph_delete_edge() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);
  for (int64_t i = 0; i < 3; i++) kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, i);
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 0, 1)->data.weight = 1.0;
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 1, 2)->data.weight = 2.0;
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_STEP, 0, 1)->data.weight = 3.0;

  KL_TEST_ASSERT(kl_testflow_graph_delete_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 0, 1), "delete existing edge");
  KL_TEST_ASSERT(kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 0, 1) == 0, "deleted edge is gone");
  KL_TEST_ASSERT(!kl_testflow_graph_delete_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 0, 1), "deleting twice returns false");
  KL_TEST_ASSERT(!kl_testflow_graph_delete_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 2, 0), "deleting unknown edge returns false");
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_edge_count(&fx.g), 2);

  KL_TEST_ASSERT(kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 1, 2)->data.weight == 2.0, "other edge survives");
  KL_TEST_ASSERT(kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_STEP, 0, 1)->data.weight == 3.0, "parallel edge survives");
  KL_TEST_ASSERT(kl_testflow_graph_get_node(&fx.g, 0) != 0 && kl_testflow_graph_get_node(&fx.g, 1) != 0, "endpoints survive");

  KL_testflow_GraphEdge* again = kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 0, 1);
  KL_TEST_ASSERT(again != 0, "deleted edge can be recreated");
  KL_TEST_ASSERT(again->data.weight == 0.0, "recreated edge starts with zeroed data");

  kl_test_graph_teardown(&fx);
}

void test_graph_delete_node_removes_connected_edges() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);

  //   0 -> 1 -> 2
  //   3 -> 1, 1 -> 1 (self loop), 1 =step=> 3
  //   0 -> 2, 2 -> 3 (unrelated to 1)
  for (int64_t i = 0; i < 4; i++) kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, i);
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 0, 1);
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 1, 2);
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 3, 1);
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 1, 1);
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_STEP, 1, 3);
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 0, 2)->data.weight = 5.0;
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 2, 3)->data.weight = 6.0;
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_edge_count(&fx.g), 7);

  KL_TEST_ASSERT(kl_testflow_graph_delete_node(&fx.g, 1), "delete hub node");

  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_edge_count(&fx.g), 2);
  KL_TEST_ASSERT(kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 0, 1) == 0, "incoming edge removed");
  KL_TEST_ASSERT(kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 1, 2) == 0, "outgoing edge removed");
  KL_TEST_ASSERT(kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 3, 1) == 0, "second incoming edge removed");
  KL_TEST_ASSERT(kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 1, 1) == 0, "self loop removed");
  KL_TEST_ASSERT(kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_STEP, 1, 3) == 0, "typed outgoing edge removed");
  KL_TEST_ASSERT(kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 0, 2)->data.weight == 5.0, "unrelated edge kept");
  KL_TEST_ASSERT(kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 2, 3)->data.weight == 6.0, "unrelated edge kept");

  // no edge seen through iteration may reference the deleted node
  for (int64_t i = 0; i < kl_testflow_graph_edge_count(&fx.g); i++) {
    KL_testflow_GraphEdge* e = kl_testflow_graph_edge_at(&fx.g, i);
    KL_TEST_ASSERT(e->from != 1 && e->to != 1, "no dangling edges in iteration");
  }

  // re-creating the node must not resurrect its old edges
  kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, 1);
  KL_TEST_ASSERT(kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 0, 1) == 0, "old edges stay gone");
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_edge_count(&fx.g), 2);

  kl_test_graph_teardown(&fx);
}

void test_graph_many_edges_survive_collisions() {
  KL_TestGraph fx = {0};
  // Tiny capacities force the edge hashmap to chain and grow its slot array.
  kl_test_graph_setup(&fx, 2, 2);

  enum { N = 40 };
  for (int64_t i = 0; i < N; i++) kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, i);

  // A complete directed graph minus self loops: N*(N-1) edges.
  for (int64_t a = 0; a < N; a++) {
    for (int64_t b = 0; b < N; b++) {
      if (a == b) continue;
      KL_testflow_GraphEdge* e = kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, a, b);
      KL_TEST_ASSERT(e != 0, "create edge");
      e->data.weight = (double)(a * N + b);
    }
  }
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_edge_count(&fx.g), N * (N - 1));

  for (int64_t a = 0; a < N; a++) {
    for (int64_t b = 0; b < N; b++) {
      KL_testflow_GraphEdge* e = kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_DEFAULT, a, b);
      if (a == b) {
        KL_TEST_ASSERT(e == 0, "no self loop was created");
        continue;
      }
      KL_TEST_ASSERT(e != 0, "edge found after growth");
      KL_TEST_ASSERT(e->from == a && e->to == b, "edge endpoints intact");
      KL_TEST_ASSERT(e->data.weight == (double)(a * N + b), "edge data intact");
    }
  }

  kl_test_graph_teardown(&fx);
}

void test_graph_edge_iteration_visits_each_once() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);

  enum { N = 10 };
  for (int64_t i = 0; i < N; i++) kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, i);
  // a chain 0->1->...->9 plus a step edge back from each node to 0
  for (int64_t i = 0; i + 1 < N; i++) kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, i, i + 1);
  for (int64_t i = 1; i < N; i++) kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_STEP, i, 0);
  kl_testflow_graph_delete_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 4, 5);
  kl_testflow_graph_delete_edge(&fx.g, KL_TEST_EDGE_STEP, 7, 0);

  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_edge_count(&fx.g), 2 * (N - 1) - 2);

  for (int64_t i = 0; i + 1 < N; i++) {
    int64_t want = (i == 4) ? 0 : 1;
    KL_TEST_EXPECT_EQ_INT(kl_test_graph_count_edge_in_iteration(&fx.g, KL_TEST_EDGE_DEFAULT, i, i + 1), want);
  }
  for (int64_t i = 1; i < N; i++) {
    int64_t want = (i == 7) ? 0 : 1;
    KL_TEST_EXPECT_EQ_INT(kl_test_graph_count_edge_in_iteration(&fx.g, KL_TEST_EDGE_STEP, i, 0), want);
  }

  kl_test_graph_teardown(&fx);
}

void test_graph_reset() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);

  for (int64_t i = 0; i < 4; i++) kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, i);
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 0, 1);
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 2, 3);

  kl_testflow_graph_reset(&fx.g);

  KL_TEST_ASSERT(fx.g.initialized, "still initialized after reset");
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_node_count(&fx.g), 0);
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_edge_count(&fx.g), 0);
  KL_TEST_ASSERT(kl_testflow_graph_get_node(&fx.g, 0) == 0, "nodes cleared");
  KL_TEST_ASSERT(kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 0, 1) == 0, "edges cleared");

  // usable after reset
  kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_INPUT, 0);
  kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_OUTPUT, 1);
  KL_TEST_ASSERT(kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 0, 1) != 0, "edge after reset");
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_node_count(&fx.g), 2);
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_edge_count(&fx.g), 1);

  kl_test_graph_teardown(&fx);
}

void test_graph_churn_with_tracking_allocator() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup_ex(&fx, 4, 4, true);

  // Repeatedly build and tear down a small flow: nodes and edges are
  // created, connected and deleted many times over the same ids.
  for (int round = 0; round < 200; round++) {
    for (int64_t i = 0; i < 6; i++) {
      KL_TEST_ASSERT(kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, i) != 0, "create node");
    }
    for (int64_t i = 0; i + 1 < 6; i++) {
      KL_TEST_ASSERT(kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, i, i + 1) != 0, "create edge");
    }
    KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_edge_count(&fx.g), 5);
    for (int64_t i = 0; i < 6; i++) {
      KL_TEST_ASSERT(kl_testflow_graph_delete_node(&fx.g, i), "delete node");
    }
    KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_node_count(&fx.g), 0);
    KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_edge_count(&fx.g), 0);
  }

  kl_test_graph_teardown(&fx);
}

void test_graph_primitive_payloads() {
  KL_Allocator a = {0};
  kl_allocator_init(&a, (KL_AllocatorConfig){ .capacity = 64 * 1024 });
  KL_testprim_Graph g = {0};
  kl_testprim_graph_init(&g, (KL_GraphConfig){
    .node_capacity = 4,
    .edge_capacity = 4,
    .allocator = &a,
  });

  KL_testprim_GraphNode* n = kl_testprim_graph_create_node(&g, 0, 10);
  n->data = INT64_MAX;
  kl_testprim_graph_create_node(&g, 0, 11);
  KL_testprim_GraphEdge* e = kl_testprim_graph_create_edge(&g, 0, 10, 11);
  e->data = 1.5f;

  KL_TEST_ASSERT(kl_testprim_graph_get_node(&g, 10)->data == INT64_MAX, "int64 node payload");
  KL_TEST_ASSERT(kl_testprim_graph_get_edge(&g, 0, 10, 11)->data == 1.5f, "float edge payload");

  kl_testprim_graph_destroy(&g);
  kl_allocator_destroy(&a);
}

void test_graph_flow_scenario() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);

  // input(1) -> transform(2) -> output(3), with a step edge input -> output
  KL_testflow_GraphNode* in = kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_INPUT, 1);
  in->data = (KL_TestFlowNodeData){ .x = 0, .y = 0, .label = "in" };
  KL_testflow_GraphNode* mid = kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, 2);
  mid->data = (KL_TestFlowNodeData){ .x = 200, .y = 0, .label = "transform" };
  KL_testflow_GraphNode* out = kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_OUTPUT, 3);
  out->data = (KL_TestFlowNodeData){ .x = 400, .y = 0, .label = "out" };

  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 1, 2)->data.animated = true;
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 2, 3);
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_STEP, 1, 3);

  // "drag" the middle node
  KL_testflow_GraphNode* drag = kl_testflow_graph_get_node(&fx.g, 2);
  drag->data.x += 15.0f;
  drag->data.y -= 30.0f;

  // remove it, as if the user pressed backspace on it
  KL_TEST_ASSERT(kl_testflow_graph_delete_node(&fx.g, 2), "delete middle node");
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_node_count(&fx.g), 2);
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_edge_count(&fx.g), 1);
  KL_TEST_ASSERT(kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_STEP, 1, 3) != 0, "bypass edge survives");

  // reconnect with a fresh node
  KL_testflow_GraphNode* mid2 = kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, 4);
  mid2->data.label = "transform2";
  KL_TEST_ASSERT(kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 1, 4) != 0, "connect in -> mid2");
  KL_TEST_ASSERT(kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 4, 3) != 0, "connect mid2 -> out");
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_edge_count(&fx.g), 3);

  KL_TEST_GRAPH_EXPECT_LABEL(kl_testflow_graph_get_node(&fx.g, 1)->data.label, "in");
  KL_TEST_GRAPH_EXPECT_LABEL(kl_testflow_graph_get_node(&fx.g, 3)->data.label, "out");
  KL_TEST_GRAPH_EXPECT_LABEL(kl_testflow_graph_get_node(&fx.g, 4)->data.label, "transform2");

  kl_test_graph_teardown(&fx);
}

// ---------- graph: neighbourhood queries ----------

// Graph used by the neighbourhood tests:
//
//   0 -> 2,  1 -> 2,  1 =step=> 2,  2 -> 2 (self loop),
//   2 -> 3,  2 -> 4,  3 -> 4 (unrelated to 2),  5 isolated
static void kl_test_graph_build_neighbourhood(KL_testflow_Graph* g) {
  for (int64_t i = 0; i < 6; i++) {
    KL_testflow_GraphNode* n = kl_testflow_graph_create_node(g, KL_TEST_NODE_DEFAULT, i);
    n->data.x = (float)(i * 100);
  }
  kl_testflow_graph_create_edge(g, KL_TEST_EDGE_DEFAULT, 0, 2)->data.weight = 1.0;
  kl_testflow_graph_create_edge(g, KL_TEST_EDGE_DEFAULT, 1, 2)->data.weight = 2.0;
  kl_testflow_graph_create_edge(g, KL_TEST_EDGE_STEP, 1, 2)->data.weight = 3.0;
  kl_testflow_graph_create_edge(g, KL_TEST_EDGE_DEFAULT, 2, 2)->data.weight = 4.0;
  kl_testflow_graph_create_edge(g, KL_TEST_EDGE_DEFAULT, 2, 3)->data.weight = 5.0;
  kl_testflow_graph_create_edge(g, KL_TEST_EDGE_DEFAULT, 2, 4)->data.weight = 6.0;
  kl_testflow_graph_create_edge(g, KL_TEST_EDGE_DEFAULT, 3, 4)->data.weight = 7.0;
}

// How many entries of `list` equal the edge (type, from, to) and carry `weight`.
static int64_t kl_test_graph_count_edge_in_list(KL_testflow_GraphEdge_List* list, uint32_t type, int64_t from, int64_t to, double weight) {
  int64_t n = 0;
  for (int64_t i = 0; i < list->length; i++) {
    KL_testflow_GraphEdge* e = &list->items[i];
    if (e->type == type && e->from == from && e->to == to && e->data.weight == weight) n++;
  }
  return n;
}

// How many entries of `list` are node `id` with its expected payload.
static int64_t kl_test_graph_count_node_in_list(KL_testflow_GraphNode_List* list, int64_t id) {
  int64_t n = 0;
  for (int64_t i = 0; i < list->length; i++) {
    KL_testflow_GraphNode* node = &list->items[i];
    if (node->id == id && node->data.x == (float)(id * 100)) n++;
  }
  return n;
}

void test_graph_get_incoming_edges() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);
  kl_test_graph_build_neighbourhood(&fx.g);

  KL_testflow_GraphEdge_List out = {0};
  kl_testflow_GraphEdge_list_init(&out, (KL_ListConfig){ .capacity = 4, .allocator = &fx.a });

  int64_t n = kl_testflow_graph_get_incoming_edges(&fx.g, 2, &out);
  KL_TEST_EXPECT_EQ_INT(n, 4);
  KL_TEST_EXPECT_EQ_INT(out.length, 4);
  KL_TEST_EXPECT_EQ_INT(kl_test_graph_count_edge_in_list(&out, KL_TEST_EDGE_DEFAULT, 0, 2, 1.0), 1);
  KL_TEST_EXPECT_EQ_INT(kl_test_graph_count_edge_in_list(&out, KL_TEST_EDGE_DEFAULT, 1, 2, 2.0), 1);
  KL_TEST_EXPECT_EQ_INT(kl_test_graph_count_edge_in_list(&out, KL_TEST_EDGE_STEP, 1, 2, 3.0), 1);
  KL_TEST_EXPECT_EQ_INT(kl_test_graph_count_edge_in_list(&out, KL_TEST_EDGE_DEFAULT, 2, 2, 4.0), 1);

  kl_testflow_GraphEdge_list_destroy(&out);
  kl_test_graph_teardown(&fx);
}

void test_graph_get_outgoing_edges() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);
  kl_test_graph_build_neighbourhood(&fx.g);

  KL_testflow_GraphEdge_List out = {0};
  kl_testflow_GraphEdge_list_init(&out, (KL_ListConfig){ .capacity = 4, .allocator = &fx.a });

  int64_t n = kl_testflow_graph_get_outgoing_edges(&fx.g, 2, &out);
  KL_TEST_EXPECT_EQ_INT(n, 3);
  KL_TEST_EXPECT_EQ_INT(out.length, 3);
  KL_TEST_EXPECT_EQ_INT(kl_test_graph_count_edge_in_list(&out, KL_TEST_EDGE_DEFAULT, 2, 2, 4.0), 1);
  KL_TEST_EXPECT_EQ_INT(kl_test_graph_count_edge_in_list(&out, KL_TEST_EDGE_DEFAULT, 2, 3, 5.0), 1);
  KL_TEST_EXPECT_EQ_INT(kl_test_graph_count_edge_in_list(&out, KL_TEST_EDGE_DEFAULT, 2, 4, 6.0), 1);

  kl_testflow_GraphEdge_list_destroy(&out);
  kl_test_graph_teardown(&fx);
}

void test_graph_get_input_nodes() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);
  kl_test_graph_build_neighbourhood(&fx.g);

  KL_testflow_GraphNode_List out = {0};
  kl_testflow_GraphNode_list_init(&out, (KL_ListConfig){ .capacity = 4, .allocator = &fx.a });

  // one entry per incoming edge: 1 appears twice (default + step edge),
  // 2 appears once through its self loop
  int64_t n = kl_testflow_graph_get_input_nodes(&fx.g, 2, &out);
  KL_TEST_EXPECT_EQ_INT(n, 4);
  KL_TEST_EXPECT_EQ_INT(out.length, 4);
  KL_TEST_EXPECT_EQ_INT(kl_test_graph_count_node_in_list(&out, 0), 1);
  KL_TEST_EXPECT_EQ_INT(kl_test_graph_count_node_in_list(&out, 1), 2);
  KL_TEST_EXPECT_EQ_INT(kl_test_graph_count_node_in_list(&out, 2), 1);

  kl_testflow_GraphNode_list_destroy(&out);
  kl_test_graph_teardown(&fx);
}

void test_graph_get_output_nodes() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);
  kl_test_graph_build_neighbourhood(&fx.g);

  KL_testflow_GraphNode_List out = {0};
  kl_testflow_GraphNode_list_init(&out, (KL_ListConfig){ .capacity = 4, .allocator = &fx.a });

  int64_t n = kl_testflow_graph_get_output_nodes(&fx.g, 2, &out);
  KL_TEST_EXPECT_EQ_INT(n, 3);
  KL_TEST_EXPECT_EQ_INT(out.length, 3);
  KL_TEST_EXPECT_EQ_INT(kl_test_graph_count_node_in_list(&out, 2), 1);
  KL_TEST_EXPECT_EQ_INT(kl_test_graph_count_node_in_list(&out, 3), 1);
  KL_TEST_EXPECT_EQ_INT(kl_test_graph_count_node_in_list(&out, 4), 1);

  // 1 has two outgoing edges to 2 -> 2 is listed twice
  KL_testflow_GraphNode_List out1 = {0};
  kl_testflow_GraphNode_list_init(&out1, (KL_ListConfig){ .capacity = 4, .allocator = &fx.a });
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_output_nodes(&fx.g, 1, &out1), 2);
  KL_TEST_EXPECT_EQ_INT(kl_test_graph_count_node_in_list(&out1, 2), 2);

  kl_testflow_GraphNode_list_destroy(&out1);
  kl_testflow_GraphNode_list_destroy(&out);
  kl_test_graph_teardown(&fx);
}

void test_graph_neighbourhood_empty_cases() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);
  kl_test_graph_build_neighbourhood(&fx.g);

  KL_testflow_GraphEdge_List edges = {0};
  kl_testflow_GraphEdge_list_init(&edges, (KL_ListConfig){ .capacity = 4, .allocator = &fx.a });
  KL_testflow_GraphNode_List nodes = {0};
  kl_testflow_GraphNode_list_init(&nodes, (KL_ListConfig){ .capacity = 4, .allocator = &fx.a });

  // isolated node, a pure source, a pure sink, an unknown and a negative id
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_incoming_edges(&fx.g, 5, &edges), 0);
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_outgoing_edges(&fx.g, 5, &edges), 0);
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_input_nodes(&fx.g, 5, &nodes), 0);
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_output_nodes(&fx.g, 5, &nodes), 0);
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_incoming_edges(&fx.g, 0, &edges), 0);
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_input_nodes(&fx.g, 0, &nodes), 0);
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_outgoing_edges(&fx.g, 4, &edges), 0);
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_output_nodes(&fx.g, 4, &nodes), 0);
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_incoming_edges(&fx.g, 999, &edges), 0);
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_output_nodes(&fx.g, -1, &nodes), 0);

  KL_TEST_EXPECT_EQ_INT(edges.length, 0);
  KL_TEST_EXPECT_EQ_INT(nodes.length, 0);

  kl_testflow_GraphNode_list_destroy(&nodes);
  kl_testflow_GraphEdge_list_destroy(&edges);
  kl_test_graph_teardown(&fx);
}

void test_graph_neighbourhood_appends_to_output() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);
  kl_test_graph_build_neighbourhood(&fx.g);

  KL_testflow_GraphEdge_List edges = {0};
  kl_testflow_GraphEdge_list_init(&edges, (KL_ListConfig){ .capacity = 1, .allocator = &fx.a });

  // the list is not cleared: incoming(4) then outgoing(3) of node 2
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_incoming_edges(&fx.g, 2, &edges), 4);
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_outgoing_edges(&fx.g, 2, &edges), 3);
  KL_TEST_EXPECT_EQ_INT(edges.length, 7);
  // the self loop is both incoming and outgoing
  KL_TEST_EXPECT_EQ_INT(kl_test_graph_count_edge_in_list(&edges, KL_TEST_EDGE_DEFAULT, 2, 2, 4.0), 2);

  KL_testflow_GraphNode_List nodes = {0};
  kl_testflow_GraphNode_list_init(&nodes, (KL_ListConfig){ .capacity = 1, .allocator = &fx.a });
  KL_testflow_GraphNode sentinel = { .id = 42 };
  kl_testflow_GraphNode_list_push(&nodes, sentinel);
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_output_nodes(&fx.g, 2, &nodes), 3);
  KL_TEST_EXPECT_EQ_INT(nodes.length, 4);
  KL_TEST_EXPECT_EQ_INT(nodes.items[0].id, 42);

  kl_testflow_GraphNode_list_destroy(&nodes);
  kl_testflow_GraphEdge_list_destroy(&edges);
  kl_test_graph_teardown(&fx);
}

void test_graph_neighbourhood_returns_copies() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);
  kl_test_graph_build_neighbourhood(&fx.g);

  KL_testflow_GraphNode_List nodes = {0};
  kl_testflow_GraphNode_list_init(&nodes, (KL_ListConfig){ .capacity = 4, .allocator = &fx.a });
  KL_testflow_GraphEdge_List edges = {0};
  kl_testflow_GraphEdge_list_init(&edges, (KL_ListConfig){ .capacity = 4, .allocator = &fx.a });

  kl_testflow_graph_get_input_nodes(&fx.g, 3, &nodes);
  kl_testflow_graph_get_incoming_edges(&fx.g, 3, &edges);
  KL_TEST_EXPECT_EQ_INT(nodes.length, 1);
  KL_TEST_EXPECT_EQ_INT(edges.length, 1);

  nodes.items[0].data.x = -1.0f;
  edges.items[0].data.weight = -1.0;
  KL_TEST_ASSERT(kl_testflow_graph_get_node(&fx.g, 2)->data.x == 200.0f, "graph node unaffected by list edit");
  KL_TEST_ASSERT(kl_testflow_graph_get_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 2, 3)->data.weight == 5.0, "graph edge unaffected by list edit");

  kl_testflow_GraphEdge_list_destroy(&edges);
  kl_testflow_GraphNode_list_destroy(&nodes);
  kl_test_graph_teardown(&fx);
}

void test_graph_neighbourhood_after_delete_node() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);
  kl_test_graph_build_neighbourhood(&fx.g);

  kl_testflow_graph_delete_node(&fx.g, 1);

  KL_testflow_GraphNode_List nodes = {0};
  kl_testflow_GraphNode_list_init(&nodes, (KL_ListConfig){ .capacity = 4, .allocator = &fx.a });
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_input_nodes(&fx.g, 2, &nodes), 2);
  KL_TEST_EXPECT_EQ_INT(kl_test_graph_count_node_in_list(&nodes, 0), 1);
  KL_TEST_EXPECT_EQ_INT(kl_test_graph_count_node_in_list(&nodes, 1), 0);
  KL_TEST_EXPECT_EQ_INT(kl_test_graph_count_node_in_list(&nodes, 2), 1);

  kl_testflow_GraphNode_list_destroy(&nodes);
  kl_test_graph_teardown(&fx);
}

// ---------- graph: randomized model check ----------

// Runs random create/delete operations on nodes and edges and, after every
// step, checks the graph against a trivially correct model (a node bitmap and
// an edge adjacency cube). This exercises the incoming/outgoing indexes
// through every unlink path: head/middle/tail removal, self loops, node
// deletes cascading over both lists, and hashmap slot reuse.
enum { KL_TEST_GRAPH_MODEL_N = 12, KL_TEST_GRAPH_MODEL_TYPES = 3 };

typedef struct {
  bool node[KL_TEST_GRAPH_MODEL_N];
  bool edge[KL_TEST_GRAPH_MODEL_TYPES][KL_TEST_GRAPH_MODEL_N][KL_TEST_GRAPH_MODEL_N];
} KL_TestGraphModel;

static uint64_t kl_test_graph_rng_next(uint64_t* s) {
  *s ^= *s << 13;
  *s ^= *s >> 7;
  *s ^= *s << 17;
  return *s;
}

static int64_t kl_test_graph_model_in_degree(KL_TestGraphModel* m, int64_t x) {
  int64_t n = 0;
  for (int64_t t = 0; t < KL_TEST_GRAPH_MODEL_TYPES; t++) {
    for (int64_t y = 0; y < KL_TEST_GRAPH_MODEL_N; y++) n += m->edge[t][y][x];
  }
  return n;
}

static int64_t kl_test_graph_model_out_degree(KL_TestGraphModel* m, int64_t x) {
  int64_t n = 0;
  for (int64_t t = 0; t < KL_TEST_GRAPH_MODEL_TYPES; t++) {
    for (int64_t y = 0; y < KL_TEST_GRAPH_MODEL_N; y++) n += m->edge[t][x][y];
  }
  return n;
}

static void kl_test_graph_check_model(KL_testflow_Graph* g, KL_TestGraphModel* m,
                                      KL_testflow_GraphEdge_List* edges, KL_testflow_GraphNode_List* nodes) {
  enum { N = KL_TEST_GRAPH_MODEL_N, T = KL_TEST_GRAPH_MODEL_TYPES };

  int64_t n_nodes = 0, n_edges = 0;
  for (int64_t a = 0; a < N; a++) {
    n_nodes += m->node[a];
    KL_TEST_ASSERT((kl_testflow_graph_get_node(g, a) != 0) == m->node[a], "node presence matches model");
    for (int64_t t = 0; t < T; t++) {
      for (int64_t b = 0; b < N; b++) {
        n_edges += m->edge[t][a][b];
        KL_testflow_GraphEdge* e = kl_testflow_graph_get_edge(g, (uint32_t)t, a, b);
        KL_TEST_ASSERT((e != 0) == m->edge[t][a][b], "edge presence matches model");
        if (e) KL_TEST_ASSERT(e->data.weight == (double)(t * N * N + a * N + b), "edge data intact");
      }
    }
  }
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_node_count(g), n_nodes);
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_edge_count(g), n_edges);

  // edge_at visits exactly the model's edges
  for (int64_t i = 0; i < kl_testflow_graph_edge_count(g); i++) {
    KL_testflow_GraphEdge* e = kl_testflow_graph_edge_at(g, i);
    KL_TEST_ASSERT(m->edge[e->type][e->from][e->to], "edge_at yields a live edge");
  }

  for (int64_t x = 0; x < N; x++) {
    int64_t want_in = 0, want_out = 0;
    for (int64_t t = 0; t < T; t++) {
      for (int64_t y = 0; y < N; y++) {
        want_in += m->edge[t][y][x];
        want_out += m->edge[t][x][y];
      }
    }

    // incoming: right count, every entry is a distinct live edge into x
    kl_testflow_GraphEdge_list_reset_fast(edges);
    KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_incoming_edges(g, x, edges), want_in);
    for (int64_t i = 0; i < edges->length; i++) {
      KL_testflow_GraphEdge* e = &edges->items[i];
      KL_TEST_ASSERT(e->to == x && m->edge[e->type][e->from][e->to], "incoming edge is live and points at x");
      for (int64_t j = 0; j < i; j++) {
        KL_testflow_GraphEdge* o = &edges->items[j];
        KL_TEST_ASSERT(!(o->type == e->type && o->from == e->from), "incoming edge listed once");
      }
    }

    kl_testflow_GraphEdge_list_reset_fast(edges);
    KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_outgoing_edges(g, x, edges), want_out);
    for (int64_t i = 0; i < edges->length; i++) {
      KL_testflow_GraphEdge* e = &edges->items[i];
      KL_TEST_ASSERT(e->from == x && m->edge[e->type][e->from][e->to], "outgoing edge is live and leaves x");
      for (int64_t j = 0; j < i; j++) {
        KL_testflow_GraphEdge* o = &edges->items[j];
        KL_TEST_ASSERT(!(o->type == e->type && o->to == e->to), "outgoing edge listed once");
      }
    }

    // input/output nodes: one per edge, each a live neighbour
    kl_testflow_GraphNode_list_reset_fast(nodes);
    KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_input_nodes(g, x, nodes), want_in);
    for (int64_t i = 0; i < nodes->length; i++) {
      KL_TEST_ASSERT(m->node[nodes->items[i].id], "input node is live");
    }
    kl_testflow_GraphNode_list_reset_fast(nodes);
    KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_output_nodes(g, x, nodes), want_out);
    for (int64_t i = 0; i < nodes->length; i++) {
      KL_TEST_ASSERT(m->node[nodes->items[i].id], "output node is live");
    }
  }

  // start / exit: some qualifying node iff the model has one
  bool any_start = false, any_exit = false;
  for (int64_t x = 0; x < N; x++) {
    if (m->node[x] && kl_test_graph_model_in_degree(m, x) == 0) any_start = true;
    if (m->node[x] && kl_test_graph_model_out_degree(m, x) == 0) any_exit = true;
  }
  KL_testflow_GraphNode* start = kl_testflow_graph_get_start_node(g);
  KL_testflow_GraphNode* exit_node = kl_testflow_graph_get_exit_node(g);
  KL_TEST_ASSERT((start != 0) == any_start, "start node exists iff the model has one");
  KL_TEST_ASSERT((exit_node != 0) == any_exit, "exit node exists iff the model has one");
  if (start) {
    KL_TEST_ASSERT(m->node[start->id] && kl_test_graph_model_in_degree(m, start->id) == 0, "start node is live with no incoming edges");
  }
  if (exit_node) {
    KL_TEST_ASSERT(m->node[exit_node->id] && kl_test_graph_model_out_degree(m, exit_node->id) == 0, "exit node is live with no outgoing edges");
  }
}

void test_graph_indexes_match_model_under_random_ops() {
  enum { N = KL_TEST_GRAPH_MODEL_N, T = KL_TEST_GRAPH_MODEL_TYPES, STEPS = 4000 };
  KL_TestGraph fx = {0};
  // tiny capacities: the node set, edge hashmap and dense list all grow
  kl_test_graph_setup_ex(&fx, 2, 2, true);

  KL_testflow_GraphEdge_List edges = {0};
  kl_testflow_GraphEdge_list_init(&edges, (KL_ListConfig){ .capacity = 8, .allocator = &fx.a });
  KL_testflow_GraphNode_List nodes = {0};
  kl_testflow_GraphNode_list_init(&nodes, (KL_ListConfig){ .capacity = 8, .allocator = &fx.a });

  KL_TestGraphModel m = {0};
  uint64_t rng = 0x9E3779B97F4A7C15ULL;

  for (int step = 0; step < STEPS; step++) {
    uint64_t r = kl_test_graph_rng_next(&rng);
    int64_t a = (int64_t)(kl_test_graph_rng_next(&rng) % N);
    int64_t b = (int64_t)(kl_test_graph_rng_next(&rng) % N);
    uint32_t t = (uint32_t)(kl_test_graph_rng_next(&rng) % T);

    switch (r % 10) {
      case 0: case 1: {
        bool ok = kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, a) != 0;
        KL_TEST_ASSERT(ok == !m.node[a], "create_node result matches model");
        m.node[a] = true;
      } break;
      case 2: {
        bool ok = kl_testflow_graph_delete_node(&fx.g, a);
        KL_TEST_ASSERT(ok == m.node[a], "delete_node result matches model");
        m.node[a] = false;
        for (int64_t tt = 0; tt < T; tt++) {
          for (int64_t y = 0; y < N; y++) {
            m.edge[tt][a][y] = false;
            m.edge[tt][y][a] = false;
          }
        }
      } break;
      case 3: case 4: case 5: case 6: {
        KL_testflow_GraphEdge* e = kl_testflow_graph_create_edge(&fx.g, t, a, b);
        bool expect = m.node[a] && m.node[b] && !m.edge[t][a][b];
        KL_TEST_ASSERT((e != 0) == expect, "create_edge result matches model");
        if (e) {
          e->data.weight = (double)(t * N * N + a * N + b);
          m.edge[t][a][b] = true;
        }
      } break;
      default: {
        bool ok = kl_testflow_graph_delete_edge(&fx.g, t, a, b);
        KL_TEST_ASSERT(ok == m.edge[t][a][b], "delete_edge result matches model");
        m.edge[t][a][b] = false;
      } break;
    }

    kl_test_graph_check_model(&fx.g, &m, &edges, &nodes);

    if (step == STEPS / 2) {
      kl_testflow_graph_reset(&fx.g);
      memset(&m, 0, sizeof(m));
      kl_test_graph_check_model(&fx.g, &m, &edges, &nodes);
    }
  }

  kl_testflow_GraphNode_list_destroy(&nodes);
  kl_testflow_GraphEdge_list_destroy(&edges);
  kl_test_graph_teardown(&fx);
}

void test_graph_hub_node_queries_and_delete() {
  enum { N = 2000 };
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 16, 16);

  // node 0 is a hub: N-1 outgoing edges and N-1 incoming edges
  for (int64_t i = 0; i < N; i++) kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, i);
  for (int64_t i = 1; i < N; i++) {
    KL_TEST_ASSERT(kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 0, i) != 0, "hub out edge");
    KL_TEST_ASSERT(kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_STEP, i, 0) != 0, "hub in edge");
  }
  // plus a chain between the spokes that must survive the hub's deletion
  for (int64_t i = 1; i + 1 < N; i++) kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, i, i + 1);

  KL_testflow_GraphEdge_List edges = {0};
  kl_testflow_GraphEdge_list_init(&edges, (KL_ListConfig){ .capacity = 16, .allocator = &fx.a });
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_outgoing_edges(&fx.g, 0, &edges), N - 1);
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_incoming_edges(&fx.g, 0, &edges), N - 1);
  kl_testflow_GraphEdge_list_reset_fast(&edges);
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_incoming_edges(&fx.g, 5, &edges), 2);

  KL_TEST_ASSERT(kl_testflow_graph_delete_node(&fx.g, 0), "delete hub");
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_edge_count(&fx.g), N - 2);
  kl_testflow_GraphEdge_list_reset_fast(&edges);
  KL_TEST_EXPECT_EQ_INT(kl_testflow_graph_get_incoming_edges(&fx.g, 5, &edges), 1);
  KL_TEST_ASSERT(edges.items[0].from == 4, "spoke keeps its chain edge");

  kl_testflow_GraphEdge_list_destroy(&edges);
  kl_test_graph_teardown(&fx);
}

// ---------- start / exit node ----------

static int64_t kl_test_graph_bytes_written(KL_Allocator* a) {
  int64_t n = 0;
  for (int64_t i = 0; i < a->pages.length; i++) n += a->pages.items[i].bytes_written;
  return n;
}

void test_graph_start_exit_node_empty_graph() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 4, 4);

  KL_TEST_ASSERT(kl_testflow_graph_get_start_node(&fx.g) == 0, "empty graph has no start node");
  KL_TEST_ASSERT(kl_testflow_graph_get_exit_node(&fx.g) == 0, "empty graph has no exit node");

  kl_test_graph_teardown(&fx);
}

void test_graph_start_exit_node_isolated_node_is_both() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 4, 4);

  KL_testflow_GraphNode* n = kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, 7);
  KL_TEST_ASSERT(kl_testflow_graph_get_start_node(&fx.g) == n, "lone node is the start node");
  KL_TEST_ASSERT(kl_testflow_graph_get_exit_node(&fx.g) == n, "lone node is the exit node");

  kl_test_graph_teardown(&fx);
}

void test_graph_start_exit_node_chain() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);

  // created out of id order, so the answer can't come from id or insertion order
  int64_t order[] = { 3, 1, 4, 0, 2 };
  for (int i = 0; i < 5; i++) kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, order[i]);
  // 0 -> 1 -> 2 -> 3 -> 4
  for (int64_t i = 0; i < 4; i++) kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, i, i + 1);

  KL_testflow_GraphNode* start = kl_testflow_graph_get_start_node(&fx.g);
  KL_testflow_GraphNode* exit_node = kl_testflow_graph_get_exit_node(&fx.g);
  KL_TEST_ASSERT(start != 0 && start->id == 0, "chain starts at 0");
  KL_TEST_ASSERT(exit_node != 0 && exit_node->id == 4, "chain exits at 4");
  KL_TEST_ASSERT(start == kl_testflow_graph_get_node(&fx.g, 0), "start is the live node, not a copy");
  KL_TEST_ASSERT(exit_node == kl_testflow_graph_get_node(&fx.g, 4), "exit is the live node, not a copy");

  kl_test_graph_teardown(&fx);
}

void test_graph_start_exit_node_flow_scenario() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);

  // input -> a, input -> b, a -> output, b -> output, two edge types between a and output
  kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_OUTPUT, 3)->data.label = "output";
  kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, 1)->data.label = "a";
  kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_INPUT, 0)->data.label = "input";
  kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, 2)->data.label = "b";
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 0, 1);
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 0, 2);
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 1, 3);
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_STEP, 1, 3);
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 2, 3);

  KL_testflow_GraphNode* start = kl_testflow_graph_get_start_node(&fx.g);
  KL_testflow_GraphNode* exit_node = kl_testflow_graph_get_exit_node(&fx.g);
  KL_TEST_ASSERT(start != 0 && start->type == KL_TEST_NODE_INPUT, "start is the input node");
  KL_TEST_GRAPH_EXPECT_LABEL(start->data.label, "input");
  KL_TEST_ASSERT(exit_node != 0 && exit_node->type == KL_TEST_NODE_OUTPUT, "exit is the output node");
  KL_TEST_GRAPH_EXPECT_LABEL(exit_node->data.label, "output");

  kl_test_graph_teardown(&fx);
}

void test_graph_start_exit_node_cycles_have_none() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 4, 4);

  // a self loop is both an incoming and an outgoing edge
  kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, 0);
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 0, 0);
  KL_TEST_ASSERT(kl_testflow_graph_get_start_node(&fx.g) == 0, "self loop is not a start node");
  KL_TEST_ASSERT(kl_testflow_graph_get_exit_node(&fx.g) == 0, "self loop is not an exit node");

  // 0 -> 1 -> 2 -> 0
  kl_testflow_graph_delete_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 0, 0);
  kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, 1);
  kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, 2);
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 0, 1);
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 1, 2);
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 2, 0);
  KL_TEST_ASSERT(kl_testflow_graph_get_start_node(&fx.g) == 0, "cycle has no start node");
  KL_TEST_ASSERT(kl_testflow_graph_get_exit_node(&fx.g) == 0, "cycle has no exit node");

  // a node hanging off the cycle is an exit, but there is still no start
  kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, 3);
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 2, 3);
  KL_TEST_ASSERT(kl_testflow_graph_get_start_node(&fx.g) == 0, "tail off a cycle adds no start node");
  KL_testflow_GraphNode* exit_node = kl_testflow_graph_get_exit_node(&fx.g);
  KL_TEST_ASSERT(exit_node != 0 && exit_node->id == 3, "tail off a cycle is the exit node");

  kl_test_graph_teardown(&fx);
}

void test_graph_start_exit_node_multiple_candidates() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 8, 8);
  // starts: 0, 1, 5 (isolated). exits: 4, 5. 2 has a self loop.
  kl_test_graph_build_neighbourhood(&fx.g);

  KL_testflow_GraphNode* start = kl_testflow_graph_get_start_node(&fx.g);
  KL_testflow_GraphNode* exit_node = kl_testflow_graph_get_exit_node(&fx.g);
  KL_TEST_ASSERT(start != 0 && (start->id == 0 || start->id == 1 || start->id == 5), "start is one of the sources");
  KL_TEST_ASSERT(exit_node != 0 && (exit_node->id == 4 || exit_node->id == 5), "exit is one of the sinks");

  kl_test_graph_teardown(&fx);
}

void test_graph_start_exit_node_follow_edits() {
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, 4, 4);

  // 0 -> 1 -> 2
  for (int64_t i = 0; i < 3; i++) kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, i);
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 0, 1);
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 1, 2);

  // closing the loop removes both
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 2, 0);
  KL_TEST_ASSERT(kl_testflow_graph_get_start_node(&fx.g) == 0, "closed loop has no start");
  KL_TEST_ASSERT(kl_testflow_graph_get_exit_node(&fx.g) == 0, "closed loop has no exit");

  // deleting an edge opens the loop where it was cut: 1 -> 2 -> 0
  kl_testflow_graph_delete_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 0, 1);
  KL_testflow_GraphNode* start = kl_testflow_graph_get_start_node(&fx.g);
  KL_testflow_GraphNode* exit_node = kl_testflow_graph_get_exit_node(&fx.g);
  KL_TEST_ASSERT(start != 0 && start->id == 1, "cut loop starts after the cut");
  KL_TEST_ASSERT(exit_node != 0 && exit_node->id == 0, "cut loop exits before the cut");

  // deleting a node takes its edges along: 2 -> 0 is all that's left
  kl_testflow_graph_delete_node(&fx.g, 1);
  start = kl_testflow_graph_get_start_node(&fx.g);
  exit_node = kl_testflow_graph_get_exit_node(&fx.g);
  KL_TEST_ASSERT(start != 0 && start->id == 2, "start after delete_node");
  KL_TEST_ASSERT(exit_node != 0 && exit_node->id == 0, "exit after delete_node");

  // a second edge type between the same pair: deleting one keeps the link
  kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_STEP, 2, 0);
  kl_testflow_graph_delete_edge(&fx.g, KL_TEST_EDGE_DEFAULT, 2, 0);
  start = kl_testflow_graph_get_start_node(&fx.g);
  exit_node = kl_testflow_graph_get_exit_node(&fx.g);
  KL_TEST_ASSERT(start != 0 && start->id == 2, "start held by the remaining edge type");
  KL_TEST_ASSERT(exit_node != 0 && exit_node->id == 0, "exit held by the remaining edge type");

  kl_testflow_graph_reset(&fx.g);
  KL_TEST_ASSERT(kl_testflow_graph_get_start_node(&fx.g) == 0, "no start after reset");
  KL_TEST_ASSERT(kl_testflow_graph_get_exit_node(&fx.g) == 0, "no exit after reset");

  kl_test_graph_teardown(&fx);
}

void test_graph_start_exit_node_allocate_nothing() {
  enum { N = 1000, CALLS = 1000 };
  KL_TestGraph fx = {0};
  kl_test_graph_setup(&fx, N, N);

  // one long chain: the start node is wherever node_at puts 0, the exit
  // node wherever it puts N-1, so most calls scan many nodes
  for (int64_t i = 0; i < N; i++) kl_testflow_graph_create_node(&fx.g, KL_TEST_NODE_DEFAULT, i);
  for (int64_t i = 0; i + 1 < N; i++) kl_testflow_graph_create_edge(&fx.g, KL_TEST_EDGE_DEFAULT, i, i + 1);

  int64_t before = kl_test_graph_bytes_written(&fx.a);
  int64_t pages_before = fx.a.pages.length;
  for (int i = 0; i < CALLS; i++) {
    KL_testflow_GraphNode* start = kl_testflow_graph_get_start_node(&fx.g);
    KL_testflow_GraphNode* exit_node = kl_testflow_graph_get_exit_node(&fx.g);
    KL_TEST_ASSERT(start != 0 && start->id == 0, "chain start");
    KL_TEST_ASSERT(exit_node != 0 && exit_node->id == N - 1, "chain exit");
  }
  KL_TEST_EXPECT_EQ_INT(kl_test_graph_bytes_written(&fx.a), before);
  KL_TEST_EXPECT_EQ_INT(fx.a.pages.length, pages_before);

  kl_test_graph_teardown(&fx);
}
