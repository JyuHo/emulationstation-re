#include "ApiSystem.h"
#include "ApiSystemXml.h"
#include "es_rust_api_system.h"
#include "Log.h"
#include "utils/RustText.h"

#include <vector>

namespace
{
	void addPad(void* out, const EsPadInfo* pad) noexcept
	{
		PadInfo info;
		info.device = Utils::RustText::text(pad->device);
		info.id = pad->id;
		info.name = Utils::RustText::text(pad->name);
		info.battery = pad->battery;
		info.status = Utils::RustText::text(pad->status);
		info.path = Utils::RustText::text(pad->path);
		static_cast<std::vector<PadInfo>*>(out)->push_back(info);
	}
}   // namespace

std::vector<PadInfo> ApiSystem::getPadsInfo()
{
	LOG(LogInfo) << "ApiSystem::getPadsInfo";

	std::vector<PadInfo> ret;

	auto res = executeEnumerationScript("batocera-padsinfo");
	Utils::Xml::Document doc;
	const auto root = ApiSystemXml::parse(doc, res, "pads");
	es_api_pads(root.document(), root.index(), &ret, addPad);

	return ret;
}
