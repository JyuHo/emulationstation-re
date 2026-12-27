#include "bezels/TheBezelProject.h"

// Rust reads the lists, chooses the bezels and installs them: rust/es-utils/src/bezel_project.rs. The systems, the folders
// and the translations are here.

#include "LocaleES.h"
#include "Paths.h"
#include "Settings.h"
#include "SystemConf.h"
#include "SystemData.h"
#include "es_rust_bezels.h"
#include "es_rust_installer.h"
#include "services/WebRequests.h"
#include "utils/RustTexts.h"
#include "utils/StringUtil.h"

using Utils::RustText::text;
using Utils::RustText::view;
using Utils::RustText::views;

namespace bezelproject
{
	namespace
	{
		const std::string NAME = "thebezelproject";

		// The folders, for the time of a call
		struct Folders
		{
			std::string own = Paths::getConfigPath() + "/" + NAME;
			std::string cache = Paths::getCachePath() + "/" + NAME;
			std::string set = Paths::getUserDecorationsPath() + "/" + NAME;
			EsBezelFolders data = { view(own), view(cache), view(set), Settings::UseFileCache() };
		};

		std::string words(EsRowLabel label, EsText rest)
		{
			const std::string start = text(label.text);
			return (label.isTranslated ? std::string(_(start.c_str())) : start) + text(rest);
		}

		void setError(void* out, EsRowLabel label, EsText rest) noexcept
		{
			*static_cast<std::string*>(out) = words(label, rest);
		}

		void report(void* out, EsRowLabel label, EsText rest) noexcept
		{
			const Progress& progress = *static_cast<const Progress*>(out);
			if (progress)
				progress(words(label, rest));
		}

		SystemData* findSystem(const std::string& name)
		{
			for (auto system : SystemData::sSystemVector)
				if (system->getName() == name && !system->isCollection())
					return system;
			return nullptr;
		}
	}   // namespace

	std::vector<Entry> list(std::string* error)
	{
		std::vector<std::string> names;
		for (auto system : SystemData::sSystemVector)
			if (!system->isCollection())
				names.push_back(system->getName());

		std::vector<Entry> entries;
		const auto add = [](void* out, const EsBezelSystem* system) noexcept
		{ static_cast<std::vector<Entry>*>(out)->push_back({ text(system->name), text(system->repository), system->isInstalled }); };
		const EsWeb web = webRequests();
		const Folders folders;
		const std::vector<EsText> known = views(names);
		std::string why;
		const EsBezelTell failed = { &why, setError };
		es_bezels_list(&web, &folders.data, { known.data(), known.size() }, &entries, add, &failed);
		if (error && !why.empty())
			*error = why;
		return entries;
	}

	std::pair<std::string, int> install(const std::string& name, const Progress& progress)
	{
		SystemData* system = findSystem(name);
		std::vector<EsText> extensions;
		EsBezelGames games{};
		if (system != nullptr)
		{
			extensions = views(system->getExtensions());
			games = { view(system->getStartPath()), { extensions.data(), extensions.size() } };
		}

		const EsWeb web = webRequests();
		const Folders folders;
		std::string error;
		const EsBezelTell failed = { &error, setError };
		const EsBezelTell shown = { const_cast<Progress*>(&progress), report };
		const int count = es_bezels_install(&web, &folders.data, view(name), system != nullptr ? &games : nullptr, &shown, &failed);
		if (count < 0)
			return { error, 1 };

		// The games without a bezel of their own get the system's
		return { Utils::String::format(_("%d games with their own bezel").c_str(), count), 0 };
	}

	std::pair<std::string, int> remove(const std::string& name)
	{
		const EsWeb web = webRequests();
		const Folders folders;
		std::string error;
		const EsBezelTell failed = { &error, setError };
		const bool isRemoved = es_bezels_remove(&web, &folders.data, view(name), &failed);
		return { error, isRemoved ? 0 : 1 };
	}

	void chooseSet(const std::string& system, bool isInstalled)
	{
		const std::string setting = system + ".bezel";
		std::string set;
		if (!es_bezels_after(view(SystemConf::getInstance()->get(setting)), isInstalled, &set, Utils::RustText::append))
			return;

		SystemConf::getInstance()->set(setting, set);
		SystemConf::getInstance()->saveSystemConf();
	}
}   // namespace bezelproject
