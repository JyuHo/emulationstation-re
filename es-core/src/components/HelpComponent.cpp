#include "components/HelpComponent.h"

#include "es_rust_bars.h"
#include "es_rust_core_components_b.h"
#include "es_rust_help.h"
#include "es_rust_window.h"
#include "utils/RustText.h"
#include "resources/ResourceManager.h"
#include "resources/TextureResource.h"
#include "resources/Font.h"
#include "renderers/Renderer.h"
#include "utils/FileSystemUtil.h"
#include "Log.h"
#include "Settings.h"
#include "InputConfig.h"
#include "LocaleES.h"

// Bottom help bar. The prompts are laid out in Rust from [icon][text] groups, and their pictures and texts are
// drawn there too. The themes may remap an icon; otherwise the built-in SVG names are used. The prompt order is
// reversed in right-to-left locales, and 4:3 screens drop the second half of split labels ("A / B").
HelpComponent::HelpComponent(Window* window)
    : RustComponent(window)
{
	es_help_init(state(), TextureResource::all());
}

void HelpComponent::clearPrompts()
{
	mPrompts.clear();
	updateGrid();
}

void HelpComponent::setPrompts(const std::vector<HelpPrompt>& prompts)
{
	mPrompts = prompts;
	updateGrid();
}

void HelpComponent::setStyle(const HelpStyle& style)
{
	mStyle = style;
	updateGrid();
}

std::string HelpComponent::getIconPath(const std::string& name) const
{
	auto itMap = mStyle.iconMap.find(name);
	if (itMap != mStyle.iconMap.end() && ResourceManager::getInstance()->fileExists(itMap->second))
		return Utils::FileSystem::getCanonicalPath(itMap->second);

	const std::string path = Utils::RustText::text(es_help_picture(Utils::RustText::view(name)));
	if (path.empty())
	{
		LOG(LogError) << "Unknown help icon \"" << name << "\"!";
		return "";
	}

	if (!ResourceManager::getInstance()->fileExists(path))
	{
		LOG(LogError) << "Help icon \"" << name << "\" - corresponding image file \"" << path << "\" misisng!";
		return "";
	}

	return Utils::FileSystem::getCanonicalPath(path);
}

void HelpComponent::updateGrid()
{
	const bool show = Settings::getInstance()->getBool("ShowHelpPrompts") && !mPrompts.empty();
	EsHelpSetup setup = {};
	setup.screen[0] = static_cast<float>(Renderer::getScreenWidth());
	setup.screen[1] = static_cast<float>(Renderer::getScreenHeight());
	setup.iconColor = mStyle.iconColor;
	setup.textColor = mStyle.textColor;
	setup.glowColor = mStyle.glowColor;
	setup.glowSize = mStyle.glowSize;
	setup.glowOffset[0] = mStyle.glowOffset.x();
	setup.glowOffset[1] = mStyle.glowOffset.y();
	setup.isRtl = EsLocale::isRTL();
	setup.showPrompts = show;
	setup.drawClock = Settings::DrawClock();
	setup.clock12 = Settings::ClockMode12();

	std::vector<std::string> paths;
	std::vector<EsHelpItem> items;
	if (show)
	{
		paths.reserve(mPrompts.size());
		items.reserve(mPrompts.size());
		for (const HelpPrompt& prompt : mPrompts)
			paths.push_back(getIconPath(InputConfig::buttonLabel(prompt.first)));
		for (size_t i = 0; i < mPrompts.size(); i++)
			items.push_back({ Utils::RustText::view(paths[i]), Utils::RustText::view(mPrompts[i].second) });
	}

	std::shared_ptr<Font> font = mStyle.font;
	if (font == nullptr)
		font = Font::get(FONT_SIZE_SMALL);

	const EsHelpSize size = es_help_set(state(), font->rust(), &setup, { items.data(), items.size() });
	mShown = static_cast<int>(size.shown);
	mActive = size.isActive;
	if (mActive)
	{
		setSize(size.width, size.height);
		setPosition(mStyle.position.x(), mStyle.position.y(), 0.0f);
		setOrigin(mStyle.origin.x(), mStyle.origin.y());
	}
	else
	{
		setSize(0.0f, 0.0f);
		setPosition(0.0f, 0.0f, 0.0f);
		setOrigin(0.0f, 0.0f);
	}
}

void HelpComponent::render(const Transform4x4f& parentTrans)
{
	if (Settings::DebugMouse() && mHotItem >= 0 && mActive)
	{
		Transform4x4f trans = parentTrans * getTransform();
		auto rect = GetComponentScreenRect(trans, getSize());
		Renderer::setMatrix(trans);
		int gx = 0;
		for (int i = 0; i < mShown * 4; i += 4)
		{
			const int width = static_cast<int>(es_help_column_width(state(), i) + es_help_column_width(state(), i + 1) + es_help_column_width(state(), i + 2));
			const int spacing = static_cast<int>(es_help_column_width(state(), i + 3));
			rect.x = gx - spacing / 2.0f;
			rect.w = width + spacing / 2.0f;
			if (mHotItem == i / 4)
			{
				Renderer::drawRect(rect.x, 0.0f, rect.w, rect.h, 0xFFFFFF10, 0xFFFFFF10);
				break;
			}
			gx += width + spacing;
		}
	}
	RustComponent::render(parentTrans);
}

bool HelpComponent::hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult)
{
	bool ret = false;
	if (mActive)
	{
		Transform4x4f trans = parentTransform * getTransform();
		auto rect = Renderer::getScreenRect(trans, getSize(), true);
		const int32_t rectIn[4] = { rect.x, rect.y, rect.w, rect.h };
		const bool hasFont = mStyle.font != nullptr;
		const float fontHeight = hasFont ? mStyle.font->getHeight(1.5f) : 0.0f;
		int32_t adjusted[4];
		es_help_hit_area(rectIn, hasFont, fontHeight, Renderer::getScreenHeight(), getPosition().y(), adjusted);
		rect.x = adjusted[0];
		rect.y = adjusted[1];
		rect.w = adjusted[2];
		rect.h = adjusted[3];
		if (rect.contains(x, y))
		{
			mIsMouseOver = true;
			ret = true;
			if (pResult != nullptr)
				pResult->push_back(this);
		}
		else
			mIsMouseOver = false;

		mHotItem = -1;
		for (int i = 0; i < mShown * 4; i += 4)
		{
			const int width = static_cast<int>(es_help_item_width(state(), i / 4));
			auto rcItem = Renderer::getScreenRect(trans, Vector2f(width, rect.h), true);
			if (rcItem.contains(x, y))
			{
				mHotItem = i / 4;
				break;
			}
			trans.translate(width, 0);
		}
	}
	else
		mIsMouseOver = false;

	return ret;
}

bool HelpComponent::onMouseClick(int button, bool pressed, int x, int y)
{
	const int shown = mActive ? mShown : 0;
	const ptrdiff_t prompt = mHotItem < 0 ? -1 : es_help_prompt_at(mHotItem, shown, EsLocale::isRTL());
	if (button == 1 && pressed && prompt >= 0)
	{
		auto action = mPrompts[prompt].action;
		if (action != nullptr)
			action();
		return true;
	}
	return button == 1 && mIsMouseOver;
}
