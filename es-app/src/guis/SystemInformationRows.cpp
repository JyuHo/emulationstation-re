// What the computer says about itself, made into rows by Rust: rust/es-ffi/src/viewers.rs
#include "guis/SystemInformationRows.h"

#include "ApiSystem.h"
#include "es_rust_views.h"
#include "utils/RustTexts.h"

std::vector<std::pair<std::string, std::string>> SystemInformationRows::read()
{
	const auto lines = ApiSystem::getInstance()->getSystemInformations();
	const auto views = Utils::RustText::views(lines);
	std::vector<std::pair<std::string, std::string>> rows;
	es_system_information({ views.data(), views.size() }, &rows, [](void* out, EsText name, EsText value)
	    { static_cast<decltype(rows)*>(out)->emplace_back(Utils::RustText::text(name), Utils::RustText::text(value)); });
	return rows;
}
