#include "guis/GuiHashStart.h"

#include "components/OptionListComponent.h"
#include "views/ViewController.h"
#include "SystemData.h"
#include "LocaleES.h"
#include "es_rust_choices.h"
#include "es_rust_ui_more.h"
#include "utils/RustText.h"
#include "utils/RustTexts.h"

// The system whose games are shown, or those of its group
static std::unordered_set<std::string> openSystems()
{
	const auto& state = ViewController::get()->getState();
	auto* system = state.viewing == ViewController::GAME_LIST ? state.getSystem() : nullptr;
	const bool hasSystem = system != nullptr;
	const std::string name = hasSystem ? system->getName() : "";
	const bool isGroup = hasSystem && system->isGroupSystem();
	std::vector<std::string> children;
	if (isGroup)
	{
		const auto groupChildren = system->getGroupChildSystemNames(name);
		children.assign(groupChildren.cbegin(), groupChildren.cend());
	}
	const auto views = Utils::RustText::views(children);
	std::unordered_set<std::string> open;
	es_hash_open_systems(state.viewing == ViewController::GAME_LIST, hasSystem, Utils::RustText::view(name), isGroup, { views.data(), views.size() }, &open,
	    [](void* out, EsText child)
	    { static_cast<std::unordered_set<std::string>*>(out)->insert(Utils::RustText::text(child)); });
	return open;
}

GuiHashStart::GuiHashStart(Window* window, ThreadedHasher::HasherType type)
    : GuiComponent(window), mType(type), mMenu(window, _("INDEX GAMES"))
{
	addChild(&mMenu);

	mFilters = std::make_shared<OptionListComponent<bool>>(mWindow, _("GAMES TO INDEX"), false);
	mFilters->add(_("ALL"), true, false);
	mFilters->add(_("ONLY MISSING"), false, true);
	mMenu.addWithLabel(_("GAMES TO INDEX"), mFilters);

	const auto open = openSystems();
	const bool forNetplay = (type & ThreadedHasher::HASH_NETPLAY_CRC) != 0;
	const bool forAchievements = (type & ThreadedHasher::HASH_CHEEVOS_MD5) != 0;

	mSystems = std::make_shared<OptionListComponent<SystemData*>>(mWindow, _("SYSTEMS INCLUDED"), true);
	for (auto* system : SystemData::sSystemVector)
	{
		if (!system->isGameSystem())
			continue;

		const EsIndexed indexed = {
			.hasNetplay = forNetplay && system->isNetplaySupported(),
			.hasAchievements = forAchievements && system->isCheevosSupported(),
			.hasPlatform = !system->getPlatformIds().empty(),
			.isOpen = open.contains(system->getName()),
		};
		const EsIndexRow row = es_index_row(indexed, forNetplay, forAchievements, !open.empty());
		if (row != EsIndexRow::Hidden)
			mSystems->add(system->getFullName(), system, row == EsIndexRow::Checked);
	}

	mMenu.addWithLabel(_("SYSTEMS INCLUDED"), mSystems);

	mMenu.addButton(_("START"), _("START"), std::bind(&GuiHashStart::start, this));
	mMenu.addButton(_("BACK"), _("BACK"), [&] { delete this; });

	if (Renderer::ScreenSettings::fullScreenMenus())
		mMenu.setPosition((Renderer::getScreenWidth() - mMenu.getSize().x()) / 2, (Renderer::getScreenHeight() - mMenu.getSize().y()) / 2);
	else
		mMenu.setPosition((Renderer::getScreenWidth() - mMenu.getSize().x()) / 2, Renderer::getScreenHeight() * 0.15f);
}

void GuiHashStart::start()
{
	if (!ThreadedHasher::checkCloseIfRunning(mWindow))
		return;

	std::set<std::string> systems;
	for (auto sys : mSystems->getSelectedObjects())
		systems.insert(sys->getName());

	bool allGames = mFilters->getSelected();

	ThreadedHasher::start(mWindow, mType, allGames, false, &systems);
}

bool GuiHashStart::input(InputConfig* config, Input input)
{
	bool consumed = GuiComponent::input(config, input);
	if (consumed)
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
	}

	return false;
}

std::vector<HelpPrompt> GuiHashStart::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts = mMenu.getHelpPrompts();
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK")));
	prompts.push_back(HelpPrompt("start", _("CLOSE")));
	return prompts;
}
