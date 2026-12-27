#include "guis/GuiMetaDataEd.h"

#include "ApiSystem.h"
#include "FileData.h"
#include "FileTag.h"
#include "Genres.h"
#include "LocaleES.h"
#include "SystemData.h"
#include "ThemeData.h"
#include "components/OptionListComponent.h"
#include "components/TextComponent.h"
#include "utils/StringUtil.h"

#include <algorithm>

void GuiMetaDataEd::addEmulatorRow(const MetaDataDecl& decl, FileData* file)
{
	if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::GAMESETTINGS))
		return;

	SystemData* system = file->getSystem();
	ComponentListRow row;

	std::string defaultEmul = system->getDefaultEmulator();
	std::string currentEmul = file->getEmulator(false);

	if (defaultEmul.length() == 0)
		mEmulChoice->add(_("AUTO"), "", true);
	else
		mEmulChoice->add(_("AUTO") + " (" + defaultEmul + ")", "", currentEmul.length() == 0);

	for (const auto& core : file->getSystem()->getEmulators())
		mEmulChoice->add(core.name, core.name, core.name == currentEmul);

	const auto& theme = ThemeData::getMenuTheme();
	row.addElement(std::make_shared<TextComponent>(mWindow, Utils::String::toUpper(_("Emulator")), theme->Text.font, theme->Text.color,
	                   EsLocale::isRTL() ? Alignment::ALIGN_RIGHT : Alignment::ALIGN_LEFT),
	    true);
	row.addElement(mEmulChoice, false);

	mList->addRow(row);
	mEmulChoice->setTag(decl.key);
	mEditors.push_back(mEmulChoice);

	mEmulChoice->setSelectedChangedCallback([system, this, file](const std::string& emulatorName)
	    {
		std::string currentCore = file->getCore(false);

		std::string defaultCore = system->getDefaultCore(emulatorName);
		if (emulatorName.length() == 0)
			defaultCore = system->getDefaultCore(system->getDefaultEmulator());

		mCoreChoice->clear();
		if (defaultCore.length() == 0)
			mCoreChoice->add(_("AUTO"), "", false);
		else
			mCoreChoice->add(_("AUTO") + " (" + defaultCore + ")", "", false);

		std::vector<std::string> cores = system->getCoreNames(emulatorName);

		bool found = false;

		for (const auto& core : cores)
		{
			mCoreChoice->add(core, core, currentCore == core);
			if (currentCore == core)
				found = true;
		}

		if (!found)
			mCoreChoice->selectFirstItem();
		else
			mCoreChoice->invalidate(); });
}

void GuiMetaDataEd::addCoreRow(const MetaDataDecl& decl)
{
	if (ApiSystem::getInstance()->isScriptingSupported(ApiSystem::GAMESETTINGS))
		return;

	ComponentListRow row;
	mCoreChoice->setTag(decl.key);

	const auto& theme = ThemeData::getMenuTheme();
	row.addElement(std::make_shared<TextComponent>(mWindow, Utils::String::toUpper(_("Core")), theme->Text.font, theme->Text.color,
	                   EsLocale::isRTL() ? Alignment::ALIGN_RIGHT : Alignment::ALIGN_LEFT),
	    true);
	row.addElement(mCoreChoice, false);

	mList->addRow(row);
	mEditors.push_back(mCoreChoice);

	// force change event to load core list
	mEmulChoice->invalidate();
}

void GuiMetaDataEd::addTagsRow(const MetaDataDecl& decl)
{
	ComponentListRow row;
	auto selectedGenres = Utils::String::split(mMetaData->get(MetaDataId::Tags), ',');

	auto olTags = std::make_shared<OptionListComponent<std::string>>(mWindow, _("TAGS"), true, true);
	olTags->setTag("tags");

	for (const auto& tag : FileTag::Values())
	{
		bool selected = std::find(selectedGenres.cbegin(), selectedGenres.cend(), tag.Name) != selectedGenres.cend();
		olTags->add(tag.displayIcon + " " + _(tag.Name.c_str()), tag.Name, selected);
	}

	const auto& theme = ThemeData::getMenuTheme();
	row.addElement(std::make_shared<TextComponent>(mWindow, Utils::String::toUpper(_("TAGS")), theme->Text.font, theme->Text.color,
	                   EsLocale::isRTL() ? Alignment::ALIGN_RIGHT : Alignment::ALIGN_LEFT),
	    true);
	row.addElement(olTags, false);

	mList->addRow(row);
	mEditors.push_back(olTags);
}

void GuiMetaDataEd::addGenresRow(const MetaDataDecl& decl)
{
	ComponentListRow row;
	auto selectedGenres = Utils::String::split(mMetaData->get(MetaDataId::GenreIds), ',');

	auto genres = std::make_shared<OptionListComponent<std::string>>(mWindow, _("GENRES"), true, true);
	genres->setTag("genres");

	for (const auto& genre : Genres::getGameGenres())
	{
		bool selected = std::find(selectedGenres.cbegin(), selectedGenres.cend(), std::to_string(genre->id)) != selectedGenres.cend();
		genres->add(genre->getLocalizedName(), std::to_string(genre->id), selected, false, genre->parentId > 0);
	}

	const auto& theme = ThemeData::getMenuTheme();
	row.addElement(std::make_shared<TextComponent>(mWindow, Utils::String::toUpper(_("GENRES")), theme->Text.font, theme->Text.color,
	                   EsLocale::isRTL() ? Alignment::ALIGN_RIGHT : Alignment::ALIGN_LEFT),
	    true);
	row.addElement(genres, false);

	mList->addRow(row);
	mEditors.push_back(genres);
}
