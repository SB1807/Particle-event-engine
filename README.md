# Particle-event-engine (C++20)

A zero-copy, multi-threaded binary event parser and Custom Arena Memory Pool designed to simulate high-trhoughput particle physics data acquisition (DAQ) and trigger filtering workloads.

Built in **C++20 (MSVC)**, the engine processes **10,000,000 synthetic collision events (~620 MB)** in **25.99 ms**, achieving **23.85 GB/s** peak throughput (~385M events/s) and **7.21x** multi-core scaling with 100% deterministic results.

<br>


## Key Highlights

* **Packed binary ('event_format.h')-Fixed-width `<cstdint>` types with `#pragma pack(push, 1)` and compile-time `static_assert` size guards (`EventHeader` = 14 B, `Particle` = 17 B) to guarantee zero struct padding and cross-platform binary compatibility.
* **Custom Arena Memory Pool (`memory_pool.h`):** Contiguous RAII linear allocator with alignment-aware pointer bumping, placement `new`, and $O(1)$ instant resets—eliminating per-event heap allocations (`new`/`malloc`) and memory fragmentation.
* **Zero-Copy Binary Parsing (`event_parser.h`):** Loads the dataset in a single bulk read into the memory pool and iterates over events using C++20 `std::span<const Particle>` views, copying zero bytes during traversal.
* **Lock-Free Parallel Scaling (`parallel_parser.h`):** Pre-slices the raw buffer into event-aligned chunks (never splitting a variable-length event) and isolates per-thread counters with `alignas(64)` to prevent CPU cache-line false sharing.

## Benchmark Results (10.000.000 Events)

<br>


Tested on determinitsc 10 million event binary dataset (~620MB , generated with mt19937(42), compiled in Release/ x64 with MSVC (C++20)

| Implementation |	Threads	Time (ms) |	Throughput (MB/s) |	Scaling (vs. 1T Zero-Copy) |	Triggered Events | 
| :--- | :---: | :---: | :---: | :---: |
Naive Streaming (ifstream + vector)* |	1	| 1,441.15 ms |	429.52 MB/s |	0.13x	| 2,156,285 |
Zero-Copy Arena Pool |	1	 | 187.24 ms |	3,310.43 MB/s |	1.00x	| 2,156,285| 
Zero-Copy Arena Pool	| 4 | 	54.80 ms |	11,311.50 MB/s |	3.42x |	2,156,285 |
Zero-Copy Arena Pool |	8 |	36.00 ms |	17,217.20 MB/s |	5.20x |	2,156,285 |
Zero-Copy Arena Pool |	16 |	25.99 ms |	23,852.70 MB/s |	7.21x |	2,156,285 |
<br>
## Planned Optimizations

 Persistent Thread Pool -> Reuse worker threads across runs
