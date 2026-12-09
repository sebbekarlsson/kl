#ifndef KL_BENCH_ENTRIES_H
#define KL_BENCH_ENTRIES_H

#include <bench/benches.h>
#include <kl/macros.h>

static const KL_TestEntry BENCH_ENTRIES[] = {
  KL_TEST_ENTRY(bench_graph_build),
  KL_TEST_ENTRY(bench_graph_neighbourhood_queries),
  KL_TEST_ENTRY(bench_graph_delete_nodes),
  KL_TEST_ENTRY(bench_graph_delete_edges),
};

static const size_t BENCH_ENTRIES_LEN = KL_ARRAY_LEN(BENCH_ENTRIES);

#endif
