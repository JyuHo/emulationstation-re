#include "components/ControllerActivityComponent.h"

#include "es_rust_bars.h"
#include "resources/TextureResource.h"
#include "utils/StringUtil.h"
#include "ThemeData.h"
#include "InputManager.h"
#include "Settings.h"
#include "utils/Platform.h"

// Drawing for the status strip. Each enabled section is positioned from the
// left or right edge according to the theme alignment; battery text uses a
// cached texture until the percentage changes. The render pass walks the pads,
// network icon, airplane-mode icon and battery in that order so overlapping
// theme elements keep a stable stacking order.
void ControllerActivityComponent::render(const Transform4x4f& parentTrans)
{
	if (!isVisible())
		return;

	Transform4x4f trans = parentTrans * getTransform();

	auto rect = Renderer::getScreenRect(trans, mSize);
	if (!Renderer::isVisibleOnScreen(rect))
		return;

	Renderer::setMatrix(trans);

	if (Settings::DebugImage())
		Renderer::drawRect(0.0f, 0.0f, mSize.x(), mSize.y(), 0xFFFF0090, 0xFFFF0090);

	const std::vector<StatusBarItem> items = getItems();
	std::vector<EsStatusItem> sizes;
	float textY = 0;
	for (const StatusBarItem& item : items)
	{
		float width = -1;
		if (item.text != nullptr)
		{
			if (mBatteryFont == nullptr)
				mBatteryFont = Font::get(mSize.y() * (Renderer::isSmallScreen() ? 0.55f : 0.70f), FONT_PATH_REGULAR);

			const Vector2f size = mBatteryFont->sizeText(item.value, 1.0);
			width = size.x();
			textY = mSize.y() / 2.0f - size.y() / 2.0f;
		}
		sizes.push_back({ width, item.picture != nullptr });
	}

	uint8_t side = ALIGN_LEFT;
	if (mHorizontalAlignment == ALIGN_CENTER || mHorizontalAlignment == ALIGN_RIGHT)
		side = static_cast<uint8_t>(mHorizontalAlignment);

	const float bar[2] = { mSize.x(), mSize.y() };
	std::vector<EsStatusPlace> places;
	es_status_place({ sizes.data(), sizes.size() }, bar, mSpacing, side, &places, [](void* out, const EsStatusPlace* place)
	    { static_cast<std::vector<EsStatusPlace>*>(out)->push_back(*place); });

	for (size_t i = 0; i < items.size(); ++i)
	{
		if (!renderPicture(places[i].picture, items[i]))
			renderShape(places[i].picture, items[i]);

		if (items[i].text != nullptr)
			renderText(places[i].text, textY, items[i]);
	}

	renderChildren(trans);
}

// The pads, then the guns
void ControllerActivityComponent::addPads(std::vector<StatusBarItem>& items)
{
	const bool showBattery = Settings::ShowControllerBattery();
	const auto& playerJoysticks = InputManager::getInstance()->lastKnownPlayersDeviceIndexes();

	for (int player = 0; player < MAX_PLAYERS; player++)
	{
		PlayerPad& pad = mPads[player];
		pad.index = -1;

		auto it = playerJoysticks.find(player);
		if (it == playerJoysticks.cend() || it->second.index < 0 || it->second.index >= MAX_PLAYERS)
			continue;

		pad.index = it->second.index;
		pad.batteryLevel = it->second.batteryLevel;
		pad.isWheel = it->second.isWheel;

		unsigned int color = mColorShift;
		if (pad.keyState != 0)
			color = pad.keyState == 1 ? mActivityColor : mHotkeyColor;

		const bool hasText = showBattery && pad.batteryLevel >= 0;
		items.push_back({ pad.isWheel ? mWheelTexture : mPadTexture, color, pad.isWheel ? StatusBarItem::Shape::Round : StatusBarItem::Shape::Square, hasText ? &pad.batteryText : nullptr, hasText ? std::to_string(pad.batteryLevel) + "% " : "" });
	}

	for (Gun* gun : InputManager::getInstance()->getGuns())
		if (!gun->isMouse())
			items.push_back({ mGunTexture, gun->isLButtonDown() || gun->isRButtonDown() ? mActivityColor : mColorShift, StatusBarItem::Shape::Square, nullptr, "" });
}

std::vector<StatusBarItem> ControllerActivityComponent::getItems()
{
	std::vector<StatusBarItem> items;
	if ((mView & CONTROLLERS) && Settings::ShowControllerActivity())
		addPads(items);

	if (Settings::ShowNetworkIndicator())
	{
		if ((mView & PLANEMODE) && mPlanemodeEnabled && mPlanemodeImage != nullptr)
			items.push_back({ mPlanemodeImage, mColorShift, StatusBarItem::Shape::None, nullptr, "" });
		else if ((mView & NETWORK) && mNetworkConnected && mNetworkImage != nullptr)
			items.push_back({ mNetworkImage, mColorShift, StatusBarItem::Shape::None, nullptr, "" });
	}

	const std::string showBattery = Settings::getInstance()->getString("ShowBattery");
	if ((mView & BATTERY) && mBatteryInfo.hasBattery && mBatteryImage != nullptr && !showBattery.empty())
		items.push_back({ mBatteryImage, mColorShift, StatusBarItem::Shape::None, showBattery == "text" ? &mBatteryText : nullptr, std::to_string(mBatteryInfo.level) + "%" });

	return items;
}

// What a pad or a gun is without a picture
void ControllerActivityComponent::renderShape(float x, const StatusBarItem& item)
{
	if (item.shape == StatusBarItem::Shape::Round)
		Renderer::drawRoundRect(x, 0.0f, mSize.y(), mSize.y(), mSize.y() / 2.0f, item.color);
	else if (item.shape == StatusBarItem::Shape::Square)
		Renderer::drawRect(x, 0.0f, mSize.y(), mSize.y(), item.color);
}

// False without a picture
bool ControllerActivityComponent::renderPicture(float x, const StatusBarItem& item)
{
	if (item.picture == nullptr || !item.picture->bind())
		return false;

	const auto pixels = item.picture->getPhysicalSize();
	const float size[2] = { static_cast<float>(pixels.x()), static_cast<float>(pixels.y()) };
	const float bar[2] = { mSize.x(), mSize.y() };
	float corners[4];
	if (es_status_picture(x, bar, size, corners))
	{
		const auto [left, top, right, bottom] = corners;
		const unsigned int color = Renderer::convertColor(item.color);
		const Renderer::Vertex vertices[4] = {
			{ { left, top }, { 0.0f, 1.0f }, color },
			{ { left, bottom }, { 0.0f, 0.0f }, color },
			{ { right, top }, { 1.0f, 1.0f }, color },
			{ { right, bottom }, { 1.0f, 0.0f }, color }
		};
		Renderer::drawTriangleStrips(&vertices[0], 4);
	}

	Renderer::bindTexture(0);
	return true;
}

void ControllerActivityComponent::renderText(float x, float y, const StatusBarItem& item)
{
	StatusBarText& text = *item.text;
	if (text.cache == nullptr || text.text != item.value || text.x != x)
	{
		text.text = item.value;
		text.x = x;
		text.cache = std::shared_ptr<TextCache>(mBatteryFont->buildTextCache(item.value, Vector2f(x, y), mColorShift, mSize.x(), Alignment::ALIGN_LEFT, 1.0f));
	}

	text.cache->setColor(item.color);
	mBatteryFont->renderTextCache(text.cache.get());
}
