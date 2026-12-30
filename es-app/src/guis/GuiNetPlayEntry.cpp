// Row of the netplay lobby: the game image, the names, and the ROM, core and password markers.
#include "guis/GuiNetPlayEntry.h"

#include "LocaleES.h"
#include "FileData.h"
#include "ThemeData.h"
#include "es_rust_netplay_page.h"
#include "guis/NetPlayGame.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

#include <string>

using Utils::RustText::text;
using Utils::RustText::view;

namespace
{
	void appendNetplayText(void* out, EsRowLabel piece)
	{
		const std::string words = text(piece.text);
		static_cast<std::string*>(out)->append(piece.isTranslated ? _(words.c_str()) : words);
	}

	std::string detailsOf(const NetPlayGame& game)
	{
		std::string details;
		es_netplay_entry_details(view(game.core), view(game.version), game.file != nullptr, game.found, view(game.crc), &details, appendNetplayText);
		return details;
	}
}   // namespace

NetPlayLobbyListEntry::NetPlayLobbyListEntry(Window* window, const NetPlayGame& game)
    : ComponentGrid(window, Vector2i(4, 3))
{
	const auto& theme = ThemeData::getMenuTheme();

	mImage = std::make_shared<ImageComponent>(mWindow);
	// mImage->setIsLinear(true);

	const std::string name = game.file == nullptr ? game.name : game.file->getMetadata(MetaDataId::Name) + " [" + game.file->getSystemName() + "]";

	mText = std::make_shared<TextComponent>(mWindow, name, theme->Text.font, theme->Text.color);
	mText->setLineSpacing(1.5);
	mText->setVerticalAlignment(ALIGN_TOP);

	std::string userInfo;
	es_netplay_entry_user(view(game.user), view(game.country), view(game.frontend), &userInfo, appendNetplayText);

	mSubstring = std::make_shared<TextComponent>(mWindow, userInfo, theme->TextSmall.font, theme->Text.color);
	mSubstring->setOpacity(192);

	mDetails = std::make_shared<TextComponent>(mWindow, detailsOf(game), theme->TextSmall.font, theme->Text.color);
	mDetails->setOpacity(192);

	const std::string lockSign = text(es_netplay_lock_sign(game.hasPassword, game.hasWatchPassword));
	if (!lockSign.empty())
	{
		const std::string sign(lockSign);   // an eye: everybody can watch
		mLockInfo = std::make_shared<TextComponent>(mWindow, sign, Font::get(FONT_SIZE_MEDIUM, FONT_PATH_REGULAR), theme->Text.color);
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

	if (game.file == nullptr)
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

	if (game.file == nullptr || !Utils::FileSystem::exists(game.file->getImagePath()))
		mImage->setImage(":/cartridge.svg");
	else
	{
		mImage->setRoundCorners(0.08f);
		mImage->setImage(game.file->getImagePath());
	}
}

void NetPlayLobbyListEntry::setColor(unsigned int color)
{
	mText->setColor(color);
	mSubstring->setColor(color);
	mDetails->setColor(color);

	if (mLockInfo != nullptr)
		mLockInfo->setColor(color);
}
