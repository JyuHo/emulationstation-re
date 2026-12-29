#include "WebImageComponent.h"
#include "components/ComponentGrid.h"
#include "HttpReq.h"
#include "Paths.h"
#include "es_rust_web_image.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"
#include "utils/TimeUtil.h"

#include <algorithm>
#include <cctype>
#include <functional>

// keepInCacheDuration = 0 -> image expire immediately
// keepInCacheDuration = -1 -> image expire never
// keepInCacheDuration = 600 -> image expire in 10 minutes ( 60*10 )
// keepInCacheDuration = 86400 -> image expire in 24 hours ( 60*60*10 )

namespace
{
	bool fileExists(void*, EsText path)
	{
		return Utils::FileSystem::exists(Utils::RustText::text(path));
	}

	int64_t fileChanged(void*, EsText path)
	{
		return static_cast<int64_t>(Utils::FileSystem::getFileCreationDate(Utils::RustText::text(path)).getTime());
	}

	void fileRemove(void*, EsText path)
	{
		Utils::FileSystem::removeFile(Utils::RustText::text(path));
	}

	const EsWebImageFiles FILES = { nullptr, fileExists, fileChanged, fileRemove };

	std::string localFile(const EsWebImage* state)
	{
		std::string path;
		es_web_image_local_file(state, &path, Utils::RustText::append);
		return path;
	}

	std::string takeUrl(EsWebImage* state)
	{
		std::string url;
		es_web_image_take_url_to_load(state, &url, Utils::RustText::append);
		return url;
	}
}   // namespace

WebImageComponent::WebImageComponent(Window* window, double keepInCacheDuration)
    : ImageComponent(window, false),
      mRequest(nullptr), mMaxSize(MaxSizeInfo::Empty), mBusyAnim(nullptr),
      mState(es_web_image_new(keepInCacheDuration))
{
	mOnLoaded = nullptr;
}

void WebImageComponent::resize()
{
	ImageComponent::resize();

	if (mBusyAnim != nullptr)
	{
		if (mSize.x() == 0)
			mBusyAnim->setSize(getTargetSize());
		else
			mBusyAnim->setSize(mSize);
	}

	if (getParent() != nullptr && getParent()->isKindOf<ComponentGrid>())
		getParent()->onSizeChanged();
}

WebImageComponent::~WebImageComponent()
{
	if (mRequest != nullptr)
		delete mRequest;

	if (mBusyAnim != nullptr)
		delete mBusyAnim;

	es_web_image_cleanup(mState, Utils::RustText::view(Paths::getCachePath()), &FILES);
	es_web_image_free(mState);
}

void WebImageComponent::setImage(const std::string& path, bool tile, const MaxSizeInfo& maxSize, bool checkFileExists, bool allowMultiImagePlaylist)
{
	// Remote images are cached under the theme cache path; a query string is
	// folded into a CRC suffix so signed URLs do not collide. Local paths keep
	// the inherited ImageComponent behaviour.
	if (mRequest != nullptr)
	{
		delete mRequest;
		mRequest = nullptr;
	}

	const EsWebImageChoice choice = es_web_image_set_image(mState, Utils::RustText::view(path), Utils::RustText::view(Paths::getCachePath()), static_cast<int64_t>(Utils::Time::now()), &FILES);
	if (choice == ES_WEB_IMAGE_NOT_REMOTE)
	{
		if (path.empty())
			ImageComponent::setImage(nullptr, 0);
		else
		{
			ImageComponent::setImage(path, tile, maxSize, checkFileExists, allowMultiImagePlaylist);
			resize();
		}
		return;
	}
	if (choice == ES_WEB_IMAGE_IGNORE)
		return;
	if (choice == ES_WEB_IMAGE_LOCAL)
	{
		const std::string local = localFile(mState);
		ImageComponent::setImage(local, tile, maxSize, checkFileExists, allowMultiImagePlaylist);
		resize();
		return;
	}

	mMaxSize = maxSize;
}

void WebImageComponent::update(int deltaTime)
{
	ImageComponent::update(deltaTime);

	if (mRequest == nullptr)
		return;

	if (mBusyAnim != nullptr)
		mBusyAnim->update(deltaTime);

	auto status = mRequest->status();
	if (status == HttpReq::REQ_IN_PROGRESS)
		return;

	if (mBusyAnim != nullptr)
	{
		delete mBusyAnim;
		mBusyAnim = nullptr;
	}

	delete mRequest;
	mRequest = nullptr;

	if (es_web_image_request_ready(mState, status == HttpReq::REQ_SUCCESS, &FILES))
	{
		const std::string local = localFile(mState);
		ImageComponent::setImage(local, false, mMaxSize, false);
		resize();
	}
}

void WebImageComponent::render(const Transform4x4f& parentTrans)
{
	if (!isVisible())
		return;

	Transform4x4f trans = parentTrans * getTransform();

	float xClipMargin = mSize.x() / 2.0f;
	int yClipMargin = mSize.y() / 2.0f;

	if (!Renderer::isVisibleOnScreen(
	        trans.translation().x() - xClipMargin,
	        trans.translation().y() - yClipMargin,
	        mSize.x() + 2 * xClipMargin,
	        mSize.y() + 2 * yClipMargin))
		return;

	if (mRequest == nullptr && es_web_image_has_pending(mState))
	{
		const std::string local = localFile(mState);
		std::string localPath = Utils::FileSystem::getParent(local);
		if (!Utils::FileSystem::exists(localPath))
			Utils::FileSystem::createDirectory(localPath);

		mRequest = new HttpReq(takeUrl(mState), local);

		if (mBusyAnim != nullptr)
			delete mBusyAnim;

		mBusyAnim = new BusyComponent(mWindow, "");
		mBusyAnim->setBackgroundVisible(false);
		mBusyAnim->setSize(mSize);
	}

	if (mRequest == nullptr && es_web_image_wait_loaded(mState) && mOnLoaded != nullptr && isImageShown())
	{
		resize();
		mOnLoaded();
		es_web_image_set_wait_loaded(mState, false);
	}

	ImageComponent::render(parentTrans);

	if (mRequest != nullptr && mBusyAnim != nullptr)
		mBusyAnim->render(trans);
}
