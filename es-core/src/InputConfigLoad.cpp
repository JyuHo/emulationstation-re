// The configurations of the controllers in the files es_input.cfg. Rust reads them (rust/es-utils/src/pad_files.rs).

#include "InputConfigLoad.h"

#include "InputConfig.h"
#include "Log.h"
#include "es_rust_pad_files.h"
#include "utils/RustText.h"

#include <es-launcher/EvdevLayout.h>

using es::launcher::InputBinding;
using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	struct Reading
	{
		InputConfig& config;
		const es::launcher::EvdevLayout* layout;
		std::string guid;
		std::string name;
	};

	void found(void* out, EsText guid, EsText name) noexcept
	{
		auto& reading = *static_cast<Reading*>(out);
		reading.guid = text(guid);
		reading.name = text(name);
		reading.config.clear();
	}

	void add(void* out, EsText name, EsInput input) noexcept
	{
		auto& config = static_cast<Reading*>(out)->config;
		config.mapInput(text(name), Input(config.getDeviceId(), static_cast<InputType>(input.kind), input.id, input.value, true));
	}

	void warn(void* /*out*/, bool isDamaged, EsText message) noexcept
	{
		LOG(isDamaged ? LogError : LogWarning) << "Input config: " << text(message);
	}

	// Batocera's ids are RetroArch udev numbers: back to SDL's
	bool convert(void* out, EsInput* input) noexcept
	{
		InputBinding binding;
		binding.type = input->kind == TYPE_BUTTON ? InputBinding::Type::Button : input->kind == TYPE_AXIS ? InputBinding::Type::Axis
		                                                                                                  : InputBinding::Type::Hat;
		binding.id = input->id;
		binding.value = input->value;
		const auto sdl = static_cast<Reading*>(out)->layout->udevToSdl(binding);
		if (!sdl)
			return false;

		input->id = sdl->id;
		input->value = sdl->value;
		return true;
	}

	bool readFile(const std::string& file, const std::string& name, EsPadSearch search, Reading& reading)
	{
		const EsPadReader reader = { &reading, found, add, warn, convert };
		return es_pad_file_read(view(file), view(reading.config.getDeviceGUIDString()), view(name), search, &reader);
	}
}   // namespace

bool InputConfigLoad::read(const std::string& file, InputConfig& config, bool isApproximate)
{
	Reading reading = { config, nullptr, "", "" };
	if (!readFile(file, config.getDeviceName(), isApproximate ? ES_PAD_APPROXIMATE : ES_PAD_EXACT, reading))
		return false;

	if (isApproximate)
		LOG(LogInfo) << "Approximative device found using guid=" << reading.guid << " name=" << reading.name;
	return true;
}

bool InputConfigLoad::readBatocera(const std::string& file, InputConfig& config, const es::launcher::EvdevLayout& layout)
{
	Reading reading = { config, &layout, "", "" };
	if (!readFile(file, layout.name(), ES_PAD_BATOCERA, reading))
		return false;

	LOG(LogInfo) << "Using Batocera's mapping of " << reading.name << " (" << reading.guid << ") for " << config.getDeviceName();
	return true;
}
