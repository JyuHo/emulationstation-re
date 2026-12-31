// Creation and theme loading for the media components owned by the
// detailed container. Each component is only created when the theme asks for
// it, keeping the detailed view cheap on low-end devices.
#include "DetailedContainer.h"

#include "animations/LambdaAnimation.h"
#include "views/ViewController.h"
#include "FileData.h"
#include "SystemData.h"
#include "LocaleES.h"
#include "LangParser.h"
#include "SaveStateRepository.h"
#include "SystemConf.h"
#include "Window.h"
#include "components/ComponentGrid.h"
#include "components/ImageComponent.h"
#include "components/VideoComponent.h"
#include "utils/FileSystemUtil.h"
#include <set>
#include "BindingManager.h"

#include "components/VideoVlcComponent.h"

#include "utils/RustText.h"
#include "es_rust_ui_final_views.h"

#include <algorithm>
#include <utility>

namespace
{
	bool extraFileExists(void*, EsText path) noexcept
	{
		return Utils::FileSystem::exists(Utils::RustText::text(path));
	}
}   // namespace

void DetailedContainer::createImageComponent(ImageComponent** pImage, bool forceLoad, bool allowFading)
{
	if (*pImage != nullptr)
		return;

	auto mSize = mParent->getSize();

	// Image
	auto image = new ImageComponent(mWindow, !Settings::AllImagesAsync() && (forceLoad || mViewType == DetailedContainerType::VideoView));
	image->setAllowFading(allowFading);
	image->setOrigin(0.5f, 0.5f);
	const float screen[] = { mSize.x(), mSize.y() };
	const EsFinalLayoutRect layout = es_final_detail_image_layout(screen, mList->getPosition().y());
	image->setPosition(layout.x, layout.y);
	image->setMaxSize(layout.width, layout.height);
	image->setDefaultZIndex(30);
	mParent->addChild(image);

	*pImage = image;
}

void DetailedContainer::createVideo()
{
	if (mVideo != nullptr)
		return;

	auto mSize = mParent->getSize();

	// video
	// Create the correct type of video window
	mVideo = new VideoVlcComponent(mWindow);

	// Default is IMAGE in Recalbox themes -> video view does not exist
	mVideo->setSnapshotSource(IMAGE);

	mVideo->setOrigin(0.5f, 0.5f);
	const float screen[] = { mSize.x(), mSize.y() };
	const EsFinalLayoutRect layout = es_final_detail_video_layout(screen);
	mVideo->setPosition(layout.x, layout.y);
	mVideo->setSize(layout.width, layout.height);
	mVideo->setStartDelay(2000);
	mVideo->setDefaultZIndex(31);
	mParent->addChild(mVideo);
}

void DetailedContainer::loadIfThemed(ImageComponent** pImage, const std::shared_ptr<ThemeData>& theme, const std::string& element, bool forceLoad, bool loadPath)
{
	using namespace ThemeFlags;

	auto elem = theme->getElement(getName(), element, "image");
	const size_t properties = elem != nullptr ? elem->properties.size() : 0;
	const bool hasVisible = elem != nullptr && elem->has("visible");
	const bool visible = hasVisible && elem->get<bool>("visible");

	if (es_final_themed_image_should_load(forceLoad, elem != nullptr, properties, hasVisible, visible))
	{
		createImageComponent(pImage, element == "md_fanart", element == "md_fanart" && Settings::AllImagesAsync());
		(*pImage)->applyTheme(theme, getName(), element, loadPath ? ALL : ALL ^ (PATH));
	}
	else if ((*pImage) != nullptr)
	{
		removeChild(*pImage);
		delete (*pImage);
		(*pImage) = nullptr;
	}
}

void DetailedContainer::resetThemedExtras()
{
	if (mCustomTheme != nullptr)
	{
		mCustomTheme = nullptr;

		if (mTheme != nullptr)
			onThemeChanged(mTheme);
	}
}

// The part of the theme for this game, if there is one
std::string DetailedContainer::findGameExtras(FileData* file)
{
	std::string folder = mPerGameExtrasPath;
	if (mIsPerGameExtrasPathBinding)
	{
		const std::string evaluated = BindingManager::evaluateBindableExpression(mPerGameExtrasPath, file);
		if (!evaluated.empty())
			folder = Utils::FileSystem::getCanonicalPath(evaluated);
	}

	const std::string stem = Utils::FileSystem::getStem(file->getPath());
	const std::string crc = file->getMetadata(MetaDataId::Crc32);
	std::vector<std::string> files;
	es_game_extras_files(Utils::RustText::view(folder), Utils::RustText::view(stem), Utils::RustText::view(crc), &files, Utils::RustText::addItem);
	std::vector<EsText> paths;
	paths.reserve(files.size());
	for (const std::string& path : files)
		paths.push_back(Utils::RustText::view(path));
	const int found = es_final_first_existing({ paths.data(), paths.size() }, nullptr, extraFileExists);
	return found < 0 ? "" : files.at(found);
}

// Instantiates the extra elements declared by the theme for this game and
// binds their expressions to the current file metadata.
void DetailedContainer::loadThemedExtras(FileData* file)
{
	const std::string path = mPerGameExtrasPath.empty() ? "" : findGameExtras(file);
	auto customTheme = path.empty() ? nullptr : mTheme->clone(getName());
	if (customTheme == nullptr || !customTheme->appendFile(path, true))
	{
		resetThemedExtras();
		return;
	}

	auto currentTheme = mTheme;
	mCustomTheme = std::move(customTheme);
	onThemeChanged(mCustomTheme);
	mTheme = std::move(currentTheme);
}
