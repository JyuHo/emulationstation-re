// What the commands of the system answer, read in Rust: rust/es-utils/src/services.rs
#include "system/SystemServicesInternal.h"

#include "utils/RustText.h"

namespace SystemServices
{
	namespace Detail
	{
		std::vector<std::string> list(EsServiceList what, const std::string& text, const std::string& name)
		{
			std::vector<std::string> items;
			es_service_list(what, Utils::RustText::view(text), Utils::RustText::view(name), &items, Utils::RustText::addItem);
			return items;
		}

		std::string value(EsServiceValue what, const std::string& text, const std::string& name)
		{
			std::string result;
			es_service_value(what, Utils::RustText::view(text), Utils::RustText::view(name), &result, Utils::RustText::append);
			return result;
		}
	}   // namespace Detail
}   // namespace SystemServices
