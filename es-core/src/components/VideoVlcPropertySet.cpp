#include "components/VideoVlcComponent.h"
#include "components/VideoVlcInternal.h"

#include "AudioManager.h"
#include "ImageIO.h"
#include "PowerSaver.h"
#include "Settings.h"
#include "SystemConf.h"
#include "ThemeData.h"
#include "renderers/Renderer.h"
#include "resources/TextureResource.h"
#include "utils/RustText.h"
#include "es_rust_core_grid_image.h"
#include "components/PropertyHelpers.h"

#include <SDL3/SDL_mutex.h>
#include <SDL3/SDL_timer.h>
#include <vlc/libvlc_version.h>
#include <vlc/vlc.h>

#include <cmath>

void VideoVlcComponent::setProperty(const std::string name, const ThemeData::ThemeElement::Property& value)
{
	const Vector2f scale = propertyScaleOf(this);

	const uint8_t action = es_core_video_vlc_property_set(Utils::RustText::view(name), static_cast<uint8_t>(value.type));
	if (action == ES_VIDEO_VLC_SET_SIZE_PAIR)
	{
		mSourceBounds.zw() = value.v;   // source bounds
		mFilm->target[0] = value.v.x() * scale.x();
		mFilm->target[1] = value.v.y() * scale.y();
		resize();
	}
	else if (action == ES_VIDEO_VLC_SET_ROUND_CORNERS)
		setRoundCorners(value.f);   // corner radius
	else if (action == ES_VIDEO_VLC_SET_SHADER_PARAMETER)
		setShaderPropertyValue(mCustomShader, name, value.f);   // update parameter
	else
		VideoComponent::setProperty(name, value);   // base properties
}
