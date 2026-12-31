// Writes the configurations of the controllers. Rust makes the files (rust/es-utils/src/pad_files.rs).

#include "InputConfigSave.h"

#include "InputConfig.h"
#include "Log.h"
#include "es_rust_pad_files.h"
#include "utils/RustText.h"

using Utils::RustText::view;

namespace
{
	// Lends the texts of the device to Rust
	class LentPad
	{
	  public:
		explicit LentPad(InputConfig& config)
		    : mConfig(config), mSource(config.getInputs())
		{
			for (const auto& [name, input] : mSource)
				if (input.configured)
					mInputs.push_back({ view(name), { input.type, input.id, input.value } });
		}

		EsPad get() const
		{
			const int id = mConfig.getDeviceId();
			const char* kind = id == DEVICE_KEYBOARD ? "keyboard" : id == DEVICE_CEC ? "cec"
			                                                                         : "joystick";
			return { view(kind), view(mConfig.getDeviceGUIDString()), view(mConfig.getDeviceName()), { mInputs.data(), mInputs.size() } };
		}

	  private:
		InputConfig& mConfig;
		std::map<std::string, Input> mSource;   // the names that mInputs points to
		std::vector<EsNamedInput> mInputs;
	};
}   // namespace

void InputConfigSave::save(const std::string& file, InputConfig& config)
{
	const LentPad lent(config);
	const EsPad pad = lent.get();
	std::string error;
	if (!es_pad_file_save(view(file), &pad, &error, Utils::RustText::append))
		LOG(LogError) << "Unable to save " << file << ": " << error;
	else if (!error.empty())
		LOG(LogError) << "Error parsing input config: " << error;
}

void InputConfigSave::write(const std::string& file, const std::vector<InputConfig*>& configs)
{
	std::vector<LentPad> lent;
	for (auto* config : configs)
		lent.emplace_back(*config);

	std::vector<EsPad> pads;
	for (const auto& pad : lent)
		pads.push_back(pad.get());
	es_pad_file_write(view(file), { pads.data(), pads.size() });
}
