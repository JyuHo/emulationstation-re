#include "romm/RommBiosData.h"

#include "es_rust.h"
#include "utils/RustTexts.h"

// The rules are in Rust: rust/es-utils/src/romm_bios.rs.

namespace Romm
{
	using namespace Utils::RustText;

	static void addMissing(void* out, const EsRommMissing* missing) noexcept
	{
		static_cast<std::vector<MissingBios>*>(out)->push_back({ text(missing->system), text(missing->path), texts(missing->md5s) });
	}

	std::vector<MissingBios> parseBiosReport(const std::vector<std::string>& lines)
	{
		const std::vector<EsText> items = views(lines);
		std::vector<MissingBios> missing;
		es_romm_bios_report({ items.data(), items.size() }, &missing, addMissing);
		return missing;
	}

	const FirmwareRecord* matchFirmware(const MissingBios& missing, const std::vector<FirmwareRecord>& firmware)
	{
		std::vector<EsRommFirmware> files;
		for (const FirmwareRecord& file : firmware)
			files.push_back({ view(file.system), view(file.fileName), view(file.md5) });

		const std::vector<EsText> md5s = views(missing.md5s);
		const EsRommMissing wanted{ view(missing.system), view(missing.path), { md5s.data(), md5s.size() } };
		const size_t found = es_romm_bios_find(&wanted, { files.data(), files.size() });
		return found < firmware.size() ? &firmware[found] : nullptr;
	}
}   // namespace Romm
