#include "components/HelpComponent.h"

#include "components/ComponentGrid.h"
#include "components/ImageComponent.h"
#include "components/TextComponent.h"
#include "es_rust_window.h"
#include "utils/RustText.h"
#include "resources/TextureResource.h"
#include "utils/StringUtil.h"
#include "Log.h"
#include "Settings.h"
#include "InputConfig.h"
#include "LocaleES.h"

// space between [icon] and [text] (px)
#define ICON_TEXT_SPACING Renderer::getScreenWidth() * 0.0042f

// space between [text] and next [icon] (px)
#define ENTRY_SPACING (ICON_TEXT_SPACING * 2.0f)

// Bottom help bar. Prompts are laid out as [icon][text] groups in a grid so the
// bar can be clipped and measured as one component. Themes may remap an icon,
// otherwise the built-in SVG names below are used. Widths are percentages of
// the measured bar so the grid does not need a second layout pass. The prompt
// order is reversed in right-to-left locales, and 4:3 screens drop the second
// half of split labels ("A / B") to keep the bar readable.
HelpComponent::HelpComponent(Window* window) : GuiComponent(window)
{
	mHotItem = -1;
}

void HelpComponent::clearPrompts()
{
	mGrid.reset();
	mPrompts.clear();
	updateGrid();
}

void HelpComponent::setPrompts(const std::vector<HelpPrompt>& prompts)
{
	mGrid.reset();
	mPrompts = prompts;
	updateGrid();
}

void HelpComponent::setStyle(const HelpStyle& style)
{
	mGrid.reset();

	if (mStyle.iconMap != style.iconMap)
		mIconCache.clear();

	mStyle = style;
	updateGrid();
}

void HelpComponent::updateGrid()
{
	if (!Settings::getInstance()->getBool("ShowHelpPrompts") || mPrompts.empty())
	{
		mGrid.reset();
		return;
	}

	std::shared_ptr<Font>& font = mStyle.font;

	// [icon] [spacer1] [text] [spacer2]

	std::vector<std::pair<std::shared_ptr<ImageComponent>, std::shared_ptr<TextComponent>>> items;

	int maxWidth = Renderer::getScreenWidth() - ENTRY_SPACING;

	if (Settings::DrawClock())
	{
		std::string clockBuf;
		if (Settings::ClockMode12())
			clockBuf = "__00:00_AM_";
		else
			clockBuf = "__00:00_";

		auto size = mStyle.font->sizeText(clockBuf);
		maxWidth = Renderer::getScreenWidth() - size.x();
	}

	bool is43screen = Renderer::getScreenProportion() < 1.4;

	float width = 0;
	const float height = Math::round(font->getLetterHeight() * 1.25f);
	for (auto it = mPrompts.cbegin(); it != mPrompts.cend(); it++)
	{
		auto icon = std::make_shared<ImageComponent>(mWindow, false);
		icon->setIsLinear(true);

		auto label = InputConfig::buttonLabel(it->first);

		icon->setImage(getIconTexture(label));
		icon->setColorShift(mStyle.iconColor);
		icon->setResize(0, height);

		std::string text = Utils::String::toUpper(it->second);

		if (is43screen)
		{
			// Remove splitted help for 4:3 screens
			text = Utils::RustText::text(es_help_short(Utils::RustText::view(text)));
		}

		auto lbl = std::make_shared<TextComponent>(mWindow, text, font, mStyle.textColor, EsLocale::isRTL() ? Alignment::ALIGN_RIGHT : Alignment::ALIGN_LEFT);

		width += icon->getSize().x() + lbl->getSize().x() + ICON_TEXT_SPACING + ENTRY_SPACING;
		if (width >= maxWidth)
			break;

		if (mStyle.glowSize)
		{
			lbl->setGlowSize(mStyle.glowSize);
			lbl->setGlowColor(mStyle.glowColor);
			lbl->setGlowOffset(mStyle.glowOffset.x(), mStyle.glowOffset.y());
		}

		items.push_back({ icon, lbl });
	}

	mGrid = std::make_shared<ComponentGrid>(mWindow, Vector2i(items.size() * 4, 1));
	mGrid->setSize(width, height);
	for (unsigned int i = 0; i < items.size(); i++)
	{
		int n = i;
		if (EsLocale::isRTL())
		{
			n = items.size() - 1 - i;
		}
		auto item = items.at(n);

		const int col = i * 4;

		if (EsLocale::isRTL())
		{
			mGrid->setColWidthPerc(col, item.second->getSize().x() / width);
			mGrid->setColWidthPerc(col + 1, ENTRY_SPACING / width);
			mGrid->setColWidthPerc(col + 2, item.first->getSize().x() / width);
			mGrid->setColWidthPerc(col + 3, ICON_TEXT_SPACING / width);
			mGrid->setEntry(item.first, Vector2i(col + 2, 0), false, false);
			mGrid->setEntry(item.second, Vector2i(col, 0), false, false);
		}
		else
		{
			mGrid->setColWidthPerc(col, item.first->getSize().x() / width);
			mGrid->setColWidthPerc(col + 1, ICON_TEXT_SPACING / width);
			mGrid->setColWidthPerc(col + 2, item.second->getSize().x() / width);
			mGrid->setColWidthPerc(col + 3, ENTRY_SPACING / width);
			mGrid->setEntry(item.first, Vector2i(col, 0), false, false);
			mGrid->setEntry(item.second, Vector2i(col + 2, 0), false, false);
		}
	}

	mGrid->setPosition(Vector3f(mStyle.position.x(), mStyle.position.y(), 0.0f));
	mGrid->setOrigin(mStyle.origin);
}

std::shared_ptr<TextureResource> HelpComponent::getIconTexture(const std::string& name)
{
	auto it = mIconCache.find(name);
	if (it != mIconCache.cend())
		return it->second;

	auto itMap = mStyle.iconMap.find(name);
	if (itMap != mStyle.iconMap.end() && ResourceManager::getInstance()->fileExists(itMap->second))
	{
		auto tmp = TextureResource::get(itMap->second, false, false, true);
		mIconCache[name] = tmp;
		return tmp;
	}

	const std::string path = Utils::RustText::text(es_help_picture(Utils::RustText::view(name)));
	if (path.empty())
	{
		LOG(LogError) << "Unknown help icon \"" << name << "\"!";
		return nullptr;
	}

	if (!ResourceManager::getInstance()->fileExists(path))
	{
		LOG(LogError) << "Help icon \"" << name << "\" - corresponding image file \"" << path << "\" misisng!";
		return nullptr;
	}

	std::shared_ptr<TextureResource> tex = TextureResource::get(path, false, false, true);
	mIconCache[name] = tex;
	return tex;
}

void HelpComponent::setOpacity(unsigned char opacity)
{
	GuiComponent::setOpacity(opacity);

	// mGrid is null when ShowHelpPrompts is disabled or there are no prompts
	if (mGrid == nullptr)
		return;

	for (auto i = 0; i < (int)mGrid->getChildCount(); i++)
		mGrid->getChild(i)->setOpacity(opacity);
}

void HelpComponent::render(const Transform4x4f& parentTrans)
{
	if (mGrid)
	{
		// Optimize Help rendering by splitting texts & images rendering ( TextComponents use the same shaders programs ) // mGrid->render(trans);
		Transform4x4f trans = parentTrans * getTransform() * mGrid->getTransform();

		std::vector<GuiComponent*> textComponents;

		if (Settings::DebugMouse() && mHotItem >= 0)
		{
			auto rect = GetComponentScreenRect(trans, mGrid->getSize());

			Renderer::setMatrix(trans);

			int gx = 0;

			for (int i = 0; i < mGrid->getGridSize().x(); i += 4)
			{
				int width = mGrid->getColWidth(i) + mGrid->getColWidth(i + 1) + mGrid->getColWidth(i + 2);
				int spacing = mGrid->getColWidth(i + 3);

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

		for (auto i = 0; i < (int)mGrid->getChildCount(); i++)
		{
			auto child = mGrid->getChild(i);

			if (!child->isKindOf<TextComponent>())
				child->render(trans);
			else
				textComponents.push_back(child);
		}

		for (auto child : textComponents)
			child->render(trans);
	}
}

bool HelpComponent::hitTest(int x, int y, Transform4x4f& parentTransform, std::vector<GuiComponent*>* pResult)
{
	bool ret = false;

	if (mGrid)
	{
		Transform4x4f trans = parentTransform * getTransform() * mGrid->getTransform();

		auto rect = Renderer::getScreenRect(trans, mGrid->getSize(), true);

		if (mStyle.font->getHeight(1.5f) > Renderer::getScreenHeight() - mGrid->getPosition().y())
			rect.h = Renderer::getScreenHeight() - rect.y;

		if (rect.x < 20)
		{
			rect.w += rect.x;
			rect.x = 0;
		}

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

		for (int i = 0; i < mGrid->getGridSize().x(); i += 4)
		{
			int width = mGrid->getColWidth(i) + mGrid->getColWidth(i + 1) + mGrid->getColWidth(i + 2) + mGrid->getColWidth(i + 3);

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
	if (button == 1 && pressed && mHotItem >= 0 && mHotItem < (int)mPrompts.size())
	{
		auto action = mPrompts[mHotItem].action;
		if (action != nullptr)
			action();

		return true;
	}

	return button == 1 && mIsMouseOver;
}
