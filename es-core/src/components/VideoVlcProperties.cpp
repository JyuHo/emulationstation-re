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

ThemeData::ThemeElement::Property VideoVlcComponent::getProperty(const std::string name)
{
	const Vector2f scale = propertyScaleOf(this);

	const uint8_t kind = es_core_video_vlc_property_get(Utils::RustText::view(name));
	if (kind == ES_VIDEO_VLC_GET_SHADER)
		return shaderPropertyValue(mCustomShader, name);
	if (kind == ES_VIDEO_VLC_GET_SIZE)
		return relativePropertySize(mSize, scale);

	return VideoComponent::getProperty(name);
}
