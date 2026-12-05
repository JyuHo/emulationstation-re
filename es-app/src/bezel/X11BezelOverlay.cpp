// SPDX-License-Identifier: MIT
// This file is part of EmulationStation-RE.

#include "bezel/X11BezelOverlay.h"

#include "ImageIO.h"
#include "Log.h"
#include "utils/FileSystemUtil.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>

#ifdef ES_HAVE_X11
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/shape.h>
#include <unistd.h>
#endif

#ifdef ES_HAVE_X11
namespace
{
	Display* sErrorDisplay = nullptr;
	bool sX11Error = false;

	int x11ErrorHandler(Display* display, XErrorEvent* event)
	{
		sX11Error = true;
		if (display == sErrorDisplay)
			LOG(LogWarning) << "X11BezelOverlay: X error " << static_cast<int>(event->error_code)
			                << " (request " << static_cast<int>(event->request_code) << ")";
		return 0;
	}

	std::uint32_t pixelAt(const unsigned char* rgba, int x, int y, int outputWidth, int outputHeight,
	    int sourceWidth, int sourceHeight, int pitch)
	{
		const int sourceY = sourceHeight - 1 - y * sourceHeight / outputHeight;
		const int sourceX = x * sourceWidth / outputWidth;
		const unsigned char* p = rgba + static_cast<std::size_t>(sourceY) * pitch + static_cast<std::size_t>(sourceX) * 4;

		const unsigned alpha = p[3];
		const unsigned red = p[0] * alpha / 255;
		const unsigned green = p[1] * alpha / 255;
		const unsigned blue = p[2] * alpha / 255;

#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
		return (red << 24u) | (green << 16u) | (blue << 8u) | alpha;
#else
		return (alpha << 24u) | (red << 16u) | (green << 8u) | blue;
#endif
	}
}   // namespace
#endif

struct X11BezelOverlay::Impl
{
#ifdef ES_HAVE_X11
	Display* display = nullptr;
	Window window = 0;
	bool visible = false;
#endif
};

#ifdef ES_HAVE_X11
std::unique_ptr<X11BezelOverlay> X11BezelOverlay::create(const std::filesystem::path& image)
{
	if (::getenv("DISPLAY") == nullptr)
		return nullptr;

	std::vector<char> bytes = Utils::FileSystem::readAllBytes(image.string());
	if (bytes.empty())
	{
		LOG(LogWarning) << "X11BezelOverlay: cannot read " << image;
		return nullptr;
	}

	std::size_t imageWidth = 0;
	std::size_t imageHeight = 0;
	unsigned char* rgba = ImageIO::loadFromMemoryRGBA32(
	    reinterpret_cast<const unsigned char*>(bytes.data()), bytes.size(), imageWidth, imageHeight);
	if (rgba == nullptr || imageWidth == 0 || imageHeight == 0)
	{
		LOG(LogWarning) << "X11BezelOverlay: cannot decode " << image;
		delete[] rgba;
		return nullptr;
	}
	std::unique_ptr<unsigned char[]> rgbaGuard(rgba);

	Display* display = XOpenDisplay(nullptr);
	if (display == nullptr)
	{
		LOG(LogWarning) << "X11BezelOverlay: no X11 display";
		return nullptr;
	}

	sErrorDisplay = display;
	sX11Error = false;
	XErrorHandler previousHandler = XSetErrorHandler(x11ErrorHandler);

	// Without a compositing manager the transparent centre is not blended and the bezel
	// would cover the game with an opaque window.
	const Atom compositor = XInternAtom(display, "_NET_WM_CM_S0", False);
	if (XGetSelectionOwner(display, compositor) == None)
	{
		LOG(LogWarning) << "X11BezelOverlay: no compositing manager";
		XSetErrorHandler(previousHandler);
		XCloseDisplay(display);
		return nullptr;
	}

	XVisualInfo visualInfo;
	if (!XMatchVisualInfo(display, DefaultScreen(display), 32, TrueColor, &visualInfo))
	{
		LOG(LogWarning) << "X11BezelOverlay: no 32-bit ARGB visual";
		XSetErrorHandler(previousHandler);
		XCloseDisplay(display);
		return nullptr;
	}

	int eventBase = 0;
	int errorBase = 0;
	if (!XShapeQueryExtension(display, &eventBase, &errorBase))
	{
		LOG(LogWarning) << "X11BezelOverlay: the X server has no shape extension";
		XSetErrorHandler(previousHandler);
		XCloseDisplay(display);
		return nullptr;
	}

	const int screen = DefaultScreen(display);
	const int width = DisplayWidth(display, screen);
	const int height = DisplayHeight(display, screen);
	const Window root = RootWindow(display, screen);

	XSetWindowAttributes attributes{};
	attributes.override_redirect = True;
	attributes.colormap = XCreateColormap(display, root, visualInfo.visual, AllocNone);
	attributes.background_pixel = 0;
	attributes.border_pixel = 0;

	Window window = XCreateWindow(display, root, 0, 0, width, height, 0, visualInfo.depth, InputOutput,
	    visualInfo.visual, CWOverrideRedirect | CWColormap | CWBackPixel | CWBorderPixel, &attributes);

	Atom type = XInternAtom(display, "_NET_WM_WINDOW_TYPE", False);
	Atom utility = XInternAtom(display, "_NET_WM_WINDOW_TYPE_UTILITY", False);
	XChangeProperty(display, window, type, XA_ATOM, 32, PropModeReplace,
	    reinterpret_cast<const unsigned char*>(&utility), 1);

	Atom state = XInternAtom(display, "_NET_WM_STATE", False);
	Atom above = XInternAtom(display, "_NET_WM_STATE_ABOVE", False);
	Atom skipTaskbar = XInternAtom(display, "_NET_WM_STATE_SKIP_TASKBAR", False);
	Atom skipPager = XInternAtom(display, "_NET_WM_STATE_SKIP_PAGER", False);
	Atom states[] = { above, skipTaskbar, skipPager };
	XChangeProperty(display, window, state, XA_ATOM, 32, PropModeReplace,
	    reinterpret_cast<const unsigned char*>(states), 3);

	// Every click goes to the game underneath; the overlay is not focusable.
	XShapeCombineRectangles(display, window, ShapeInput, 0, 0, nullptr, 0, ShapeSet, Unsorted);

	XImage* ximage = XCreateImage(display, visualInfo.visual, 32, ZPixmap, 0, nullptr, width, height, 32, 0);
	if (ximage == nullptr)
	{
		LOG(LogWarning) << "X11BezelOverlay: cannot create the X image";
		XDestroyWindow(display, window);
		XSetErrorHandler(previousHandler);
		XCloseDisplay(display);
		return nullptr;
	}

	ximage->data = static_cast<char*>(std::calloc(static_cast<std::size_t>(ximage->bytes_per_line), height));
	if (ximage->data == nullptr)
	{
		LOG(LogWarning) << "X11BezelOverlay: out of memory";
		XDestroyImage(ximage);
		XDestroyWindow(display, window);
		XSetErrorHandler(previousHandler);
		XCloseDisplay(display);
		return nullptr;
	}

	const int pitch = static_cast<int>(imageWidth * 4);
	auto* pixels = reinterpret_cast<std::uint32_t*>(ximage->data);
	const int stride = ximage->bytes_per_line / 4;
	for (int y = 0; y < height; ++y)
		for (int x = 0; x < width; ++x)
			pixels[static_cast<std::size_t>(y) * stride + x] = pixelAt(rgba, x, y, width, height,
			    static_cast<int>(imageWidth), static_cast<int>(imageHeight), pitch);

	GC gc = XCreateGC(display, window, 0, nullptr);
	XPutImage(display, window, gc, ximage, 0, 0, 0, 0, width, height);
	XFreeGC(display, gc);
	XDestroyImage(ximage);

	XMapRaised(display, window);
	XFlush(display);
	XSync(display, False);

	XSetErrorHandler(previousHandler);
	if (sX11Error)
	{
		XDestroyWindow(display, window);
		XCloseDisplay(display);
		return nullptr;
	}

	auto impl = std::make_unique<Impl>();
	impl->display = display;
	impl->window = window;
	impl->visible = true;

	LOG(LogInfo) << "X11BezelOverlay: " << image << " over " << width << "x" << height;
	return std::unique_ptr<X11BezelOverlay>(new X11BezelOverlay(std::move(impl)));
}
#else
std::unique_ptr<X11BezelOverlay> X11BezelOverlay::create(const std::filesystem::path& image)
{
	LOG(LogWarning) << "X11BezelOverlay: built without X11 support, not drawing " << image;
	return nullptr;
}
#endif

X11BezelOverlay::X11BezelOverlay(std::unique_ptr<Impl> impl)
    : mImpl(std::move(impl))
{
}

X11BezelOverlay::~X11BezelOverlay()
{
#ifdef ES_HAVE_X11
	if (mImpl != nullptr && mImpl->display != nullptr)
	{
		if (mImpl->window != 0)
			XDestroyWindow(mImpl->display, mImpl->window);
		XCloseDisplay(mImpl->display);
	}
#endif
}

void X11BezelOverlay::setVisible(bool visible)
{
#ifdef ES_HAVE_X11
	if (mImpl == nullptr || mImpl->display == nullptr || mImpl->visible == visible)
		return;

	mImpl->visible = visible;
	if (visible)
		XMapRaised(mImpl->display, mImpl->window);
	else
		XUnmapWindow(mImpl->display, mImpl->window);
	XFlush(mImpl->display);
#else
	(void)visible;
#endif
}
