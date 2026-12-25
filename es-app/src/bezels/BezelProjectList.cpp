#include "bezels/BezelProjectList.h"

#include "es_rust.h"
#include "utils/RustText.h"

// The rules are in Rust: rust/es-utils/src/bezels.rs.

namespace bezelproject
{
	using Utils::RustText::append;
	using Utils::RustText::text;
	using Utils::RustText::view;

	std::vector<System> parseSystems(const std::string& list)
	{
		std::vector<System> systems;
		const auto add = [](void* out, const EsBezelSystem* system) noexcept
		{ static_cast<std::vector<System>*>(out)->push_back({ text(system->name), text(system->repository), text(system->folder), text(system->bezel) }); };
		es_bezel_systems(view(list), &systems, add);
		return systems;
	}

	std::vector<Bezel> parseIndex(const std::string& list)
	{
		std::vector<Bezel> index;
		const auto add = [](void* out, EsText md5, EsText file) noexcept
		{ static_cast<std::vector<Bezel>*>(out)->push_back({ text(md5), text(file) }); };
		es_bezel_index(view(list), &index, add);
		return index;
	}

	std::string matchKey(const std::string& fileName)
	{
		std::string key;
		es_bezel_key(view(fileName), &key, append);
		return key;
	}

	std::map<std::string, Bezel> byMatchKey(const std::vector<Bezel>& index)
	{
		std::map<std::string, Bezel> result;
		for (const auto& bezel : index)
			result.emplace(matchKey(bezel.file), bezel);
		return result;
	}

	std::string bezelUrl(const System& system, const std::string& file)
	{
		std::string url;
		es_bezel_address(view(system.repository), view(system.folder), view(file), &url, append);
		return url;
	}

	std::string systemBezelUrl(const System& system)
	{
		std::string url;
		es_bezel_address(view(system.repository), {}, view(system.systemBezel), &url, append);
		return url;
	}

	std::string urlEncode(const std::string& s)
	{
		std::string result;
		es_bezel_escape(view(s), &result, append);
		return result;
	}

	bool isIgnoredFile(const std::string& fileName)
	{
		return es_bezel_is_ignored(view(fileName));
	}
}
