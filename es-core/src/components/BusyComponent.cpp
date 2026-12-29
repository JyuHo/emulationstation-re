#include "BusyComponent.h"

#include "es_rust_busy.h"
#include "resources/TextureResource.h"
#include "resources/Font.h"
#include "utils/RustText.h"
#include "LocaleES.h"
#include "PowerSaver.h"
#include "ThemeData.h"

BusyComponent::BusyComponent(Window* window, const std::string& text)
    : RustThemeComponent(window)
{
	threadMessagechanged = false;
	mutex = SDL_CreateMutex();

	auto theme = ThemeData::getMenuTheme();
	mBackgroundCorner = theme->Background.cornerSize;
	mBehind.set(theme->Background.menuShader, false);
	const std::string initial = text == "__default__" ? _("WORKING...") : text;
	const EsBusyLook look = {
		Utils::RustText::view(theme->Background.path),
		theme->Background.color,
		theme->Background.centerColor,
		{ theme->Background.cornerSize.x(), theme->Background.cornerSize.y() },
		theme->Text.color,
	};
	es_busy_init(state(), TextureResource::all(), theme->Text.font->rust(), Utils::RustText::view(initial), &look);

	PowerSaver::pause();
}

BusyComponent::~BusyComponent()
{
	PowerSaver::resume();
	mBehind.forget();
	SDL_DestroyMutex(mutex);
}

void BusyComponent::setBackgroundVisible(bool visible)
{
	es_busy_set_background(state(), visible);
}

void BusyComponent::setFixedTextWidth(float width)
{
	es_busy_set_fixed_width(state(), width);
}

void BusyComponent::setText(const std::string& txt)
{
	SDL_LockMutex(mutex);
	if (threadMessage != txt)
	{
		threadMessage = txt;
		threadMessagechanged = true;
	}
	SDL_UnlockMutex(mutex);
}

void BusyComponent::render(const Transform4x4f& parentTrans)
{
	std::string message;
	bool hasMessage = false;
	SDL_LockMutex(mutex);
	if (threadMessagechanged)
	{
		threadMessagechanged = false;
		message = threadMessage;
		hasMessage = true;
	}
	SDL_UnlockMutex(mutex);

	if (hasMessage)
		es_busy_set_text(state(), Utils::RustText::view(message));

	RustComponent::render(parentTrans);
}

void BusyComponent::onSizeChanged()
{
	GuiComponent::onSizeChanged();
	es_busy_fit(state());
}

void BusyComponent::changeBehind(const Transform4x4f& place, const Vector2f& size)
{
	mBehind.change(place, size, mBackgroundCorner, getOpacity(), false);
}

void BusyComponent::reset()
{
	// The animation goes on, as before.
}
