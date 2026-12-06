#include "CollectionSystemManager.h"
#include "CollectionSystemInternal.h"

#include "guis/GuiInfoPopup.h"
#include "utils/FileSystemUtil.h"
#include "utils/StringUtil.h"
#include "views/gamelist/IGameListView.h"
#include "views/ViewController.h"
#include "FileData.h"
#include "FileSorts.h"
#include "FileFilterIndex.h"
#include "Log.h"
#include "Settings.h"
#include "SystemData.h"
#include "ThemeData.h"
#include "LocaleES.h"
#include <pugixml/src/pugixml.hpp>
#include <fstream>
#include "Gamelist.h"
#include "views/gamelist/ISimpleGameListView.h"
#include "PlatformId.h"
#include "utils/ThreadPool.h"
#include "Genres.h"
#include "Paths.h"

bool systemByAlphaSort(SystemData* sys1, SystemData* sys2)
{
	std::string name1 = Utils::String::toUpper(sys1->getFullName());
	std::string name2 = Utils::String::toUpper(sys2->getFullName());
	return name1.compare(name2) < 0;
}

bool systemByManufacurerSort(SystemData* sys1, SystemData* sys2)
{
	// Move collection at End
	if (sys1->isCollection() != sys2->isCollection())
		return sys2->isCollection();

	// Move custom collections before auto collections
	if (sys1->isCollection() && sys2->isCollection())
	{
		std::string hw1 = Utils::String::toUpper(sys1->getSystemMetadata().hardwareType);
		std::string hw2 = Utils::String::toUpper(sys2->getSystemMetadata().hardwareType);

		if (hw1 != hw2)
			return hw1.compare(hw2) >= 0;
	}

	// Order by manufacturer
	std::string mf1 = Utils::String::toUpper(sys1->getSystemMetadata().manufacturer);
	std::string mf2 = Utils::String::toUpper(sys2->getSystemMetadata().manufacturer);

	if (mf1 != mf2)
		return mf1.compare(mf2) < 0;

	// Then by release date
	if (sys1->getSystemMetadata().releaseYear < sys2->getSystemMetadata().releaseYear)
		return true;
	else if (sys1->getSystemMetadata().releaseYear > sys2->getSystemMetadata().releaseYear)
		return false;

	// Then by name
	std::string name1 = Utils::String::toUpper(sys1->getName());
	std::string name2 = Utils::String::toUpper(sys2->getName());
	return name1.compare(name2) < 0;
}

bool systemBySubgroupSort(SystemData* sys1, SystemData* sys2)
{
	// Move collection at End
	if (sys1->isCollection() != sys2->isCollection())
		return sys2->isCollection();

	// Move custom collections before auto collections
	if (sys1->isCollection() && sys2->isCollection())
	{
		std::string hw1 = Utils::String::toUpper(sys1->getSystemMetadata().hardwareType);
		std::string hw2 = Utils::String::toUpper(sys2->getSystemMetadata().hardwareType);

		if (hw1 != hw2)
			return hw1.compare(hw2) >= 0;
	}

	// Order by manufacturer
	std::string mf1 = Utils::String::toUpper(sys1->getSystemMetadata().manufacturer);
	std::string mf2 = Utils::String::toUpper(sys2->getSystemMetadata().manufacturer);

	if (mf1 != mf2)
		return mf1.compare(mf2) < 0;

	// Order by hardware
	if (!sys1->isCollection() || !sys2->isCollection())
	{
		std::string hw1 = Utils::String::toUpper(sys1->getSystemMetadata().hardwareType);
		std::string hw2 = Utils::String::toUpper(sys2->getSystemMetadata().hardwareType);
		if (hw1 != hw2)
			return hw1.compare(hw2) < 0;
	}

	// Then by release date
	if (sys1->getSystemMetadata().releaseYear < sys2->getSystemMetadata().releaseYear)
		return true;
	else if (sys1->getSystemMetadata().releaseYear > sys2->getSystemMetadata().releaseYear)
		return false;

	// Then by name
	std::string name1 = Utils::String::toUpper(sys1->getName());
	std::string name2 = Utils::String::toUpper(sys2->getName());
	return name1.compare(name2) < 0;
}

bool systemByReleaseDate(SystemData* sys1, SystemData* sys2)
{
	// Order by hardware
	int mf1 = sys1->getSystemMetadata().releaseYear;
	int mf2 = sys2->getSystemMetadata().releaseYear;
	if (mf1 != mf2)
		return mf1 < mf2;

	// Move collection at Begin
	if (sys1->isCollection() != sys2->isCollection())
		return !sys2->isCollection();

	// Then by name
	std::string name1 = Utils::String::toUpper(sys1->getName());
	std::string name2 = Utils::String::toUpper(sys2->getName());
	return name1.compare(name2) < 0;
}

bool systemByHardwareSort(SystemData* sys1, SystemData* sys2)
{
	// Move collection at End
	if (sys1->isCollection() != sys2->isCollection())
		return sys2->isCollection();

	// Order by hardware
	std::string mf1 = Utils::String::toUpper(sys1->getSystemMetadata().hardwareType);
	std::string mf2 = Utils::String::toUpper(sys2->getSystemMetadata().hardwareType);
	if (mf1 != mf2)
		return mf1.compare(mf2) < 0;

	// Then by name
	std::string name1 = Utils::String::toUpper(sys1->getName());
	std::string name2 = Utils::String::toUpper(sys2->getName());
	return name1.compare(name2) < 0;
}

bool systemByHardwareYearSort(SystemData* sys1, SystemData* sys2)
{
	// Move collection at End
	if (sys1->isCollection() != sys2->isCollection())
		return sys2->isCollection();

	// Order by hardware
	std::string mf1 = Utils::String::toUpper(sys1->getSystemMetadata().hardwareType);
	std::string mf2 = Utils::String::toUpper(sys2->getSystemMetadata().hardwareType);
	if (mf1 != mf2)
		return mf1.compare(mf2) < 0;

	// Then by year
	int y1 = sys1->getSystemMetadata().releaseYear;
	int y2 = sys2->getSystemMetadata().releaseYear;
	return y1 < y2;
}
