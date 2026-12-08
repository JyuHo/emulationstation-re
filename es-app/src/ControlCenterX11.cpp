// Window manager requests of the control center (EWMH, X11 windows only). KWin keeps a fullscreen
// game above every other window while the game is active, and refuses the activation SDL asks
// for, because the panel is opened from a pad event and not from a desktop input event. These
// requests are sent as a pager would send them: KWin honours those without focus-stealing checks.
// Without X11 (or for a Wayland game, which has no X11 window) they do nothing.
// ControlCenterInternal.h is not included: it brings ES's Window class, which clashes with Xlib's
// Window type. The definitions below match its declarations.
#include <SDL3/SDL.h>

#ifdef ES_HAVE_X11
#include <X11/Xatom.h>
#include <X11/Xlib.h>

#include <cstring>
#endif

namespace ControlCenterDetail
{
#ifdef ES_HAVE_X11
	namespace
	{
		// One display connection for one request: the panel sends a handful of them.
		class X11Connection
		{
		  public:
			X11Connection()
			    : mDisplay(XOpenDisplay(nullptr)) {}
			~X11Connection()
			{
				if (mDisplay != nullptr)
					XCloseDisplay(mDisplay);
			}

			X11Connection(const X11Connection&) = delete;
			X11Connection& operator=(const X11Connection&) = delete;

			Display* display() const
			{
				return mDisplay;
			}

			// A message to the window manager about window, as EWMH defines them.
			void sendToWindowManager(unsigned long window, const char* type, long l0, long l1, long l2)
			{
				XEvent event;
				std::memset(&event, 0, sizeof(event));
				event.xclient.type = ClientMessage;
				event.xclient.window = window;
				event.xclient.message_type = XInternAtom(mDisplay, type, False);
				event.xclient.format = 32;
				event.xclient.data.l[0] = l0;
				event.xclient.data.l[1] = l1;
				event.xclient.data.l[2] = l2;
				XSendEvent(mDisplay, DefaultRootWindow(mDisplay), False, SubstructureRedirectMask | SubstructureNotifyMask, &event);
				XFlush(mDisplay);
			}

		  private:
			Display* mDisplay;
		};

		constexpr long SourcePager = 2;   // _NET_ACTIVE_WINDOW source indication of a pager
		constexpr long StateRemove = 0;   // _NET_WM_STATE actions
		constexpr long StateAdd = 1;
	}   // namespace

	unsigned long x11Window(SDL_Window* window)
	{
		if (window == nullptr)
			return 0;

		const Sint64 number = SDL_GetNumberProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
		return static_cast<unsigned long>(number);
	}

	unsigned long x11ActiveWindow()
	{
		X11Connection x11;
		if (x11.display() == nullptr)
			return 0;

		Atom type = None;
		int format = 0;
		unsigned long count = 0;
		unsigned long remaining = 0;
		unsigned char* data = nullptr;
		unsigned long window = 0;
		const Atom property = XInternAtom(x11.display(), "_NET_ACTIVE_WINDOW", False);
		if (XGetWindowProperty(x11.display(), DefaultRootWindow(x11.display()), property, 0, 1, False, XA_WINDOW,
		        &type, &format, &count, &remaining, &data) == Success &&
		    data != nullptr && count == 1 && format == 32)
			window = static_cast<unsigned long>(*reinterpret_cast<Window*>(data));

		if (data != nullptr)
			XFree(data);

		return window;
	}

	void x11Activate(unsigned long window)
	{
		if (window == 0)
			return;

		X11Connection x11;
		if (x11.display() != nullptr)
			x11.sendToWindowManager(window, "_NET_ACTIVE_WINDOW", SourcePager, CurrentTime, 0);
	}

	void x11SetKeepAbove(unsigned long window, bool above)
	{
		if (window == 0)
			return;

		X11Connection x11;
		if (x11.display() == nullptr)
			return;

		const Atom state = XInternAtom(x11.display(), "_NET_WM_STATE_ABOVE", False);
		x11.sendToWindowManager(window, "_NET_WM_STATE", above ? StateAdd : StateRemove, static_cast<long>(state), 0);
	}
#else
	unsigned long x11Window(SDL_Window* /*window*/)
	{
		return 0;
	}
	unsigned long x11ActiveWindow()
	{
		return 0;
	}
	void x11Activate(unsigned long /*window*/) {}
	void x11SetKeepAbove(unsigned long /*window*/, bool /*above*/) {}
#endif
}   // namespace ControlCenterDetail
