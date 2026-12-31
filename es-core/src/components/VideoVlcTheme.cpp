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
#include "utils/StringUtil.h"

#include <SDL3/SDL_mutex.h>
#include <SDL3/SDL_timer.h>
#include <vlc/libvlc_version.h>
#include <vlc/vlc.h>

#include <cmath>

void VideoVlcComponent::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	using namespace ThemeFlags;

	const ThemeData::ThemeElement* elem = theme->getElement(view, element, "video");   // theme element
	if (!elem)
		return;   // defaults apply

	if (elem->has("effect"))
	{
		setFromTheme(*elem, { "effect" });
		mConfig.scaleSnapshot = es_film_effect_scales(static_cast<uint8_t>(mFilm->effect));
	}

	if (elem && elem->has("roundCorners"))
		setRoundCorners(elem->get<float>("roundCorners"));   // rounded video

	if (properties & COLOR)
	{
		setFromTheme(*elem, { "color" });

		if (elem->has("linearSmooth"))
			mLinearSmooth = elem->get<bool>("linearSmooth");   // texture filtering

		if (elem->has("saturation"))
			mFilm->saturation = es_clamp_unit(elem->get<float>("saturation"));   // 0..1

		if (ThemeData::parseCustomShader(elem, &mCustomShader))
			updateRoundCorners();   // shader changed

		mStaticImage.setCustomShader(mCustomShader);
	}

	const bool hasLoops = elem->has("loops");
	mLoops = es_video_loops(hasLoops, hasLoops ? elem->get<float>("loops") : 0.0f);   // play count, else loop forever

	VideoComponent::applyTheme(theme, view, element, properties);
}
