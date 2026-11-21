#pragma once
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <span>
#include <string>


#include "event_format.h"
#include "memory_pool.h"

struct ParseStats {
	uint64_t total_events= 0;
	uint64_t total_particles = 0;
	uint64_t triggered_events = 0;

	double elapsed_ms = 0.0;
	double throughput_mb_s = 0.0;

};

struct EvnetView {
	const EventHeader* header;
	std::span<const Particle> particles;
};

inline ParseStats run_zero_copy_parser(const std::string& filename) {
	ParseStats stats;

	std::ifstream in(filename, std::ios::binary | std::ios::ate);
	if (!in) {
		std::cerr << "Failed to open " << filename << "\n";
		return stats;
	}

	const size_t file_size = static_cast<size_t>(in.tellg());
	in.seekg(0, std::ios::beg);


	MemoryPool pool(file_size);
	std::byte* raw_buffer = static_cast<std::byte*>(pool.allocate(file_size, 1));
	in.read(reinterpret_cast<char*>(raw_buffer), file_size);
	in.close();

	auto start = std::chrono::high_resolution_clock::now();

	size_t cursor = 0;
	while (cursor + sizeof(EventHeader) <= file_size) {
		const auto* header = reinterpret_cast<const EventHeader*>(raw_buffer + cursor);
		cursor += sizeof(EventHeader);

		const size_t particles_bytes = header->num_particles * sizeof(Particle);
		if (cursor + particles_bytes > file_size) {
			break;
		}


		const auto* first_particle = reinterpret_cast<const Particle*>(raw_buffer + cursor);
		std::span<const Particle> particles(first_particle, header->num_particles);
		cursor += particles_bytes;

		EvnetView event{ header, particles };

		bool passerd_trigger = false;
		for (const Particle& p : event.particles) {
			if (p.type == 1 && p.energy > 100.0f) {
				float pt = std::sqrt(p.px * p.px + p.py * p.py);
				if (pt > 30.f) {
					passerd_trigger = true;
					break;
				}
			}

		}

		stats.total_events++;
		stats.total_particles += event.header->num_particles;
		if (passerd_trigger) {
			stats.triggered_events++;
		}

	}


	auto end = std::chrono::high_resolution_clock::now();
	std::chrono::duration<double, std::milli> duration = end - start;

	stats.elapsed_ms = duration.count();
	double megabytes = file_size / (1024 * 1024);
	stats.throughput_mb_s = (stats.elapsed_ms > 0.0) ? (megabytes / (stats.elapsed_ms / 1000.0)) : 0.0;

	return stats;

}