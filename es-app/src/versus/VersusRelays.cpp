#include "versus/VersusRelays.h"

#include "utils/RustText.h"

#include <array>
#include <string_view>

namespace
{
	struct Place
	{
		std::string_view name;   // the same for every player: the server compares them
		std::string_view address;
	};

	constexpr std::array places = {
		Place{ "madrid", "europe-west1.relay.retroarch.com|55435" },
		Place{ "nyc", "us-east1.relay.retroarch.com|55435" },
		Place{ "saopaulo", "southamerica-east1.relay.retroarch.com|55435" },
		Place{ "singapore", "asia-southeast1.relay.retroarch.com|55435" },
	};
}   // namespace

std::vector<EsVersusRelay> VersusRelays::measure()
{
	std::vector<EsVersusRelay> measured;
	measured.reserve(places.size());
	for (const auto& [name, address] : places)
		measured.push_back({ Utils::RustText::view(name), Utils::RustText::view(address), 0 });
	es_versus_measure(measured.data(), measured.size());

	std::erase_if(measured, [](const auto& relay)
	    { return relay.ping == 0; });
	return measured;
}
