#pragma once
#ifndef ES_APP_VIEWS_GAMELIST_GAME_LIST_VIEW_HOSTS_H
#define ES_APP_VIEWS_GAMELIST_GAME_LIST_VIEW_HOSTS_H

// What the game list views ask of the files of a game and of their Rust rules (ui_final_views.rs):
// the icons of the flags and of the folders, the texts of the placeholders and the parent folder.

#include "FileData.h"
#include "LangParser.h"
#include "es_rust_ui_final_views.h"
#include "utils/RustText.h"

#include <string>

namespace GameListViewHosts
{
	inline std::string flagImage(FileData* file)
	{
		const bool isGame = file->getType() == GAME;
		std::string flag;
		if (isGame)
		{
			file->detectLanguageAndRegion(false);
			flag = LangInfo::getFlag(file->getMetadata(MetaDataId::Language), file->getMetadata(MetaDataId::Region));
		}

		std::string path;
		es_final_flag_image(Utils::RustText::view(flag), isGame, &path, Utils::RustText::append);
		return path;
	}

	inline std::string namedTemplate(const std::string& text, const std::string& name)
	{
		std::string result;
		es_final_named_template(Utils::RustText::view(text), Utils::RustText::view(name), &result, Utils::RustText::append);
		return result;
	}

	inline std::string bracketed(const std::string& text)
	{
		std::string result;
		es_final_bracketed(Utils::RustText::view(text), &result, Utils::RustText::append);
		return result;
	}

	struct ParentFolderPlan
	{
		EsFinalParentFolderChoice choice;
		std::string destination;
	};

	inline ParentFolderPlan parentFolderChoice(size_t stackSize, const std::string& neighborName, const std::string& systemName)
	{
		ParentFolderPlan plan = {};
		plan.choice = es_final_parent_folder_choice(stackSize, Utils::RustText::view(neighborName), Utils::RustText::view(systemName),
		    &plan.destination, Utils::RustText::append);
		return plan;
	}
}   // namespace GameListViewHosts

#endif   // ES_APP_VIEWS_GAMELIST_GAME_LIST_VIEW_HOSTS_H
