#include "guis/GuiRommDownload.h"

#include "romm/RommCatalog.h"
#include "romm/RommDownloader.h"

#include "FileData.h"
#include "InputConfig.h"
#include "LocaleES.h"
#include "Log.h"
#include "SystemData.h"
#include "Window.h"
#include "es_rust.h"
#include "guis/GuiMsgBox.h"
#include "renderers/Renderer.h"
#include "utils/RustText.h"
#include "views/ViewController.h"

#include <algorithm>

namespace
{
	// The box keeps one size (BusyComponent::setFixedTextWidth): long names are shortened so the text stays on its two lines
	std::string shortName(const std::string& name)
	{
		std::string text;
		es_romm_short_name(Utils::RustText::view(name), 40, &text, Utils::RustText::append);
		return text;
	}

	std::string progressText(const std::string& name, int percent, long long bytes, long long expected)
	{
		std::string text = _("DOWNLOADING FROM ROMM");
		es_romm_progress(Utils::RustText::view(name), percent, std::max(bytes, 0LL), std::max(expected, 0LL), &text, Utils::RustText::append);
		return text;
	}
}   // namespace

void GuiRommDownload::downloadThenRun(Window* window, FileData* game, const std::function<void()>& onSuccess)
{
	window->pushGui(new GuiRommDownload(window, game, onSuccess));
}

GuiRommDownload::GuiRommDownload(Window* window, FileData* game, const std::function<void()>& onSuccess)
    : GuiComponent(window), mGame(game), mOnSuccess(onSuccess), mBusyAnim(window),
      mCancel(false), mDone(false), mSuccess(false), mTextChanged(false), mExpectedSize(0)
{
	mPath = game->getSourceFileData()->getPath();
	mName = shortName(game->getName());

	setSize((float)Renderer::getScreenWidth(), (float)Renderer::getScreenHeight());

	Romm::RemoteGame remote;
	if (Romm::RommCatalog::getRemoteGame(mPath, remote))
		mExpectedSize = remote.size;

	mText = progressText(mName, 0, 0, mExpectedSize);
	mBusyAnim.setText(mText);
	mBusyAnim.setSize(mSize);
	mBusyAnim.setFixedTextWidth(Renderer::getScreenWidth() * 0.6f);

	mThread = std::thread(&GuiRommDownload::threadDownload, this);
}

GuiRommDownload::~GuiRommDownload()
{
	mCancel = true;

	// The download loop checks the cancel flag every 20 ms, so this join is short
	if (mThread.joinable())
		mThread.join();
}

void GuiRommDownload::threadDownload()
{
	std::string error;

	bool ok = Romm::downloadGame(mPath, [this](int percent, long long bytes)
	    {
		std::string text = progressText(mName, percent, bytes, mExpectedSize);

		std::unique_lock<std::mutex> lock(mMutex);
		if (text != mText)
		{
			mText = text;
			mTextChanged = true;
		} }, &mCancel, error);

	{
		std::unique_lock<std::mutex> lock(mMutex);
		mSuccess = ok;
		mError = error;
	}

	mDone = true;
}

void GuiRommDownload::render(const Transform4x4f& parentTrans)
{
	if (!mVisible)
		return;

	Transform4x4f trans = parentTrans * getTransform();
	renderChildren(trans);
	Renderer::setMatrix(trans);
	mBusyAnim.render(trans);
}

bool GuiRommDownload::input(InputConfig* config, Input input)
{
	if (config->isMappedTo(BUTTON_BACK, input) && input.value != 0)
	{
		mCancel = true;
		return true;
	}

	return true;   // modal
}

std::vector<HelpPrompt> GuiRommDownload::getHelpPrompts()
{
	std::vector<HelpPrompt> prompts;
	prompts.push_back(HelpPrompt(BUTTON_BACK, _("CANCEL")));
	return prompts;
}

void GuiRommDownload::update(int deltaTime)
{
	GuiComponent::update(deltaTime);

	{
		std::unique_lock<std::mutex> lock(mMutex);
		if (mTextChanged)
		{
			mBusyAnim.setText(mText);
			mBusyAnim.setSize(mSize);
			mTextChanged = false;
		}
	}

	mBusyAnim.update(deltaTime);

	if (!mDone)
		return;

	bool success;
	std::string error;
	{
		std::unique_lock<std::mutex> lock(mMutex);
		success = mSuccess;
		error = mError;
	}

	Window* window = mWindow;
	FileData* game = mGame;
	auto onSuccess = mOnSuccess;
	bool cancelled = mCancel;

	delete this;   // joins the (finished) worker

	switch (es_romm_download_result(success, cancelled))
	{
	case EsRommDownloadResult::Ok:
		Romm::onGameDownloaded(game);
		if (onSuccess)
			onSuccess();
		break;
	case EsRommDownloadResult::Error:
		window->pushGui(new GuiMsgBox(window, error, _("OK"), nullptr, ICON_ERROR));
		break;
	default:
		break;
	}
}
