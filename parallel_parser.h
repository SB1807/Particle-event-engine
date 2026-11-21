#pragma once
#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <mutex>
#include <queue>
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

// alignas(64) prevents "False Sharing" between CPU cores
struct alignas(64) ThreadStats {
    uint64_t total_events = 0;
    uint64_t total_particles = 0;
    uint64_t triggered_events = 0;
};

inline ParseStats run_parallel_parser(
    const std::string& filename,
    unsigned int num_threads = std::thread::hardware_concurrency()) {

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
    std::vector<ThreadStats> thread_stats(worker_count);

    std::queue<ByteChunk> work_queue;
    std::mutex queue_mutex;
    std::condition_variable cv;
    bool producer_done = false;

    auto start = std::chrono::high_resolution_clock::now();

    std::vector<std::thread> workers;
    workers.reserve(worker_count);

    for (unsigned int t = 0; t < worker_count; ++t) {
        workers.emplace_back([&, t]() {
            ThreadStats& local = thread_stats[t];

            while (true) {
                ByteChunk chunk{ nullptr, 0 };
                {
                    std::unique_lock<std::mutex> lock(queue_mutex);
                    cv.wait(lock, [&]() { return !work_queue.empty() || producer_done; });

                    if (work_queue.empty() && producer_done) {
                        break;
                    }

                    chunk = work_queue.front();
                    work_queue.pop();
                }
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
            });
    }

    
    constexpr size_t TARGET_CHUNK_BYTES = 1024 * 1024; // 1 MB per batch
    size_t cursor = 0;

    while (cursor + sizeof(EventHeader) <= file_size) {
        size_t chunk_start = cursor;

        while (cursor + sizeof(EventHeader) <= file_size &&
            (cursor - chunk_start) < TARGET_CHUNK_BYTES) {
            const auto* header = reinterpret_cast<const EventHeader*>(raw_buffer + cursor);
            size_t event_bytes = sizeof(EventHeader) + (header->num_particles * sizeof(Particle));
            if (cursor + event_bytes > file_size) {
                break;
            }
            cursor += event_bytes;
        }

        size_t chunk_size = cursor - chunk_start;
        if (chunk_size == 0) {
            break;
        }

        {
            std::lock_guard<std::mutex> lock(queue_mutex);
            work_queue.push({ raw_buffer + chunk_start, chunk_size });
        }
        cv.notify_one();
    }

    {
        std::lock_guard<std::mutex> lock(queue_mutex);
        producer_done = true;
    }
    cv.notify_all();


    for (auto& w : workers) {
        w.join();
    }

    for (const auto& s : thread_stats) {
        final_stats.total_events += s.total_events;
        final_stats.total_particles += s.total_particles;
        final_stats.triggered_events += s.triggered_events;
    }

    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double, std::milli> duration = end - start;

    final_stats.elapsed_ms = duration.count();
    double megabytes = file_size / (1024.0 * 1024.0);
    final_stats.throughput_mb_s = (final_stats.elapsed_ms > 0.0)
        ? (megabytes / (final_stats.elapsed_ms / 1000.0))
        : 0.0;

    return final_stats;
}