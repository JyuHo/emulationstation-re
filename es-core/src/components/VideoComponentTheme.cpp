#include "components/VideoComponent.h"

#include "resources/ResourceManager.h"
#include "utils/FileSystemUtil.h"
#include "PowerSaver.h"
#include "ThemeData.h"
#include "Window.h"
#include "Paths.h"
#include "utils/RustText.h"
#include "es_rust_core_grid_image.h"
#include <SDL3/SDL_timer.h>
#include "LocaleES.h"

// Video theme element and layout.
void VideoComponent::applyTheme(const std::shared_ptr<ThemeData>& theme, const std::string& view, const std::string& element, unsigned int properties)
{
	using namespace ThemeFlags;

	const ThemeData::ThemeElement* elem = theme->getElement(view, element, "video");
	if (!elem)
		return;

	if (properties & ThemeFlags::SIZE)
	{
		Vector4f clientRectangle = getParent() ? getParent()->getClientRect() : Vector4f(0, 0, (float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());
		Vector2f scale = Vector2f(clientRectangle.z(), clientRectangle.w());

		if (elem->has("size"))
		{
			auto sz = mSourceBounds.zw() = elem->get<Vector2f>("size");
			setResize(sz * scale);
		}
		else if (elem->has("maxSize"))
		{
			auto sz = mSourceBounds.zw() = elem->get<Vector2f>("maxSize");
			setMaxSize(sz * scale);
		}
		else if (elem->has("minSize"))
		{
			auto sz = mSourceBounds.zw() = elem->get<Vector2f>("minSize");
			setMinSize(sz * scale);
		}
	}

	if (elem->has("enabled"))
		mEnabled = elem->get<bool>("enabled");

	if ((properties & ThemeFlags::DELAY) && elem->has("delay"))
		mConfig.startDelay = (unsigned)(elem->get<float>("delay") * 1000.0f);

	if (elem->has("showSnapshotNoVideo"))
		mConfig.showSnapshotNoVideo = elem->get<bool>("showSnapshotNoVideo");

	if (elem->has("showSnapshotDelay"))
		mConfig.showSnapshotDelay = elem->get<bool>("showSnapshotDelay");

	if (elem->has("snapshotSource"))
		mConfig.snapshotSource = static_cast<ImageSource>(es_video_snapshot_source(Utils::RustText::view(elem->get<std::string>("snapshotSource"))));

	if (properties & ThemeFlags::VISIBLE && elem->has("audio"))
		setPlayAudio(elem->get<bool>("audio"));

	GuiComponent::applyTheme(theme, view, element, properties & ~ThemeFlags::SIZE);

	if (properties & PATH)
	{
		if (elem->has("default"))
			mConfig.defaultVideoPath = elem->get<std::string>("default");

		const bool hasPath = elem->has("path");
		const std::string path = hasPath ? elem->get<std::string>("path") : "";
		const uint8_t choice = es_core_video_theme_path(hasPath, Utils::RustText::view(path), !mConfig.defaultVideoPath.empty(), nullptr,
		    [](void*, EsText candidate) -> bool
		    { return Utils::FileSystem::exists(Utils::RustText::text(candidate)); });
		if (choice == ES_VIDEO_THEME_USE_PATH)
		{
			mVideoPath = path;
			mThemedPath = mVideoPath;
		}
		else if (choice == ES_VIDEO_THEME_USE_DEFAULT)
		{
			mVideoPath = mConfig.defaultVideoPath;
			mThemedPath = mVideoPath;
		}
	}

	if (elem->has("defaultSnapshot"))
		mStaticImage.setDefaultImage(elem->get<std::string>("defaultSnapshot"));

	mStaticImage.applyStoryboard(elem, "snapshot");
}
