#include <iostream>
#include <fstream>
#include <random>
#include <vector>
#include "event_format.h"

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


	return 0;
}