#pragma once

#include <cstdint>

#pragma pack(push,1)


struct EventHeader {
	uint32_t event_id;
	uint64_t timestamp;
	uint16_t num_particles;
};

struct Particle {
	uint8_t type;
	float energy;
	float px, py, pz;

};


#pragma pack(pop)

static_assert(sizeof(EventHeader) == 14, "EventHeader must be exactly 14 bytes");
static_assert(sizeof(Particle) == 17, "Particle must be exactly 17 bytes");
