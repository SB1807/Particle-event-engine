#include <iostream>
#include <fstream>
#include <random>
#include <vector>


#include "event_format.h"
#include "memory_pool.h"
#include "event_parser.h"
#include "parallel_parser.h"

void test_memory_pool() {
	
	MemoryPool pool(1024 * 1024);


	EventHeader* hdr = pool.create<EventHeader>(EventHeader{ 101, 1700000000000ULL, 2 });
	Particle* p1 = pool.create<Particle>(Particle{ 1,45.2f, 10.0f, -5.0f, 3.2f });
	Particle* p2 = pool.create<Particle>(Particle{ 0, 12.8f, -2.0f, 4.0f, 1.1f });

	std::cout << "\n__Memory pool test__\n";
	std::cout << "Event ID: " << hdr->event_id << " | Particle 1 Energy: " << p1->energy << " GeV\n";
	std::cout << "Bytes used: " << pool.used() << " / " << pool.capacity() << "\n";

	
	pool.reset();
	std::cout << "Bytes used after reset: " << pool.used() << "\n";
}

int main() {
	const uint32_t Total_events = 1'000'000;
	const std::string FILNAME = "events.bin";

	std::ofstream out(FILNAME, std::ios::binary);
	if (!out) {
		std::cerr << "Error opening file for writing: " << FILNAME << std::endl;
		return 1;
	}

	// FIXED SEED
	std::mt19937 rng(42);
	std::uniform_int_distribution<uint16_t> count_dist(1, 5);
	std::uniform_int_distribution<int> type_dist(0, 2);
	std::uniform_real_distribution<float>energy_dist(0.5f, 150.0f);
	std::uniform_real_distribution<float> momentum_dist(-50.0f, 50.0f);


	uint64_t total_particles = 0;
	std::vector<Particle> particles;
	particles.reserve(5);

	std::cout << "Generating " << Total_events << " events...\n";


	for (uint32_t i = 0; i < Total_events; i++) {
		EventHeader header;
		header.event_id = i;
		header.timestamp = 1700000000000ULL + (i * 25ULL);
		header.num_particles = count_dist(rng);


		particles.clear();

		for (uint16_t p = 0; p < header.num_particles; ++p) {
			particles.push_back({
				static_cast<uint8_t>(type_dist(rng)),
				energy_dist(rng),
				momentum_dist(rng),
				momentum_dist(rng),
				momentum_dist(rng),
				});
		}

		out.write(reinterpret_cast<const char*>(&header), sizeof(EventHeader));
		out.write(reinterpret_cast<const char*>(particles.data()), header.num_particles * sizeof(Particle));

		total_particles += header.num_particles;
	}

	out.close();


	uint64_t expected_bytes = (Total_events * sizeof(EventHeader)) + (total_particles * sizeof(Particle));
	std::cout << "Done!\n";
	std::cout << "Total particles: " << expected_bytes << " bytes ( " << (expected_bytes / (1024.0 * 1024.0)) << " MB)\n";

	test_memory_pool();



	std::cout << "\n__ZeroCopy_Parser__\n";
	ParseStats stats = run_zero_copy_parser("events.bin");

	std::cout << "Events parsed: " << stats.total_events << "\n";
	std::cout << "Particles parsed " << stats.total_particles << "\n";
	std::cout << "Trigered events " << stats.triggered_events << "\n";
	std::cout << "Parsed time " << stats.elapsed_ms << "ms\n";
	std::cout << " Throughput : " << stats.throughput_mb_s << "MB/s\n";



	std::cout << "\n__Multi-threaded Parser( " << std::thread::hardware_concurrency() << " threads)__\n";
	ParseStats pstats = run_parallel_parser("events.bin");

	std::cout << "Events parsed:     " << pstats.total_events << "\n";
	std::cout << "Particles parsed: " << pstats.total_particles << "\n";
	std::cout << "Triggered events: " << pstats.triggered_events << "\n";
	std::cout << "Parse time: " << pstats.elapsed_ms << " ms\n";
	std::cout << "Throughput: " << pstats.throughput_mb_s << " MB/s\n";
	std::cout << "Speedup: " << (stats.elapsed_ms / pstats.elapsed_ms) << "x\n";


	return 0;
}