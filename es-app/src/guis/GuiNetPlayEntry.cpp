// Row of the netplay lobby: the game image, the names, and the ROM, core and password markers.
// The entry is copied from the lobby, so the row keeps its state while the list is rebuilt.
#include "guis/GuiNetPlayEntry.h"

#include "LocaleES.h"
#include "FileData.h"
#include "ThemeData.h"
#include "utils/FileSystemUtil.h"

#include <string>

NetPlayLobbyListEntry::NetPlayLobbyListEntry(Window* window, LobbyAppEntry& entry)
    : ComponentGrid(window, Vector2i(4, 3))
{
	mEntry = entry;

	const auto& theme = ThemeData::getMenuTheme();

	mImage = std::make_shared<ImageComponent>(mWindow);
	// mImage->setIsLinear(true);

	std::string name = entry.fileData == nullptr ? entry.game_name : entry.fileData->getMetadata(MetaDataId::Name) + " [" + entry.fileData->getSystemName() + "]";

	mText = std::make_shared<TextComponent>(mWindow, name.c_str(), theme->Text.font, theme->Text.color);
	mText->setLineSpacing(1.5);
	mText->setVerticalAlignment(ALIGN_TOP);

	std::string userInfo = _U("\uf007  ") + entry.username + _U("  \uf0AC  ") + entry.country + _U("  \uf108  ") + entry.frontend;   // _U("  \uf0E8  ") + entry.ip +

	mSubstring = std::make_shared<TextComponent>(mWindow, userInfo.c_str(), theme->TextSmall.font, theme->Text.color);
	mSubstring->setOpacity(192);

	std::string subInfo = _U("\uf11B  ") + entry.core_name + " (" + entry.retroarch_version + ")";

	if (entry.fileData != nullptr)
	{
		if (!entry.isCrcValid)
		{
			if (entry.game_crc == "00000000")
				subInfo = subInfo + "   " + _U("\uf059  ") + _("UNKNOWN ROM VERSION");
			else
				subInfo = subInfo + "   " + _U("\uf05E  ") + _("DIFFERENT ROM");
		}
		else
			subInfo = subInfo + "  " + _U("\uf058  ") + _("SAME ROM");
	}

	if (entry.fileData != nullptr && !entry.coreExists)
		subInfo = subInfo + "   " + _U("\uf071  ") + _("UNAVAILABLE CORE");

	mDetails = std::make_shared<TextComponent>(mWindow, subInfo.c_str(), theme->TextSmall.font, theme->Text.color);
	mDetails->setOpacity(192);

	if (entry.has_password || entry.has_spectate_password)
	{
		if (!entry.has_spectate_password)
			mLockInfo = std::make_shared<TextComponent>(mWindow, std::string(_U("\uf06E")).c_str(), Font::get(FONT_SIZE_MEDIUM, FONT_PATH_REGULAR), theme->Text.color);
		else
			mLockInfo = std::make_shared<TextComponent>(mWindow, std::string(_U("\uf023")).c_str(), Font::get(FONT_SIZE_MEDIUM, FONT_PATH_REGULAR), theme->Text.color);

		mLockInfo->setOpacity(192);
		mLockInfo->setLineSpacing(1);
	}

	setEntry(mImage, Vector2i(0, 0), false, true, Vector2i(1, 3));
	setEntry(mText, Vector2i(2, 0), false, true);
	setEntry(mSubstring, Vector2i(2, 1), false, true);
	setEntry(mDetails, Vector2i(2, 2), false, true);

	if (mLockInfo != nullptr)
		setEntry(mLockInfo, Vector2i(3, 0), false, true, Vector2i(1, 3));

	float rowHeight = mText->getSize().y() * 1.1f + mSubstring->getSize().y() + mDetails->getSize().y();
	float imageColWidth = rowHeight * 1.15f;

	mImage->setOrigin(0.5f, 0.5f);
	mImage->setMaxSize(imageColWidth, rowHeight);
	mImage->setPadding(Vector4f(4.0f));

	if (entry.fileData == nullptr)
	{
		mImage->setColorShift(0x80808080);
		mImage->setOpacity(120);
		mText->setOpacity(150);
		mSubstring->setOpacity(120);
		mDetails->setOpacity(120);
	}

	setColWidth(0, imageColWidth, false);
	setColWidthPerc(1, 0.015f, false);
	setColWidthPerc(3, mLockInfo != nullptr ? 0.055f : 0.002f, false);   // cf FONT_SIZE_LARGE

	setRowHeight(0, mText->getSize().y(), false);
	setRowHeight(1, mSubstring->getSize().y(), false);
	setRowHeight(2, mDetails->getSize().y(), false);

	setSize(Vector2f(0, rowHeight));

	if (entry.fileData == nullptr || !Utils::FileSystem::exists(entry.fileData->getImagePath()))
		mImage->setImage(":/cartridge.svg");
	else
	{
		mImage->setRoundCorners(0.08f);
		mImage->setImage(entry.fileData->getImagePath());
	}
}

LobbyAppEntry& NetPlayLobbyListEntry::getEntry()
{
	return mEntry;
}

void NetPlayLobbyListEntry::setColor(unsigned int color)
{
	mText->setColor(color);
	mSubstring->setColor(color);
	mDetails->setColor(color);

	if (mLockInfo != nullptr)
		mLockInfo->setColor(color);
}
