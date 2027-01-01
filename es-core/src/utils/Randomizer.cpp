#include "Randomizer.h"

#include "es_rust_core_helpers.h"
#include "utils/RustText.h"

#include <random>

std::random_device Randomizer::RandomDevice;
Randomizer* Randomizer::Instance = nullptr;

Randomizer::Randomizer() : mMt19937(RandomDevice()) { }

int Randomizer::random(int max)
{
	if (max <= 1)
		return 0;

	if (Instance == nullptr)
		Instance = new Randomizer();

	std::uniform_int_distribution<int> uniformDistribution(0, max - 1);
	return uniformDistribution(Instance->mMt19937);
}


std::string Randomizer::generateUUID()
{
	std::string uuid;
	es_core_generate_uuid(&uuid, Utils::RustText::append);
	return uuid;
}
