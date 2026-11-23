#pragma once
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>


#include "event_format.h"
#include "event_parser.h"


inline ParseStats run_naive_streaming_parser(const std::string& filename) {
    ParseStats stats;

    std::ifstream in(filename, std::ios::binary | std::ios::ate);
    if (!in) {
        std::cerr << "Failed to open " << filename << "\n";
        return stats;
    }

    const size_t file_size = static_cast<size_t>(in.tellg());
    in.seekg(0, std::ios::beg);

    auto start = std::chrono::high_resolution_clock::now();

    EventHeader header;
    while (in.read(reinterpret_cast<char*>(&header), sizeof(EventHeader))) {
        std::vector<Particle> particles(header.num_particles);
        if (!in.read(reinterpret_cast<char*>(particles.data()), header.num_particles * sizeof(Particle))) {
            break;
        }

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

        stats.total_events++;
        stats.total_particles += header.num_particles;
        if (passed_trigger) {
            stats.triggered_events++;
        }
    }

    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double, std::milli> duration = end - start;

    stats.elapsed_ms = duration.count();
    double megabytes = file_size / (1024.0 * 1024.0);
    stats.throughput_mb_s = (stats.elapsed_ms > 0.0)
        ? (megabytes / (stats.elapsed_ms / 1000.0))
        : 0.0;

    return stats;
}

inline ParseStats run_naive_in_memory_parser(const std::string& filename) {
    ParseStats stats;

    std::ifstream in(filename, std::ios::binary | std::ios::ate);
    if (!in) {
        std::cerr << "Failed to open " << filename << "\n";
        return stats;
    }

    const size_t file_size = static_cast<size_t>(in.tellg());
    in.seekg(0, std::ios::beg);
    std::vector<std::byte> raw_buffer(file_size);
    in.read(reinterpret_cast<char*>(raw_buffer.data()), file_size);
    in.close();

    auto start = std::chrono::high_resolution_clock::now();

    size_t cursor = 0;
    while (cursor + sizeof(EventHeader) <= file_size) {
        EventHeader header;
        std::memcpy(&header, raw_buffer.data() + cursor, sizeof(EventHeader));
        cursor += sizeof(EventHeader);

        const size_t particles_bytes = header.num_particles * sizeof(Particle);
        if (cursor + particles_bytes > file_size) {
            break;
        }

        std::vector<Particle> particles(header.num_particles);
        std::memcpy(particles.data(), raw_buffer.data() + cursor, particles_bytes);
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

        stats.total_events++;
        stats.total_particles += header.num_particles;
        if (passed_trigger) {
            stats.triggered_events++;
        }
    }

    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double, std::milli> duration = end - start;

    stats.elapsed_ms = duration.count();
    double megabytes = file_size / (1024.0 * 1024.0);
    stats.throughput_mb_s = (stats.elapsed_ms > 0.0)
        ? (megabytes / (stats.elapsed_ms / 1000.0))
        : 0.0;

    return stats;
}