#include "AsyncNotificationComponent.h"

#include "es_rust_core_components_b.h"
#include "es_rust_notification_widgets.h"
#include "ThemeData.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"
#include "resources/TextureResource.h"
#include "utils/RustText.h"

AsyncNotificationComponent::AsyncNotificationComponent(Window* window, bool actionLine)
    : RustThemeComponent(window)
{
	mPercent = -1;

	auto theme = ThemeData::getMenuTheme();
	mBackgroundCorner = theme->Background.cornerSize;
	mBehind.set(theme->Background.menuShader, false);

	const EsAsyncNotificationLook look = {
		Utils::RustText::view(theme->Background.path),
		theme->Background.color,
		theme->Background.centerColor,
		{ theme->Background.cornerSize.x(), theme->Background.cornerSize.y() },
		theme->TextSmall.color,
		theme->Text.color,
	};
	float size[2];
	es_async_notification_init(state(), TextureResource::all(), theme->TextSmall.font->rust(), &look, actionLine, size);

	setSize(size[0], size[1]);

	// Top right
	const float screen[2] = { static_cast<float>(Renderer::getScreenWidth()), static_cast<float>(Renderer::getScreenHeight()) };
	float position[2];
	es_async_notification_position(screen, size, position);
	setPosition(position[0], position[1], 0);
	setOpacity(200);
}

AsyncNotificationComponent::~AsyncNotificationComponent()
{
	mBehind.forget();
}

void AsyncNotificationComponent::close()
{
	mProgress.isClosing = true;
	mProgress.time = -1;
}

void AsyncNotificationComponent::updateText(const std::string& text, const std::string& action)
{
	std::unique_lock<std::mutex> lock(mMutex);

	mNextGameName = text;
	mNextAction = action;
}

void AsyncNotificationComponent::updatePercent(int percent)
{
	std::unique_lock<std::mutex> lock(mMutex);

	mPercent = percent;
}

void AsyncNotificationComponent::updateTitle(const std::string& text)
{
	std::unique_lock<std::mutex> lock(mMutex);

	mNextTitle = text;
}

void AsyncNotificationComponent::render(const Transform4x4f& parentTrans)
{
	std::unique_lock<std::mutex> lock(mMutex);

	es_async_notification_set_texts(state(), Utils::RustText::view(mNextTitle), Utils::RustText::view(mNextGameName), Utils::RustText::view(mNextAction));
	es_async_notification_set_percent(state(), mPercent);
	RustComponent::render(parentTrans);
}

void AsyncNotificationComponent::update(int deltaTime)
{
	RustComponent::update(deltaTime);

	// compute fade effects
	mProgress.look.opacity = getOpacity();
	es_progress_wait(&mProgress, deltaTime);
	setOpacity(mProgress.look.opacity);
}

void AsyncNotificationComponent::changeBehind(const Transform4x4f& place, const Vector2f& size)
{
	mBehind.change(place, size, mBackgroundCorner, getOpacity(), false);
}
