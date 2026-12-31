#include "Paths.h"
#include "GuiKeyboardLayout.h"

// On-screen keyboard layout picker: draws an SVG keyboard, moves a cursor with the direction
// buttons and returns the selected key names. The x button toggles a combination, y clears the
// selection and the back button cancels. The SVG is recoloured on every move to show the active
// keys and the current position. The keys, the moves and the colours are in screen_keyboard.rs.

#include "es_rust_ui_finish.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "LocaleES.h"
#include "resources/ResourceManager.h"

#include <algorithm>
#include <iterator>
#include <vector>

#define KB_WIDTH 0.92f

namespace
{
	std::string keyAt(EsKeyPlace place)
	{
		return Utils::RustText::text(es_keyboard_key(place));
	}

	std::vector<EsText> views(const std::set<std::string>& keys)
	{
		std::vector<EsText> result;
		std::transform(keys.begin(), keys.end(), std::back_inserter(result), Utils::RustText::view);
		return result;
	}
}   // namespace

GuiKeyboardLayout::GuiKeyboardLayout(Window* window, const std::function<void(const std::set<std::string>&)>& okCallback, std::set<std::string>* activeKeys) : GuiComponent(window), mImageToggle(false), mKeyboard(window, true, false)
{
	setTag("popup");

	mOkCallback = okCallback;

	if (activeKeys != nullptr)
		mActiveKeys = *activeKeys;

	const std::vector<EsText> activeViews = views(mActiveKeys);
	mPlace = es_keyboard_initial_place({ activeViews.data(), activeViews.size() });

	setSize(Renderer::getScreenWidth(), Renderer::getScreenHeight());

	mKeyboard.setOrigin(0.5f, 0.5f);
	mKeyboard.setPosition(Renderer::getScreenWidth() / 2.0f, Renderer::getScreenHeight() / 2.0f);
	mKeyboard.setMaxSize(Renderer::getScreenWidth() * KB_WIDTH, Renderer::getScreenHeight() * KB_WIDTH);
	addChild(&mKeyboard);

	auto path = ResourceManager::getInstance()->getResourcePath(":/kblayout.svg");
	mKeyboardSvg = Utils::FileSystem::readAllText(path);

	paint();
}

GuiKeyboardLayout::~GuiKeyboardLayout()
{
	Utils::FileSystem::removeFile(Paths::getRuntimePath() + "/kblayout-1.svg");
	Utils::FileSystem::removeFile(Paths::getRuntimePath() + "/kblayout-2.svg");
}

bool GuiKeyboardLayout::isEnabled()
{
	return ResourceManager::getInstance()->fileExists(":/kblayout.svg");
}

void GuiKeyboardLayout::paint()
{
	mImageToggle = !mImageToggle;

	const std::vector<EsText> active = views(mActiveKeys);
	const std::vector<EsText> taken = views(mSelectedKeys);
	std::string svg;
	es_keyboard_paint(Utils::RustText::view(mKeyboardSvg), { active.data(), active.size() }, { taken.data(), taken.size() }, mPlace, &svg, Utils::RustText::append);

	auto newPath = Paths::getRuntimePath() + "/kblayout" + std::string(mImageToggle ? "-1" : "-2") + ".svg";

	Utils::FileSystem::writeAllText(newPath, svg);
	mKeyboard.setImage(newPath);
}

bool GuiKeyboardLayout::input(InputConfig* config, Input input)
{
	if (GuiComponent::input(config, input))
		return true;

	if (input.value != 0 && (config->isMappedTo(BUTTON_OK, input) || config->isMappedTo("start", input)))
	{
		if (mOkCallback)
		{
			const std::vector<EsText> selected = views(mSelectedKeys);
			std::set<std::string> set;
			es_keyboard_accepted({ selected.data(), selected.size() }, Utils::RustText::view(keyAt(mPlace)), &set, [](void* out, EsText key)
			    { static_cast<std::set<std::string>*>(out)->insert(Utils::RustText::text(key)); });

			mOkCallback(set);
		}

		delete this;
		return true;
	}

	if (input.value != 0 && (config->isMappedTo("x", input)))
	{
		const std::vector<EsText> selected = views(mSelectedKeys);
		mSelectedKeys.clear();
		es_keyboard_toggled({ selected.data(), selected.size() }, Utils::RustText::view(keyAt(mPlace)), &mSelectedKeys, [](void* out, EsText key)
		    { static_cast<std::set<std::string>*>(out)->insert(Utils::RustText::text(key)); });

		paint();
		return true;
	}

	if (input.value != 0 && (config->isMappedTo("y", input)))
	{
		if (mOkCallback)
			mOkCallback(std::set<std::string>());

		delete this;
		return true;
	}

	if (input.value != 0 && config->isMappedTo(BUTTON_BACK, input))
	{
		delete this;
		return true;
	}

	if (input.value == 0)
		return false;

	EsKeyPlace place = mPlace;
	if (config->isMappedLike("left", input))
		place = es_keyboard_move(place, EsKeyboardMove::Left);
	else if (config->isMappedLike("right", input))
		place = es_keyboard_move(place, EsKeyboardMove::Right);
	else if (config->isMappedLike("down", input))
		place = es_keyboard_move(place, EsKeyboardMove::Down);
	else if (config->isMappedLike("up", input))
		place = es_keyboard_move(place, EsKeyboardMove::Up);

	if (place.x != mPlace.x || place.y != mPlace.y)
	{
		mPlace = place;
		paint();
	}

	return false;
}

std::vector<HelpPrompt> GuiKeyboardLayout::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("BACK")));
	prompts.push_back(HelpPrompt(BUTTON_OK, _("OK")));
	prompts.push_back(HelpPrompt("y", _("RESET")));
	prompts.push_back(HelpPrompt("x", _("ADD COMBINATION KEY")));
	return prompts;
}

