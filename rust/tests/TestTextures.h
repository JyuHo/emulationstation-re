#pragma once

// Real pictures for the components that are written in Rust, without a graphics card. Each file has its size in its
// name and in its text. A picture is open twice: on one side the test does what C++ did, on the other one Rust does it,
// so that what the components ask for the size of their pictures is compared too.

#include "es_rust_textures.h"
#include "utils/RustText.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>

class TestTextures
{
public:
	TestTextures()
	{
		const char* folder = getenv("TMPDIR");
		home() = std::string(folder != nullptr ? folder : "/tmp") + "/es-textures-" + std::to_string(getpid());
		std::filesystem::create_directories(home());
		for (int i = 0; i < SIZES; ++i)
			for (const bool isDrawing : { false, true })
				write(path(i, isDrawing).substr(1), size(i, isDrawing ? 200 : 3000));
		write("/star_filled.svg", { 10, 10 });
		write("/star_unfilled.svg", { 20, 10 });
		write("/white.png", { 4, 4 });
		write("/frame.png", { 48, 48 });
		write("/button_filled.png", { 40, 40 });
		write("/busy_0.svg", { 32, 18 });
		write("/busy_1.svg", { 18, 30 });
		write("/busy_2.svg", { 24, 24 });
		write("/busy_3.svg", { 40, 22 });
	}
	TestTextures(const TestTextures&) = delete;
	TestTextures& operator=(const TestTextures&) = delete;
	~TestTextures()
	{
		es_textures_close(old);
		es_textures_close(now);
		std::filesystem::remove_all(home());
	}

	static constexpr int SIZES = 64;

	// They are read at once, and as the files of ES they stay in memory
	static EsTexture* open(const EsTextures* side, const std::string& path, bool isRepeated)
	{
		return es_texture_open(side, Utils::RustText::view(path), { isRepeated, true, true, false }, nullptr);
	}

	static std::string path(int number, bool isDrawing)
	{
		return ":/" + std::to_string(number) + (isDrawing ? ".svg" : ".png");
	}

	EsTextures* const old = open();
	EsTextures* const now = open();

private:
	static std::string& home()
	{
		static std::string path;
		return path;
	}

	// The drawings are smaller: Rust turns all their pixels upside down
	static EsPixels size(int number, int limit)
	{
		return { 1 + number * 7919 % limit, 1 + number * 6271 % limit };
	}

	static void write(const std::string& name, EsPixels size)
	{
		std::ofstream(home() + name) << size.width << ' ' << size.height;
	}

	static EsPixels read(const std::string& file)
	{
		EsPixels size = {};
		if (sscanf(file.c_str(), "%d %d", &size.width, &size.height) != 2)
			abort();
		return size;
	}

	static EsTextures* open()
	{
		static const EsTextureFunctions FUNCTIONS = {
			[](const EsNewTexture*, const uint8_t*) -> uint32_t
			{ return 1; },
			[](uint32_t, EsPixels, const uint8_t*) {},
			[](uint32_t) {},
			[](uint32_t) {},
			decode,
			free,
			draw,
			[]()
			{ return false; },
			[](EsText, int32_t, int32_t, void*, EsAppend) {},
			[](EsText, EsText)
			{ return false; },
			[]()
			{ return EsPixels{ 1280, 720 }; },
			[]()
			{ return true; },
			[]()
			{ return false; },
			[]()
			{ return static_cast<size_t>(1) << 40; },
			[](void*, EsAppend) {},
			[](void*, EsAppend) {},
			resourcePath,
			[](EsTextureLevel, EsText) {},
		};
		return es_textures_open(&FUNCTIONS);
	}

	// Nothing writes in the pixels, so they take no memory
	static void free(uint8_t* pixels) noexcept
	{
		::free(pixels);
	}

	// Smaller if it is larger than its limit
	static void decode(EsText file, int32_t, EsPictureLimit limit, EsReadPicture* out) noexcept
	{
		out->own = out->size = read(Utils::RustText::text(file));
		const float ratio = std::min(limit.width / static_cast<float>(out->own.width), limit.height / static_cast<float>(out->own.height));
		if (ratio > 0.0f && ratio < 1.0f)
			out->size = { std::max(1, static_cast<int32_t>(static_cast<float>(out->own.width) * ratio)), std::max(1, static_cast<int32_t>(static_cast<float>(out->own.height) * ratio)) };
		out->pixels = static_cast<uint8_t*>(calloc(static_cast<size_t>(out->size.width) * out->size.height, 4));
	}

	static bool draw(char* file, void* context, EsChooseDrawing choose) noexcept
	{
		const EsPixels size = read(file);
		EsPixels drawn = {};
		return choose(context, { static_cast<float>(size.width), static_cast<float>(size.height) }, &drawn) != nullptr;
	}

	static void resourcePath(EsText path, void* out, EsAppend append) noexcept
	{
		const std::string place = home() + Utils::RustText::text(path).substr(1);
		const EsText text = Utils::RustText::view(place);
		append(out, text.data, text.length);
	}
};

// The same picture on both sides
class TestTexture
{
public:
	TestTexture(const TestTextures& all, int number, bool isDrawing, bool isRepeated) :
	    old(TestTextures::open(all.old, TestTextures::path(number, isDrawing), isRepeated)), now(TestTextures::open(all.now, TestTextures::path(number, isDrawing), isRepeated)) {}
	TestTexture(const TestTexture&) = delete;
	TestTexture& operator=(const TestTexture&) = delete;
	~TestTexture()
	{
		es_texture_close(old);
		es_texture_close(now);
	}

	// Whether both were asked in the same sizes
	bool isSame() const
	{
		const EsPixels a = es_texture_size(old);
		const EsPixels b = es_texture_size(now);
		const EsArea c = es_texture_own_size(old);
		const EsArea d = es_texture_own_size(now);
		return a.width == b.width && a.height == b.height && c.width == d.width && c.height == d.height;
	}

	EsTexture* const old;
	EsTexture* const now;
};
