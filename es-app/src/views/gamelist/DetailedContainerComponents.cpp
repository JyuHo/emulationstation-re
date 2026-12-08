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

#include <utility>

void DetailedContainer::createImageComponent(ImageComponent** pImage, bool forceLoad, bool allowFading)
{
	if (*pImage != nullptr)
		return;

	const float padding = 0.01f;
	auto mSize = mParent->getSize();

	// Image
	auto image = new ImageComponent(mWindow, !Settings::AllImagesAsync() && (forceLoad || mViewType == DetailedContainerType::VideoView));
	image->setAllowFading(allowFading);
	image->setOrigin(0.5f, 0.5f);
	image->setPosition(mSize.x() * 0.25f, mList->getPosition().y() + mSize.y() * 0.2125f);
	image->setMaxSize(mSize.x() * (0.50f - 2 * padding), mSize.y() * 0.4f);
	image->setDefaultZIndex(30);
	mParent->addChild(image);

	*pImage = image;
}

void DetailedContainer::createVideo()
{
	if (mVideo != nullptr)
		return;

	const float padding = 0.01f;
	auto mSize = mParent->getSize();

	// video
	// Create the correct type of video window
	mVideo = new VideoVlcComponent(mWindow);

	// Default is IMAGE in Recalbox themes -> video view does not exist
	mVideo->setSnapshotSource(IMAGE);

	mVideo->setOrigin(0.5f, 0.5f);
	mVideo->setPosition(mSize.x() * 0.25f, mSize.y() * 0.4f);
	mVideo->setSize(mSize.x() * (0.5f - 2 * padding), mSize.y() * 0.4f);
	mVideo->setStartDelay(2000);
	mVideo->setDefaultZIndex(31);
	mParent->addChild(mVideo);
}

// Creates the label column for every metadata row, using the localized
// captions from the translation catalog.
void DetailedContainer::initMDLabels()
{
	auto mSize = mParent->getSize();
	std::shared_ptr<Font> defaultFont = Font::get(FONT_SIZE_SMALL);

	auto components = getMetaComponents();

	const unsigned int colCount = 2;
	const unsigned int rowCount = (int)(components.size() / 2);

	Vector3f start(mSize.x() * 0.01f, mSize.y() * 0.625f, 0.0f);

	const float colSize = (mSize.x() * 0.48f) / colCount;
	const float rowPadding = 0.01f * mSize.y();

	for (unsigned int i = 0; i < components.size(); i++)
	{
		if (components[i].labelid.empty() || components[i].label == nullptr)
			continue;

		const unsigned int row = i % rowCount;
		Vector3f pos(0.0f, 0.0f, 0.0f);
		if (row == 0)
			pos = start + Vector3f(colSize * (i / rowCount), 0, 0);
		else
		{
			// work from the last component
			GuiComponent* lc = components[i - 1].label;
			pos = lc->getPosition() + Vector3f(0, lc->getSize().y() + rowPadding, 0);
		}

		components[i].label->setFont(defaultFont);
		components[i].label->setPosition(pos);
		components[i].label->setDefaultZIndex(40);
	}
}

// Creates the value components that sit next to the labels. Values are
// regular text components so themes can position them independently.
void DetailedContainer::initMDValues()
{
	auto mSize = mParent->getSize();

	std::shared_ptr<Font> defaultFont = Font::get(FONT_SIZE_SMALL);
	mRating.setSize(defaultFont->getHeight() * 5.0f, (float)defaultFont->getHeight());

	float bottom = 0.0f;

	const float colSize = (mSize.x() * 0.48f) / 2;

	auto components = getMetaComponents();
	for (const auto& mdc : components)
	{
		TextComponent* text = dynamic_cast<TextComponent*>(mdc.component);
		if (text != nullptr)
			text->setFont(defaultFont);

		if (mdc.labelid.empty() || mdc.label == nullptr || mdc.component == nullptr)
			continue;

		const float heightDiff = (mdc.label->getSize().y() - mdc.label->getSize().y()) / 2;
		mdc.component->setPosition(mdc.label->getPosition() + Vector3f(mdc.label->getSize().x(), heightDiff, 0));
		mdc.component->setSize(colSize - mdc.label->getSize().x(), mdc.component->getSize().y());
		mdc.component->setDefaultZIndex(40);

		float testBot = mdc.component->getPosition().y() + mdc.component->getSize().y();
		if (testBot > bottom)
			bottom = testBot;
	}

	mDescription.setPosition(mDescription.getPosition().x(), bottom + mSize.y() * 0.01f);
	mDescription.setSize(mDescription.getSize().x(), mSize.y() - mDescription.getPosition().y());
}

void DetailedContainer::loadIfThemed(ImageComponent** pImage, const std::shared_ptr<ThemeData>& theme, const std::string& element, bool forceLoad, bool loadPath)
{
	using namespace ThemeFlags;

	auto elem = theme->getElement(getName(), element, "image");

	if (forceLoad || (elem && elem->properties.size() > 0 && (!elem->has("visible") || elem->get<bool>("visible"))))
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

// Instantiates the extra elements declared by the theme for this game and
// binds their expressions to the current file metadata.
void DetailedContainer::loadThemedExtras(FileData* file)
{
	if (mPerGameExtrasPath.empty())
	{
		resetThemedExtras();
		return;
	}

	std::string rootPath = mPerGameExtrasPath;

	if (mIsPerGameExtrasPathBinding)
	{
		std::string evaluationResult = BindingManager::evaluateBindableExpression(mPerGameExtrasPath, file);
		if (evaluationResult.size())
			rootPath = Utils::FileSystem::getCanonicalPath(evaluationResult);
	}

	std::string path;

	if (Utils::String::endsWith(rootPath, ".xml") && Utils::FileSystem::exists(rootPath))
		path = rootPath;
	else
	{
		path = Utils::FileSystem::combine(rootPath, Utils::FileSystem::getStem(file->getPath()) + ".xml");

		if (!Utils::FileSystem::exists(path) && !file->getMetadata(MetaDataId::Crc32).empty())
			path = Utils::FileSystem::combine(rootPath, file->getMetadata(MetaDataId::Crc32) + ".xml");

		if (!Utils::FileSystem::exists(path))
			path = Utils::FileSystem::combine(rootPath, Utils::FileSystem::getStem(file->getPath()) + "/theme.xml");

		if (!Utils::FileSystem::exists(path) && !file->getMetadata(MetaDataId::Crc32).empty())
			path = Utils::FileSystem::combine(rootPath, file->getMetadata(MetaDataId::Crc32) + "/theme.xml");

		if (!Utils::FileSystem::exists(path))
		{
			resetThemedExtras();
			return;
		}
	}

	auto customTheme = mTheme->clone(getName());
	if (customTheme->appendFile(path, true))
	{
		auto currentTheme = mTheme;
		mCustomTheme = std::move(customTheme);
		onThemeChanged(mCustomTheme);
		mTheme = std::move(currentTheme);
	}
	else
		resetThemedExtras();
}
