// Keyboard page of the services: localectl sets the system keymap, and the names come from the
// xkeyboard-config rules list when it is installed, or from the keymap list of localectl.
#include "es_rust.h"
#include "system/SystemServices.h"
#include "utils/WaylandUtil.h"
#include "system/SystemServicesInternal.h"

#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace SystemServices
{
	namespace Keyboard
	{
		namespace
		{
			// The list of xkeyboard-config, with the English names of the layouts and of the variants
			std::string xkbNames()
			{
				const char* root = getenv("XKB_CONFIG_ROOT");
				std::ifstream in(std::string(root != nullptr && *root ? root : "/usr/share/X11/xkb") + "/rules/evdev.lst");
				return { std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>() };
			}

			// Without that list, the codes are all there is
			std::string codes(const std::vector<std::string>& command)
			{
				std::string out;
				return run(command, &out) == 0 ? out : "";
			}

			std::string setting(const std::string& name)
			{
				std::string out;
				if (run({ "localectl", "status" }, &out) != 0)
					return "";

				return Detail::value(ES_SERVICE_KEYBOARD_SETTING, out, name);
			}
		}   // namespace

		bool isAvailable()
		{
			return hasCommand("localectl");
		}

		// The rules list carries the English names; without it the layout codes are still usable, so
		// the localectl list is the fallback rather than an error.
		std::vector<std::string> layouts()
		{
			auto result = Detail::list(ES_SERVICE_KEYBOARD_LAYOUTS, xkbNames());
			if (result.empty())
				result = Detail::list(ES_SERVICE_KEYBOARD_LAYOUT_CODES, codes({ "localectl", "list-x11-keymap-layouts" }));
			return result;
		}

		std::vector<std::string> variants(const std::string& layout)
		{
			if (layout.empty())
				return {};

			auto result = Detail::list(ES_SERVICE_KEYBOARD_VARIANTS, xkbNames(), layout);
			if (result.empty())
				result = Detail::list(ES_SERVICE_KEYBOARD_VARIANT_CODES, codes({ "localectl", "list-x11-keymap-variants", layout }));
			return result;
		}

		// Several layouts ("fr,us" with variants ",dvorak") keep the first one: the menu offers a single layout
		std::string currentLayout()
		{
			return setting("X11 Layout");
		}
		std::string currentVariant()
		{
			return setting("X11 Variant");
		}

		// localectl changes the system keymap (X11 and console) and needs polkit authorization. In
		// an X11 session setxkbmap applies it at once; under Wayland the compositor owns the keymap,
		// so the setting only takes effect at the next login.
		bool set(const std::string& layout, const std::string& variant, bool* appliedNow)
		{
			if (appliedNow != nullptr)
				*appliedNow = false;

			if (layout.empty())
				return false;

			// Needs polkit authorization, like timedatectl. Also converts it to the closest console keymap.
			if (run({ "localectl", "set-x11-keymap", layout, "", variant }) != 0)
				return false;

			// Under Wayland the compositor owns the keymap (setxkbmap would only reach Xwayland)
			const char* display = getenv("DISPLAY");
			if (display != nullptr && *display && !Wayland::isAvailable() && hasCommand("setxkbmap"))
			{
				if (run({ "setxkbmap", "-layout", layout, "-variant", variant }) == 0 && appliedNow != nullptr)
					*appliedNow = true;
			}
			return true;
		}
	}   // namespace Keyboard
}   // namespace SystemServices
