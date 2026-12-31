#include "VolumeInfoComponent.h"

#include "es_rust_core_components_b.h"
#include "es_rust_notification_widgets.h"
#include "ThemeData.h"
#include "PowerSaver.h"
#include "Settings.h"
#include "VolumeControl.h"
#include "renderers/Renderer.h"
#include "resources/Font.h"
#include "resources/TextureResource.h"
#include "utils/RustText.h"

VolumeInfoComponent::VolumeInfoComponent(Window* window, bool actionLine)
    : RustThemeComponent(window)
{
	auto theme = ThemeData::getMenuTheme();
	const bool isSmall = Renderer::isSmallScreen();
	auto font = isSmall ? theme->Text.font : theme->TextSmall.font;

	mBackgroundCorner = theme->Background.cornerSize;
	mBehind.set(theme->Background.menuShader, false);

	const EsVolumeInfoLook look = {
		Utils::RustText::view(theme->Background.path),
		theme->Background.color,
		theme->Background.centerColor,
		{ theme->Background.cornerSize.x(), theme->Background.cornerSize.y() },
		theme->Text.color,
		theme->TextSmall.color,
		isSmall,
	};
	float size[2];
	es_volume_info_init(state(), TextureResource::all(), font->rust(), &look, size);

	setSize(size[0], size[1]);

	// Top left
	const float screen[2] = { static_cast<float>(Renderer::getScreenWidth()), static_cast<float>(Renderer::getScreenHeight()) };
	float position[2];
	es_volume_info_position(screen, position);
	setPosition(position[0], position[1], 0);
}

VolumeInfoComponent::~VolumeInfoComponent()
{
	mBehind.forget();
}

void VolumeInfoComponent::update(int deltaTime)
{
	RustComponent::update(deltaTime);

	if (!Settings::VolumePopup())
	{
		mVolume.shown = -1;
		return;
	}

	if (es_volume_wait(&mVolume, deltaTime) && isVisible())
	{
		setVisible(false);
		PowerSaver::resume();
	}

	if (!es_volume_is_check_time(&mVolume, deltaTime))
		return;

	const int volume = VolumeControl::getInstance()->getVolume();
	if (volume == mVolume.level)
		return;

	es_volume_info_set_level(state(), volume);

	if (es_volume_set(&mVolume, volume) && !isVisible())
	{
		setVisible(true);
		PowerSaver::pause();
	}
}

void VolumeInfoComponent::render(const Transform4x4f& parentTrans)
{
	if (!mVisible || mVolume.shown < 0)
		return;

	const int opacity = es_volume_opacity(&mVolume);
	setOpacity(opacity);
	setScale(opacity / 255.0f);

	RustComponent::render(parentTrans);
}

void VolumeInfoComponent::changeBehind(const Transform4x4f& place, const Vector2f& size)
{
	mBehind.change(place, size, mBackgroundCorner, getOpacity(), false);
}
