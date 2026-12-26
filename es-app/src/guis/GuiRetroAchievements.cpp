// RetroAchievements overview: the loading screen fetches the user summary, then lists the games
// played with their softcore/hardcore progress, box art, score line and completion bar.
#include "guis/GuiMsgBox.h"
#include "guis/GuiRetroAchievements.h"
#include "guis/GuiSettings.h"
#include "components/WebImageComponent.h"
#include "Window.h"
#include "Log.h"
#include "Settings.h"
#include "GuiLoading.h"
#include "components/MultiLineMenuEntry.h"
#include "GuiGameAchievements.h"
#include "SystemData.h"
#include "FileData.h"
#include "views/ViewController.h"

#include <string>
#include "LocaleES.h"

#define WINDOW_WIDTH (float)Math::min(Renderer::getScreenHeight() * 1.125f, Renderer::getScreenWidth() * 0.90f)

// The summary comes from the network, so it is fetched on the loading screen: a failure becomes a
// message box, a success the list itself.
void GuiRetroAchievements::show(Window* window)
{
	window->pushGui(new GuiLoading<RetroAchievementInfo>(window, _("PLEASE WAIT"), 
		[](auto gui)
		{
			auto summary = RetroAchievements::getUserSummary();
			return RetroAchievements::toRetroAchivementInfo(summary);
		}, 
		[window](RetroAchievementInfo ra)
		{
			if (ra.username.empty() && !ra.error.empty())
				window->pushGui(new GuiMsgBox(window, _("AN ERROR OCCURRED") + "\r\n" + ra.error, _("OK")));
			else if (ra.username.empty())
				window->pushGui(new GuiMsgBox(window, _("AN ERROR OCCURRED"), _("OK")));
			else
				window->pushGui(new GuiRetroAchievements(window, ra));
		}));
}

// Completion bar shared by the rows: the softcore part is drawn under the hardcore one, so a game
// finished in both modes shows the hardcore colour over the whole width.
RetroAchievementProgress::RetroAchievementProgress(Window* window, int valueSoftcore, int valueHardcore, int max, const std::string& label)
    : GuiComponent(window),
      mWon({ valueSoftcore, valueHardcore, max })
{ 
	auto theme = ThemeData::getMenuTheme();

	mText = std::make_shared<TextComponent>(mWindow, label, theme->TextSmall.font, theme->Text.color);		
	mText->setVerticalAlignment(Alignment::ALIGN_CENTER);
	mText->setHorizontalAlignment(Alignment::ALIGN_CENTER);
}

void RetroAchievementProgress::onSizeChanged()
{
	GuiComponent::onSizeChanged();

	const EsAchievementsBar bar = es_achievements_bar(mSize.x(), mSize.y(), Renderer::getScreenHeight(), mWon);
	mText->setPosition(bar.textX, bar.textY);
	mText->setSize(bar.textWidth, mText->getFont()->getLetterHeight());
}

void RetroAchievementProgress::setColor(unsigned int color)
{
	mText->setColor(color);
}

void RetroAchievementProgress::render(const Transform4x4f& parentTrans)
{
	if (!isVisible())
		return;

	Transform4x4f trans = parentTrans * getTransform();

	auto rect = Renderer::getScreenRect(trans, mSize);
	if (!Renderer::isVisibleOnScreen(rect))
		return;

	const EsAchievementsBar bar = es_achievements_bar(mSize.x(), mSize.y(), Renderer::getScreenHeight(), mWon);

	Renderer::setMatrix(trans);

	Renderer::drawRect(bar.x, bar.y, bar.width, bar.height, 0xFFFFFF28, 0xFFFFFF28);
	if (bar.softcore > 0)
		Renderer::drawRect(bar.x, bar.y, bar.softcore, bar.height, RETROACHIEVEMENTS_SOFTCORE_COLOR);
	if (bar.hardcore > 0)
		Renderer::drawRect(bar.x, bar.y, bar.hardcore, bar.height, RETROACHIEVEMENTS_HARDCORE_COLOR);

	mText->render(trans);
}	

#include <iostream>
#include <string>
#include "components/CarouselComponent.h"
#include "ThemeData.h"

// One row of the list: a themed grid holding the box art, the game name and console, the score
// line and the progress bar. A game absent from the local library stays listed but dimmed, since
// its achievements can still be browsed.
class RetroAchievementEntry : public ComponentGrid
{
public:
	RetroAchievementEntry(Window* window, RetroAchievementGame& ra) :
		ComponentGrid(window, Vector2i(4, 4))
	{
		mSelected = false;
		mGameInfo = ra;
		mFileData = GuiRetroAchievements::getFileData(mGameInfo.id);

		auto theme = ThemeData::getMenuTheme();
		
		std::map<std::string, std::string> sysMap;
		sysMap["name"] = mFileData ? mFileData->getName() : mGameInfo.name;
		sysMap["consoleName"] = mFileData ? mFileData->getSourceFileData()->getSystem()->getFullName() : mGameInfo.consoleName;		
		sysMap["badge"] = mGameInfo.badge.empty() ? ":/cartridge.svg" : mGameInfo.badge;
		sysMap["wonAchievementsSoftcore"] = std::to_string(mGameInfo.wonAchievementsSoftcore);
		sysMap["wonAchievementsHardcore"] = std::to_string(mGameInfo.wonAchievementsHardcore);
		sysMap["totalAchievements"] = std::to_string(mGameInfo.totalAchievements);
		sysMap["activeOpacity"] = mFileData == nullptr ? "0.6" : "1";
		sysMap["extraOpacity"] = mFileData == nullptr ? "0.3" : "0.7";

		auto templ = new CarouselItemTemplate("template", mWindow);
		templ->loadFromString(R"=====(
			<stackpanel size="1">
				<separator>8</separator>				
				<text multiline="false" linespacing="1" verticalAlignment="center" size="0 1">
					<text>${name}</text>
					<fontPath>${menu.text.font.path}</fontPath>
					<fontSize>${menu.text.font.size}</fontSize>
					<color>${menu.text.color}</color>
					<opacity>${activeOpacity}</opacity>
			  		<storyboard event="activate">
						<animation property="color" to="${menu.text.selectedcolor}"/>
					</storyboard>
					<storyboard event="deactivate">
						<animation property="color" to="${menu.text.color}"/>
					</storyboard>
				</text>			
				<text multiline="false" linespacing="1" verticalAlignment="center" size="0 1">
					<text>[${consoleName}]</text>
					<fontPath>${menu.textsmall.font.path}</fontPath>
					<fontSize>${menu.textsmall.font.size}</fontSize>
					<color>${menu.text.color}</color>
					<opacity>${extraOpacity}</opacity>
					<padding>0 2 0 0</padding> 
					<storyboard event="activate">
						<animation property="color" to="${menu.text.selectedcolor}"/>
					</storyboard>
					<storyboard event="deactivate">
						<animation property="color" to="${menu.text.color}"/>
					</storyboard>
				</text>
			</stackpanel>
			)=====", &sysMap);
		
		mItemTemplate = std::shared_ptr<CarouselItemTemplate>(templ);
		mItemTemplate->updateBindings(nullptr);

		mImage = std::make_shared<WebImageComponent>(mWindow);
		setEntry(mImage, Vector2i(0, 0), false, false, Vector2i(1, 4));
		
		std::string desc; // = mGameInfo.points + " points";
		
		if (mGameInfo.scoreHardcore != mGameInfo.scoreSoftcore || mGameInfo.scoreHardcore == 0)
			desc = Utils::String::format(_("%d of %d softcore points").c_str(), mGameInfo.scoreSoftcore, mGameInfo.possibleScore);

		if (mGameInfo.scoreHardcore != 0)
		{
			if (!desc.empty())
				desc = desc + " - ";

			desc = desc + Utils::String::format(_("%d of %d hardcore points").c_str(), mGameInfo.scoreHardcore, mGameInfo.possibleScore);
		}

		// "42 of 75 softcore points"
		
	//	desc = mFileData ? mFileData->getSourceFileData()->getSystem()->getFullName() : mGameInfo.consoleName;

		mSubstring = std::make_shared<TextComponent>(mWindow, desc, theme->TextSmall.font, theme->Text.color);
		mSubstring->setOpacity(192);

		setEntry(mItemTemplate, Vector2i(2, 1), false, true); // mText
		setEntry(mSubstring, Vector2i(2, 2), false, true);

		const int percent = es_achievements_percent({ mGameInfo.wonAchievementsSoftcore, mGameInfo.wonAchievementsHardcore, mGameInfo.totalAchievements });

		char trstring[256];
		snprintf(trstring, 256, _("%d%% (%d of %d)").c_str(), percent, mGameInfo.wonAchievementsSoftcore, mGameInfo.totalAchievements);
		mProgress = std::make_shared<RetroAchievementProgress>(mWindow, mGameInfo.wonAchievementsSoftcore, mGameInfo.wonAchievementsHardcore, mGameInfo.totalAchievements, Utils::String::trim(trstring));

		setEntry(mProgress, Vector2i(3, 0), false, true, Vector2i(1, 4));

		const EsAchievementsRow place = es_achievements_row(Renderer::getScreenWidth(), Renderer::getScreenHeight(), theme->Text.font->getHeight(), mSubstring->getSize().y());
		for (int line = 0; line < 4; ++line)
			setRowHeightPerc(line, place.lines[line]);

		setColWidthPerc(0, place.columns[0]);
		setColWidthPerc(1, place.columns[1]);
		setColWidthPerc(3, 0.25f);

		mImage->setMaxSize(place.picture, place.picture);
		mImage->setImage(ra.badge.empty() ? ":/cartridge.svg" : ra.badge);

		
		if (mFileData == nullptr)
		{
			mImage->setColorShift(0x80808080);
			mImage->setOpacity(120);
			mSubstring->setOpacity(120);
			mProgress->setOpacity(120);
		}

		setSize(0, place.height);
	}

	void onFocusGained() override 
	{ 
		if (mSelected)
			return;

		mSelected = true;
		mItemTemplate->playDefaultActivationStoryboard(mSelected);
	}

	void	onFocusLost() override 
	{ 
		if (!mSelected)
			return;

		mSelected = false;
		mItemTemplate->playDefaultActivationStoryboard(mSelected);
	}

	void setColor(unsigned int color) override
	{
		mSubstring->setColor(color);
		mProgress->setColor(color);
	}

	std::string gameId()
	{
		if (mFileData == nullptr)
			return "";

		return mFileData->getMetadata(MetaDataId::CheevosId);
	}

private:
	bool mSelected;
	FileData* mFileData;
	std::shared_ptr<TextComponent> mSubstring;
	std::shared_ptr<RetroAchievementProgress> mProgress;

	std::shared_ptr<WebImageComponent> mImage;
	std::shared_ptr<CarouselItemTemplate> mItemTemplate;
		
	RetroAchievementGame mGameInfo;
};

// The subtitle repeats the point totals under the title, the games become rows of the settings
// list, and the "x" action of a row opens its achievements.
GuiRetroAchievements::GuiRetroAchievements(Window* window, RetroAchievementInfo ra) : 
	GuiSettings(window, _("RETROACHIEVEMENTS") + " - " + ra.username, "", nullptr)
{
	// Required for WebImageComponent
	setUpdateType(ComponentListFlags::UPDATE_ALWAYS);

	if (!ra.error.empty())
	{
		setSubTitle(ra.error);
		return;
	}

	auto txt = _("Softcore points") + ":\t" + ra.softpoints; 
	txt += "\r\n" + _("Points (hardcore)") + ":\t" + ra.points;
	if (!ra.rank.empty())
		txt += "\r\n" + _("Rank") + ":\t" + ra.rank;

	setSubTitle(txt);

	if (!ra.userpic.empty())
	{
		auto image = std::make_shared<WebImageComponent>(mWindow, 0);  // image expire immediately
		image->setImage(ra.userpic);
		setTitleImage(image);
	}

	for (auto game : ra.games)
	{
		ComponentListRow row;

		auto itstring = std::make_shared<RetroAchievementEntry>(mWindow, game);		
		if (!game.id.empty())
		{			
			int gameId = Utils::String::toInteger(game.id);
			row.makeAcceptInputHandler([this, gameId] { GuiGameAchievements::show(mWindow, gameId); });

			//std::string longmsg = game.name + "\n" + game.achievements + " achievements\n" + game.points + " points\nLast played : " + game.lastplayed;
		}

		row.addElement(itstring, true);
		//addRow(row);		

		mMenu.getList()->addRow(row, false, false, itstring->gameId());
	}

	mMenu.getList()->setCursorChangedCallback([&](const CursorState& state) { updateHelpPrompts(); });

	centerWindow();
}

void GuiRetroAchievements::centerWindow()
{

	if (Renderer::ScreenSettings::fullScreenMenus())
		mMenu.setSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());
	else
		mMenu.setSize(WINDOW_WIDTH, Renderer::getScreenHeight() * 0.901f);

	mMenu.setPosition((Renderer::getScreenWidth() - mMenu.getSize().x()) / 2, (Renderer::getScreenHeight() - mMenu.getSize().y()) / 2);
}

bool GuiRetroAchievements::input(InputConfig* config, Input input)
{
	if (config->isMappedTo("x", input) && input.value != 0)
	{
		if (mMenu.getList()->size() > 0 && !mMenu.getList()->getSelected().empty())
		{
			auto file = getFileData(mMenu.getList()->getSelected());
			if (file != nullptr)
			{
				Window* window = mWindow;
				while (window->peekGui() && window->peekGui() != ViewController::get())
					delete window->peekGui();

				ViewController::get()->launch(file);
			}
		}

		return true;
	}

	return GuiSettings::input(config, input);
}

std::vector<HelpPrompt> GuiRetroAchievements::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK")));
	prompts.push_back(HelpPrompt(BUTTON_OK, _("VIEW DETAILS")));

	if (mMenu.getList()->size() > 0 && !mMenu.getList()->getSelected().empty())
		prompts.push_back(HelpPrompt("x", _("LAUNCH")));

	return prompts;
}

FileData* GuiRetroAchievements::getFileData(const std::string& cheevosGameId)
{
	for (auto sys : SystemData::sSystemVector)
	{
		if (!sys->isCheevosSupported())
			continue;

		for (auto file : sys->getRootFolder()->getFilesRecursive(GAME))
			if (file->getMetadata(MetaDataId::CheevosId) == cheevosGameId)
				return file;
	}

	return nullptr;
}
