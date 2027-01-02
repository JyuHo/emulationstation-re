#include "romm/RommFirmwareList.h"

#include "es_rust.h"
#include "utils/RustText.h"

// The rules are in Rust: rust/es-utils/src/romm_bios.rs.

namespace Romm
{
	using Utils::RustText::text;

	std::vector<FirmwareRecord> readFirmware(const Utils::Json::Value& list, const std::map<int, std::string>& mapping)
	{
		std::vector<FirmwareRecord> firmware;
		if (!list.exists())
			return firmware;

		const auto add = [](void* out, const EsRommServerFile* file) noexcept
		{ static_cast<std::vector<FirmwareRecord>*>(out)->push_back({ file->id, file->platform, "", text(file->name), text(file->md5), file->size }); };
		es_romm_server_files(list.document(), list.index(), &firmware, add);

		for (FirmwareRecord& file : firmware)
		{
			const auto system = mapping.find(file.platformId);
			if (system != mapping.cend())
				file.system = system->second;
		}

		return firmware;
	}
}   // namespace Romm
