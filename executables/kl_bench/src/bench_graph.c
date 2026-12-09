#include <bench/benches.h>
#include <kl/templates/graph/graph.h>
#include <kl/memory/allocator.h>

// Graph benchmarks. kl_bench times each function as a whole, so every entry
// rebuilds the same graph first: subtract bench_graph_build from the others
// to get the cost of the operation alone.

typedef struct { float x, y; } KL_BenchNodeData;
typedef struct { double weight; } KL_BenchEdgeData;

KL_DEFINE_GRAPH(bg, KL_BenchNodeData, KL_BenchEdgeData)
KL_IMPL_GRAPH(bg, KL_BenchNodeData, KL_BenchEdgeData)

enum {
  KL_BENCH_GRAPH_NODES = 10000,
  KL_BENCH_GRAPH_EDGES = 50000,
  KL_BENCH_GRAPH_EDGE_TYPES = 3,
  KL_BENCH_GRAPH_QUERY_ROUNDS = 100000,
};

typedef struct {
  KL_Allocator allocator;
  KL_bg_Graph graph;
  uint64_t rng;
} KL_BenchGraph;

static uint64_t fixture_rng(KL_BenchGraph* b) {
  b->rng ^= b->rng << 13;
  b->rng ^= b->rng >> 7;
  b->rng ^= b->rng << 17;
  return b->rng;
}

// 10k nodes and 50k distinct random edges (self loops and parallel edges of
// different types included). Same seed every time, so every entry builds the
// same graph.
static void fixture_build(KL_BenchGraph* b) {
  *b = (KL_BenchGraph){ .rng = 88172645463325252ULL };
  kl_allocator_init(&b->allocator, (KL_AllocatorConfig){ .capacity = 64 * 1024 * 1024 });
  kl_bg_graph_init(&b->graph, (KL_GraphConfig){
    .node_capacity = KL_BENCH_GRAPH_NODES,
    .edge_capacity = KL_BENCH_GRAPH_EDGES,
    .allocator = &b->allocator,
  });

  for (int64_t i = 0; i < KL_BENCH_GRAPH_NODES; i++) {
    kl_bg_graph_create_node(&b->graph, 0, i);
  }

  int64_t made = 0;
  while (made < KL_BENCH_GRAPH_EDGES) {
    uint32_t type = (uint32_t)(fixture_rng(b) % KL_BENCH_GRAPH_EDGE_TYPES);
    int64_t from = (int64_t)(fixture_rng(b) % KL_BENCH_GRAPH_NODES);
    int64_t to = (int64_t)(fixture_rng(b) % KL_BENCH_GRAPH_NODES);
    if (kl_bg_graph_create_edge(&b->graph, type, from, to)) made++;
  }
}

static void fixture_destroy(KL_BenchGraph* b) {
  kl_bg_graph_destroy(&b->graph);
  kl_allocator_destroy(&b->allocator);
}

void bench_graph_build() {
  KL_BenchGraph b;
  fixture_build(&b);
  KL_TEST_EXPECT_EQ_INT(kl_bg_graph_edge_count(&b.graph), KL_BENCH_GRAPH_EDGES);
  fixture_destroy(&b);
}

// build + 100k rounds of {incoming, outgoing, input, output} on random nodes
void bench_graph_neighbourhood_queries() {
  KL_BenchGraph b;
  fixture_build(&b);

  KL_bg_GraphEdge_List edges = {0};
  kl_bg_GraphEdge_list_init(&edges, (KL_ListConfig){ .capacity = 64, .allocator = &b.allocator });
  KL_bg_GraphNode_List nodes = {0};
  kl_bg_GraphNode_list_init(&nodes, (KL_ListConfig){ .capacity = 64, .allocator = &b.allocator });

  // every edge is someone's incoming and someone's outgoing edge, so over all
  // rounds in == out on average; the sums only keep the work observable
  int64_t sum = 0;
  for (int64_t q = 0; q < KL_BENCH_GRAPH_QUERY_ROUNDS; q++) {
    int64_t id = (int64_t)(fixture_rng(&b) % KL_BENCH_GRAPH_NODES);
    kl_bg_GraphEdge_list_reset_fast(&edges);
    kl_bg_GraphNode_list_reset_fast(&nodes);
    int64_t in = kl_bg_graph_get_incoming_edges(&b.graph, id, &edges);
    int64_t out = kl_bg_graph_get_outgoing_edges(&b.graph, id, &edges);
    KL_TEST_EXPECT_EQ_INT(kl_bg_graph_get_input_nodes(&b.graph, id, &nodes), in);
    KL_TEST_EXPECT_EQ_INT(kl_bg_graph_get_output_nodes(&b.graph, id, &nodes), out);
    sum += in + out;
  }
  KL_TEST_ASSERT(sum > 0, "queries found edges");

  kl_bg_GraphNode_list_destroy(&nodes);
  kl_bg_GraphEdge_list_destroy(&edges);
  fixture_destroy(&b);
}

// build + delete every node, which cascades over all of their edges
void bench_graph_delete_nodes() {
  KL_BenchGraph b;
  fixture_build(&b);

  for (int64_t i = 0; i < KL_BENCH_GRAPH_NODES; i++) {
    kl_bg_graph_delete_node(&b.graph, i);
  }
  KL_TEST_EXPECT_EQ_INT(kl_bg_graph_node_count(&b.graph), 0);
  KL_TEST_EXPECT_EQ_INT(kl_bg_graph_edge_count(&b.graph), 0);

  fixture_destroy(&b);
}

// build + delete every edge by key, in random order
void bench_graph_delete_edges() {
  KL_BenchGraph b;
  fixture_build(&b);

  while (kl_bg_graph_edge_count(&b.graph) > 0) {
    int64_t i = (int64_t)(fixture_rng(&b) % kl_bg_graph_edge_count(&b.graph));
    KL_bg_GraphEdge e = *kl_bg_graph_edge_at(&b.graph, i);
    kl_bg_graph_delete_edge(&b.graph, e.type, e.from, e.to);
  }
  KL_TEST_EXPECT_EQ_INT(kl_bg_graph_node_count(&b.graph), KL_BENCH_GRAPH_NODES);

  fixture_destroy(&b);
}
