#include "guis/GuiBezelInstaller.h"

// The Bezel Project installer: asynchronously lists the bezel sets available for the installed
// systems, shows whether each one is present or queued, and enqueues the install or update
// through ContentInstaller. The list is rebuilt when the queue reports completion, and each
// entry renders the system's full name and repository. What the rows and the choices say is in
// Rust: rust/es-utils/src/installer_rows.rs

#include "bezels/TheBezelProject.h"
#include "views/ViewController.h"
#include "components/ComponentGrid.h"
#include "SystemData.h"
#include "LocaleES.h"
#include "ContentInstaller.h"
#include "GuiLoading.h"
#include "guis/GuiMsgBox.h"
#include "guis/InstallerChoices.h"
#include "guis/InstallerTexts.h"
#include "utils/RustText.h"

using Utils::RustText::view;

#define WINDOW_WIDTH (float)Math::min(Renderer::getScreenHeight() * 1.125f, Renderer::getScreenWidth() * 0.90f)

GuiBezelInstaller::GuiBezelInstaller(Window* window)
	: GuiComponent(window), mReloadList(1), mMenu(window, _("THE BEZEL PROJECT").c_str())
{
	addChild(&mMenu);
	mMenu.setSubTitle(_("SELECT BEZELS TO INSTALL/REMOVE"));
    mMenu.addButton(_("BACK"), "back", [&] { delete this; });

	centerWindow();

	ContentInstaller::RegisterNotify(this);
}

GuiBezelInstaller::~GuiBezelInstaller()
{
	ContentInstaller::UnregisterNotify(this);
	mWindow->unregisterPostedFunctions(this);
}

// From the thread of the downloads
void GuiBezelInstaller::OnContentInstalled(int contentType, std::string contentName, bool success)
{
	if (contentType != ContentInstaller::CONTENT_BEZEL_INSTALL && contentType != ContentInstaller::CONTENT_BEZEL_UNINSTALL)
		return;

	mWindow->postToUiThread([this, contentType, contentName, success]
	    {
		if (success)
			setInstalled(contentName, contentType == ContentInstaller::CONTENT_BEZEL_INSTALL);
		mReloadList = 2; },
	    this);
}

void GuiBezelInstaller::setInstalled(const std::string& system, bool isInstalled)
{
	for (auto& bezel : mBezels)
		if (bezel.name == system)
			bezel.installed = isInstalled;
}

void GuiBezelInstaller::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	if (mReloadList != 0)
	{
		bool silent = (mReloadList == 2);

		mReloadList = 0;

		if (silent)
			loadList();
		else
			loadBezelsAsync();
	}
}

void GuiBezelInstaller::loadList()
{
	int idx = mMenu.getCursorIndex();
	mMenu.clear();

	int i = 0;
	for (auto bezel : mBezels)
	{
		auto system = SystemData::sSystemVector.firstOrDefault([bezel](SystemData* sys)
		    { return sys->getName() == bezel.name; });
		if (system == nullptr)
			continue;

		ComponentListRow row;
		auto grid = std::make_shared<GuiBezelProjectEntry>(mWindow, bezel);
		row.addElement(grid, true);

		if (!grid->isInstallPending())
			row.makeAcceptInputHandler([this, bezel] { processBezel(bezel); });

		mMenu.addRow(row, i == idx);
		i++;
	}

	centerWindow();
	mReloadList = 0;
}

void GuiBezelInstaller::loadBezelsAsync()
{
	Window* window = mWindow;

	using Listing = std::pair<std::vector<bezelproject::Entry>, std::string>;

	mWindow->pushGui(new GuiLoading<Listing>(mWindow, _("PLEASE WAIT"),
		[](auto gui)
		{
			std::string error;
			auto entries = bezelproject::list(&error);
			return Listing(entries, error);
		},
		[this, window](Listing listing)
		{
			mBezels = listing.first;
			loadList();

			if (mBezels.empty())
				window->pushGui(new GuiMsgBox(window, listing.second.empty() ? _("THE BEZEL PROJECT HAS NO BEZELS FOR YOUR SYSTEMS") : _("AN ERROR OCCURRED") + std::string(": ") + listing.second));
		}
	));
}

void GuiBezelInstaller::centerWindow()
{
	if (Renderer::ScreenSettings::fullScreenMenus())
		mMenu.setSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());
	else
		mMenu.setSize(WINDOW_WIDTH, Renderer::getScreenHeight() * 0.875f);

	mMenu.setPosition((Renderer::getScreenWidth() - mMenu.getSize().x()) / 2, (Renderer::getScreenHeight() - mMenu.getSize().y()) / 2);
}

void GuiBezelInstaller::processBezel(const bezelproject::Entry& bezel)
{
	const std::string name = bezel.name;
	if (name.empty())
		return;

	// nothing says that there are new bezels: they can always be updated
	const auto state = bezel.installed ? EsInstallState::UpdateAvailable : EsInstallState::Available;
	showInstallerChoices(mWindow, name, bezel.repository, state, false, [this, name](EsInstallChoice choice)
	    {
		if (choice == EsInstallChoice::Remove)
			removeBezels(name);
		else
			enqueueInstall(mWindow, ContentInstaller::CONTENT_BEZEL_INSTALL, name, name);
		mReloadList = 2; });
}

void GuiBezelInstaller::removeBezels(const std::string& system)
{
	const auto status = bezelproject::remove(system);
	if (status.second == 0)
	{
		bezelproject::chooseSet(system, false);
		setInstalled(system, false);
	}

	const std::string text = status.second == 0 ? system + " : " + _("BEZELS UNINSTALLED SUCCESSFULLY") : _("AN ERROR OCCURRED") + std::string(": ") + status.first;
	mWindow->displayNotificationMessage(_U("\uF019 ") + text);
}

bool GuiBezelInstaller::input(InputConfig* config, Input input)
{
	if (GuiComponent::input(config, input))
		return true;

	if (input.value != 0 && config->isMappedTo(BUTTON_BACK, input))
	{
		delete this;
		return true;
	}

	if (config->isMappedTo("start", input) && input.value != 0)
	{
		// close everything
		Window* window = mWindow;
		while (window->peekGui() && window->peekGui() != ViewController::get())
			delete window->peekGui();

		return true;
	}
	return false;
}

std::vector<HelpPrompt> GuiBezelInstaller::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts = mMenu.getHelpPrompts();
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK")));
	prompts.push_back(HelpPrompt("start", _("CLOSE")));
	return prompts;
}

//////////////////////////////////////////////////////////////
// GuiBezelProjectEntry
//////////////////////////////////////////////////////////////

GuiBezelProjectEntry::GuiBezelProjectEntry(Window* window, bezelproject::Entry& entry) :
	ComponentGrid(window, Vector2i(4, 3))
{
	mEntry = entry;

	auto theme = ThemeData::getMenuTheme();

	mIsPending =
	    ContentInstaller::IsInQueue(ContentInstaller::CONTENT_BEZEL_INSTALL, entry.name) ||
	    ContentInstaller::IsInQueue(ContentInstaller::CONTENT_BEZEL_UNINSTALL, entry.name);

	mImage = std::make_shared<TextComponent>(mWindow);
	mImage->setColor(theme->Text.color);
	mImage->setHorizontalAlignment(Alignment::ALIGN_CENTER);
	mImage->setVerticalAlignment(Alignment::ALIGN_TOP);
	mImage->setFont(theme->Text.font);
	mImage->setText(Utils::RustText::text(es_installer_sign(entry.installed ? EsInstallState::Installed : EsInstallState::Available, mIsPending, false)));
	mImage->setSize(theme->Text.font->getLetterHeight() * 1.5f, 0);

	std::string name = entry.name;

	auto system = SystemData::sSystemVector.firstOrDefault([entry](SystemData* sys)
	    { return sys->getName() == entry.name; });
	if (system != nullptr)
		name = (*system)->getFullName();

	mText = std::make_shared<TextComponent>(mWindow, name, theme->Text.font, theme->Text.color);
	mText->setLineSpacing(1.5);
	mText->setVerticalAlignment(ALIGN_TOP);

	std::string details;
	es_bezel_details(view(entry.repository), mIsPending, &details, sayInstallerText);

	mSubstring = std::make_shared<TextComponent>(mWindow, details, theme->TextSmall.font, theme->Text.color);
	mSubstring->setOpacity(192);

	setEntry(mImage, Vector2i(0, 0), false, true, Vector2i(1, 3));
	setEntry(mText, Vector2i(2, 0), false, true);
	setEntry(mSubstring, Vector2i(2, 1), false, true);

	const EsInstallSizes sizes = {
		WINDOW_WIDTH,
		static_cast<float>(Renderer::getScreenHeight()),
		theme->Text.font->getHeight(),
		theme->TextSmall.font->getHeight(),
	};
	const EsInstallColumns columns = es_installer_columns(EsInstallKind::Bezel, &sizes);
	setColWidthPerc(0, columns.widths[0], false);
	setColWidthPerc(1, columns.widths[1], false);
	setColWidthPerc(3, columns.widths[3], false);

	const EsInstallLines lines = es_installer_lines(EsInstallKind::Bezel, &sizes, mText->getSize().y(), mSubstring->getSize().y());
	setRowHeightPerc(0, lines.heights[0], false);
	setRowHeightPerc(1, lines.heights[1], false);

	if (mIsPending)
	{
		mImage->setOpacity(120);
		mText->setOpacity(150);
		mSubstring->setOpacity(120);
	}

	setSize(Vector2f(0, lines.height));
}

void GuiBezelProjectEntry::setColor(unsigned int color)
{
	mImage->setColor(color);
	mText->setColor(color);
	mSubstring->setColor(color);
}