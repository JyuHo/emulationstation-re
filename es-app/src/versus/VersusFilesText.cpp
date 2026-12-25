#include "es_rust.h"
#include "versus/VersusFiles.h"

#include "LocaleES.h"
#include "utils/StringUtil.h"

#include <algorithm>

using Utils::String::format;

// What the player reads about their files
std::string VersusFiles::summary() const
{
	if (!mHasGame)
		return _("You do not have this game");
	switch (mState)
	{
	case EsVersusFiles::Damaged:
		return _("Your file is damaged");
	case EsVersusFiles::Different:
		return _("Your version is different");
	case EsVersusFiles::NoBios:
		return format(_("%s is missing").c_str(), mBios.c_str());
	default:
		return "";
	}
}

std::string VersusFiles::advice() const
{
	if (!mCartridge.empty() && !mHasGame)
		return format(_("This game needs the file %s. Your copy can have another name. Put it with the games of this console, then update the list of the games.").c_str(), mCartridge.c_str());
	if (!mCartridge.empty() && mState == EsVersusFiles::Different)
		return format(_("%s is another version of the game. Both players need this one: %s").c_str(), mFile.c_str(), mCartridge.c_str());
	if (!mHasGame)
		return format(_("This game needs the file %s. Put your copy with your arcade games, then update the list of the games.").c_str(), mFile.c_str());
	switch (mState)
	{
	case EsVersusFiles::Damaged:
		return format(_("%s cannot be opened. Copy it again.").c_str(), mFile.c_str());
	case EsVersusFiles::Different:
		return format(_("%s is not the version that the core %s needs. It does not have:").c_str(), mFile.c_str(), mCore.c_str()) + "\n" + absentFiles();
	case EsVersusFiles::NoBios:
		return format(_("This game also needs the right %s. Put it in the same folder as %s.").c_str(), mBios.c_str(), mFile.c_str());
	default:
		return "";
	}
}

std::string VersusFiles::absentFiles() const
{
	constexpr size_t most = 6;
	std::string list;
	for (size_t i = 0; i < std::min(mAbsent.size(), most); i++)
		list += (i > 0 ? ", " : "") + mAbsent[i];
	return mAbsent.size() > most ? list + "… (" + std::to_string(mAbsent.size()) + ")" : list;
}
