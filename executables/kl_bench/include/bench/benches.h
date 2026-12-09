#ifndef KL_BENCH_BENCHES_H
#define KL_BENCH_BENCHES_H

// Benchmarks that only kl_bench runs (not the test runner). Each is a plain
// KL_TestFunction, timed as a whole by kl_bench like the test entries are.

#include <kl/test/framework.h>

/* ===================== graph (bench_graph.c) ===================== */
void bench_graph_build();
void bench_graph_neighbourhood_queries();
void bench_graph_delete_nodes();
void bench_graph_delete_edges();

#endif
