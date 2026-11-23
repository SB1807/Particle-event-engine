#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <span>
#include <string>
#include <thread>
#include <vector>
#include "event_format.h"
#include "event_parser.h"
#include "memory_pool.h"

struct ByteChunk {
    const std::byte* data;
    size_t size;
};

struct alignas(64) ThreadStats {
    uint64_t total_events = 0;
    uint64_t total_particles = 0;
    uint64_t triggered_events = 0;
};

inline void parse_chunk(const ByteChunk& chunk, ThreadStats& local) {
    size_t cursor = 0;
    while (cursor + sizeof(EventHeader) <= chunk.size) {
        const auto* header = reinterpret_cast<const EventHeader*>(chunk.data + cursor);
        cursor += sizeof(EventHeader);

        const size_t particles_bytes = header->num_particles * sizeof(Particle);
        if (cursor + particles_bytes > chunk.size) {
            break;
        }

        const auto* first_particle = reinterpret_cast<const Particle*>(chunk.data + cursor);
        std::span<const Particle> particles(first_particle, header->num_particles);
        cursor += particles_bytes;

        bool passed_trigger = false;
        for (const Particle& p : particles) {
            if (p.type == 1 && p.energy > 100.0f) {
                float pt = std::sqrt(p.px * p.px + p.py * p.py);
                if (pt > 30.0f) {
                    passed_trigger = true;
                    break;
                }
            }
        }

        local.total_events++;
        local.total_particles += header->num_particles;
        if (passed_trigger) {
            local.triggered_events++;
        }
    }
}

inline std::vector<ByteChunk> preslice_buffer(
    const std::byte* raw_buffer,
    size_t file_size,
    unsigned int num_chunks) {

    std::vector<ByteChunk> chunks;
    chunks.reserve(num_chunks);

    const size_t target_size = (file_size + num_chunks - 1) / num_chunks;
    size_t cursor = 0;

    for (unsigned int c = 0; c < num_chunks && cursor + sizeof(EventHeader) <= file_size; ++c) {
        size_t chunk_start = cursor;
        size_t chunk_limit = (c == num_chunks - 1) ? file_size : std::min(file_size, chunk_start + target_size);

        while (cursor + sizeof(EventHeader) <= file_size && cursor < chunk_limit) {
            const auto* header = reinterpret_cast<const EventHeader*>(raw_buffer + cursor);
            size_t event_bytes = sizeof(EventHeader) + (header->num_particles * sizeof(Particle));
            if (cursor + event_bytes > file_size) {
                break;
            }
            cursor += event_bytes;
        }

        if (cursor > chunk_start) {
            chunks.push_back({ raw_buffer + chunk_start, cursor - chunk_start });
        }
    }

    return chunks;
}

inline ParseStats benchmark_parallel_parser(
    const std::string& filename,
    unsigned int num_threads,
    int runs = 10) {

    ParseStats final_stats;

    std::ifstream in(filename, std::ios::binary | std::ios::ate);
    if (!in) {
        std::cerr << "Failed to open " << filename << "\n";
        return final_stats;
    }

    const size_t file_size = static_cast<size_t>(in.tellg());
    in.seekg(0, std::ios::beg);

    MemoryPool pool(file_size);
    std::byte* raw_buffer = static_cast<std::byte*>(pool.allocate(file_size, 1));
    in.read(reinterpret_cast<char*>(raw_buffer), file_size);
    in.close();

    const unsigned int worker_count = std::max(1u, num_threads);
    std::vector<ByteChunk> chunks = preslice_buffer(raw_buffer, file_size, worker_count);
    const unsigned int active_workers = static_cast<unsigned int>(chunks.size());

    auto run_once = [&](ParseStats& out_stats) -> double {
        std::vector<ThreadStats> thread_stats(active_workers);
        std::vector<std::thread> workers;
        workers.reserve(active_workers);

        auto start = std::chrono::high_resolution_clock::now();

        if (active_workers == 1) {
            parse_chunk(chunks[0], thread_stats[0]);
        }
        else {
            for (unsigned int t = 0; t < active_workers; ++t) {
                workers.emplace_back([&, t]() {
                    parse_chunk(chunks[t], thread_stats[t]);
                    });
            }
            for (auto& w : workers) {
                w.join();
            }
        }

        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double, std::milli> duration = end - start;

        out_stats = {};
        for (const auto& s : thread_stats) {
            out_stats.total_events += s.total_events;
            out_stats.total_particles += s.total_particles;
            out_stats.triggered_events += s.triggered_events;
        }
        return duration.count();
        };

    ParseStats warmup_stats;
    run_once(warmup_stats);

    std::vector<double> times_ms;
    times_ms.reserve(runs);
    for (int i = 0; i < runs; ++i) {
        times_ms.push_back(run_once(final_stats));
    }

    std::sort(times_ms.begin(), times_ms.end());
    final_stats.elapsed_ms = times_ms[times_ms.size() / 2];

    double megabytes = file_size / (1024.0 * 1024.0);
    final_stats.throughput_mb_s = (final_stats.elapsed_ms > 0.0)
        ? (megabytes / (final_stats.elapsed_ms / 1000.0))
        : 0.0;

    return final_stats;
}