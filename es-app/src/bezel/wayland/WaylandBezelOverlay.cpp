// SPDX-License-Identifier: MIT
// This file is part of EmulationStation-RE.
//
// Standalone Wayland overlay for a decoration PNG. It uses the wlr-layer-shell
// protocol (supported by KWin, wlroots and gamescope), draws one full-screen
// image and makes the surface ignore all input. ES starts it for the duration
// of a game and terminates it when the game exits.

#include "wlr-layer-shell-unstable-v1-client-protocol.h"

#include <png.h>
#include <wayland-client.h>

#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <fcntl.h>
#include <sys/mman.h>
#include <string>
#include <unistd.h>
#include <vector>

namespace
{
	struct Image
	{
		std::vector<unsigned char> pixels;
		int width = 0;
		int height = 0;
	};

	// The transparent game area of the PNG, from the Batocera .info file when present.
	struct Cutout
	{
		int width = 1920;
		int height = 1080;
		int left = 240;
		int top = 0;
		int right = 240;
		int bottom = 0;
	};

	struct State
	{
		wl_display* display = nullptr;
		wl_compositor* compositor = nullptr;
		wl_shm* shm = nullptr;
		zwlr_layer_shell_v1* layerShell = nullptr;
		wl_surface* surface = nullptr;
		zwlr_layer_surface_v1* layerSurface = nullptr;
		Image image;
		Cutout cutout;
	};

	bool loadPng(const char* path, Image& image)
	{
		png_image png{};
		png.version = PNG_IMAGE_VERSION;

		if (!png_image_begin_read_from_file(&png, path))
		{
			std::fprintf(stderr, "es-bezel-overlay: cannot read %s: %s\n", path, png.message);
			return false;
		}

		png.format = PNG_FORMAT_RGBA;
		image.pixels.resize(static_cast<std::size_t>(png.width) * static_cast<std::size_t>(png.height) * 4);
		image.width = static_cast<int>(png.width);
		image.height = static_cast<int>(png.height);

		if (!png_image_finish_read(&png, nullptr, image.pixels.data(), 0, nullptr))
		{
			std::fprintf(stderr, "es-bezel-overlay: cannot decode %s: %s\n", path, png.message);
			png_image_free(&png);
			return false;
		}

		png_image_free(&png);
		return image.width > 0 && image.height > 0;
	}

	int readInt(const std::string& text, const char* key, int fallback)
	{
		const std::string needle = std::string("\"") + key + "\"";
		const std::size_t keyPos = text.find(needle);
		if (keyPos == std::string::npos)
			return fallback;

		const std::size_t colon = text.find(':', keyPos + needle.size());
		if (colon == std::string::npos)
			return fallback;

		return static_cast<int>(std::strtol(text.c_str() + colon + 1, nullptr, 10));
	}

	Cutout readCutout(const char* imagePath)
	{
		Cutout cutout;
		std::filesystem::path infoPath(imagePath);
		infoPath.replace_extension(".info");

		std::ifstream info(infoPath);
		if (!info)
			return cutout;

		const std::string text((std::istreambuf_iterator<char>(info)), std::istreambuf_iterator<char>());
		cutout.width = readInt(text, "width", cutout.width);
		cutout.height = readInt(text, "height", cutout.height);
		cutout.left = readInt(text, "left", cutout.left);
		cutout.top = readInt(text, "top", cutout.top);
		cutout.right = readInt(text, "right", cutout.right);
		cutout.bottom = readInt(text, "bottom", cutout.bottom);
		return cutout;
	}

	std::uint32_t pixelAt(const Image& image, const Cutout& cutout, int x, int y, int width, int height)
	{
		const int gameWidth = cutout.width - cutout.left - cutout.right;
		const int gameHeight = cutout.height - cutout.top - cutout.bottom;
		if (gameWidth <= 0 || gameHeight <= 0)
			return 0;

		// Scale the image so the transparent cutout matches a game that fills the screen at the
		// cutout's aspect ratio. On 16:10, this crops the side art instead of stretching it.
		const bool fillHeight = static_cast<long long>(width) * gameHeight > static_cast<long long>(height) * gameWidth;
		const double scale = fillHeight ? static_cast<double>(height) / gameHeight
		                                : static_cast<double>(width) / gameWidth;
		const double offsetX = (width - gameWidth * scale) / 2.0 - cutout.left * scale;
		const double offsetY = (height - gameHeight * scale) / 2.0 - cutout.top * scale;

		const double imageX = (x - offsetX) / scale;
		const double imageY = (y - offsetY) / scale;
		if (imageX < 0 || imageY < 0 || imageX >= image.width || imageY >= image.height)
			return 0;

		const int sourceX = static_cast<int>(imageX);
		const int sourceY = static_cast<int>(imageY);
		const unsigned char* p = image.pixels.data() + (static_cast<std::size_t>(sourceY) * image.width + sourceX) * 4;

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

	void draw(State& state, int width, int height)
	{
		const int stride = width * 4;
		const std::size_t size = static_cast<std::size_t>(stride) * height;

		const int fd = memfd_create("es-bezel-overlay", MFD_CLOEXEC);
		if (fd < 0)
		{
			std::fprintf(stderr, "es-bezel-overlay: memfd_create: %s\n", std::strerror(errno));
			return;
		}

		if (ftruncate(fd, static_cast<off_t>(size)) != 0)
		{
			std::fprintf(stderr, "es-bezel-overlay: ftruncate: %s\n", std::strerror(errno));
			close(fd);
			return;
		}

		void* data = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
		if (data == MAP_FAILED)
		{
			std::fprintf(stderr, "es-bezel-overlay: mmap: %s\n", std::strerror(errno));
			close(fd);
			return;
		}

		auto* pixels = static_cast<std::uint32_t*>(data);
		for (int y = 0; y < height; ++y)
			for (int x = 0; x < width; ++x)
				pixels[static_cast<std::size_t>(y) * width + x] = pixelAt(state.image, state.cutout, x, y, width, height);

		wl_shm_pool* pool = wl_shm_create_pool(state.shm, fd, static_cast<int32_t>(size));
		wl_buffer* buffer = wl_shm_pool_create_buffer(pool, 0, width, height, stride, WL_SHM_FORMAT_ARGB8888);
		wl_shm_pool_destroy(pool);
		close(fd);

		wl_surface_attach(state.surface, buffer, 0, 0);
		if (wl_surface_get_version(state.surface) >= 4)
			wl_surface_damage_buffer(state.surface, 0, 0, width, height);
		else
			wl_surface_damage(state.surface, 0, 0, width, height);
		wl_surface_commit(state.surface);

		// The buffer and its mapping stay alive until the compositor releases the surface; the
		// process is short-lived and resizes are rare, so they are intentionally leaked here.
		(void)data;
	}

	void layerConfigure(void* data, zwlr_layer_surface_v1* layerSurface, uint32_t serial, uint32_t width, uint32_t height)
	{
		auto& state = *static_cast<State*>(data);
		if (width == 0 || height == 0)
			return;

		zwlr_layer_surface_v1_ack_configure(layerSurface, serial);
		draw(state, static_cast<int>(width), static_cast<int>(height));
	}

	void layerClosed(void* data, zwlr_layer_surface_v1*)
	{
		(void)data;
		std::exit(0);
	}

	const zwlr_layer_surface_v1_listener layerListener = {
		.configure = layerConfigure,
		.closed = layerClosed,
	};

	void registryGlobal(void* data, wl_registry* registry, uint32_t name, const char* interface, uint32_t version)
	{
		auto& state = *static_cast<State*>(data);

		if (std::strcmp(interface, wl_compositor_interface.name) == 0)
			state.compositor = static_cast<wl_compositor*>(wl_registry_bind(registry, name, &wl_compositor_interface, version < 4 ? version : 4));
		else if (std::strcmp(interface, wl_shm_interface.name) == 0)
			state.shm = static_cast<wl_shm*>(wl_registry_bind(registry, name, &wl_shm_interface, 1));
		else if (std::strcmp(interface, zwlr_layer_shell_v1_interface.name) == 0)
			state.layerShell = static_cast<zwlr_layer_shell_v1*>(
			    wl_registry_bind(registry, name, &zwlr_layer_shell_v1_interface, version < 4 ? version : 4));
	}

	void registryGlobalRemove(void*, wl_registry*, uint32_t)
	{
	}

	const wl_registry_listener registryListener = {
		.global = registryGlobal,
		.global_remove = registryGlobalRemove,
	};
}   // namespace

int main(int argc, char** argv)
{
	if (argc != 2)
	{
		std::fprintf(stderr, "usage: es-bezel-overlay IMAGE.png\n");
		return 2;
	}

	// Steam Game Mode exposes the compositor as GAMESCOPE_WAYLAND_DISPLAY. The helper is
	// single-threaded here, so setenv before connecting is safe.
	if (std::getenv("WAYLAND_DISPLAY") == nullptr)
	{
		if (const char* gamescope = std::getenv("GAMESCOPE_WAYLAND_DISPLAY"); gamescope != nullptr && *gamescope != '\0')
			setenv("WAYLAND_DISPLAY", gamescope, 1);
	}

	State state;
	if (!loadPng(argv[1], state.image))
		return 1;
	state.cutout = readCutout(argv[1]);

	state.display = wl_display_connect(nullptr);
	if (state.display == nullptr)
	{
		std::fprintf(stderr, "es-bezel-overlay: no Wayland display\n");
		return 1;
	}

	wl_registry* registry = wl_display_get_registry(state.display);
	wl_registry_add_listener(registry, &registryListener, &state);
	wl_display_roundtrip(state.display);

	if (state.compositor == nullptr || state.shm == nullptr || state.layerShell == nullptr)
	{
		std::fprintf(stderr, "es-bezel-overlay: wlr-layer-shell is not available\n");
		wl_display_disconnect(state.display);
		return 1;
	}

	state.surface = wl_compositor_create_surface(state.compositor);
	state.layerSurface = zwlr_layer_shell_v1_get_layer_surface(
	    state.layerShell, state.surface, nullptr, ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY, "es-bezel-overlay");

	zwlr_layer_surface_v1_set_anchor(state.layerSurface,
	    static_cast<std::uint32_t>(ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP) |
	        static_cast<std::uint32_t>(ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM) |
	        static_cast<std::uint32_t>(ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT) |
	        static_cast<std::uint32_t>(ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT));
	zwlr_layer_surface_v1_set_exclusive_zone(state.layerSurface, -1);
	zwlr_layer_surface_v1_set_keyboard_interactivity(
	    state.layerSurface, ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE);
	zwlr_layer_surface_v1_add_listener(state.layerSurface, &layerListener, &state);

	wl_region* inputRegion = wl_compositor_create_region(state.compositor);
	wl_surface_set_input_region(state.surface, inputRegion);
	wl_region_destroy(inputRegion);

	wl_surface_commit(state.surface);

	while (wl_display_dispatch(state.display) != -1)
	{
	}

	wl_display_disconnect(state.display);
	return 0;
}
