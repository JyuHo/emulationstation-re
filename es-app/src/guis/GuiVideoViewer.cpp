#include "guis/GuiVideoViewer.h"

#include "Window.h"
#include "utils/FileSystemUtil.h"

void GuiVideoViewer::playVideo(Window* window, const std::string& path)
{
	if (Utils::FileSystem::exists(path))
		window->pushGui(new GuiVideoViewer(window, path));
}

GuiVideoViewer::GuiVideoViewer(Window* window, const std::string& path)
    : GuiComponent(window), mVideo(window)
{
	const Vector2f screen(Renderer::getScreenWidth(), Renderer::getScreenHeight());
	setPosition(0, 0);
	setSize(screen);

	mVideo.setLinearSmooth();
	mVideo.setEffect(VideoVlcFlags::NONE);
	mVideo.setOrigin(0.5f, 0.5f);
	mVideo.setPosition(screen.x() / 2.0f, screen.y() / 2.0f);
	mVideo.setMaxSize(screen.x(), screen.y());
	mVideo.setOnVideoEnded([this]
	    {
		mWindow->postToUiThread([this, alive = std::weak_ptr<bool>(mAlive)]
		    {
			if (!alive.expired())
				delete this; });
		return false; });
	addChild(&mVideo);

	mVideo.setStartDelay(25);
	mVideo.setVideo(path);

	topWindow(true);
}

bool GuiVideoViewer::input(InputConfig* config, Input input)
{
	if (input.value != 0 && (config->isMappedTo(BUTTON_BACK, input) || config->isMappedTo(BUTTON_OK, input)))
	{
		delete this;
		return true;
	}

	return GuiComponent::input(config, input);
}
