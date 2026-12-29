// SPDX-License-Identifier: MIT
// This file is part of EmulationStation-RE.

#include "LayeredWindow.h"

#include "ImageIO.h"
#include "Log.h"
#include "es_rust_overlay.h"
#include "utils/FileSystemUtil.h"

#include <memory>
#include <type_traits>
#include <vector>

namespace
{
	void deleteDc(HDC dc)
	{
		DeleteDC(dc);
	}

	void deleteBitmap(HBITMAP bitmap)
	{
		DeleteObject(bitmap);
	}

	using DcPtr = std::unique_ptr<std::remove_pointer_t<HDC>, void (*)(HDC)>;
	using BitmapPtr = std::unique_ptr<std::remove_pointer_t<HBITMAP>, void (*)(HBITMAP)>;

	BITMAPINFO bitmapInfo(int width, int height)
	{
		BITMAPINFO info = {};
		info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		info.bmiHeader.biWidth = width;
		info.bmiHeader.biHeight = -height;
		info.bmiHeader.biPlanes = 1;
		info.bmiHeader.biBitCount = 32;
		info.bmiHeader.biCompression = BI_RGB;
		return info;
	}
}   // namespace

struct BezelPicture::Impl
{
	DcPtr memory{ nullptr, deleteDc };
	BitmapPtr bitmap{ nullptr, deleteBitmap };
	HGDIOBJ previous = nullptr;

	~Impl()
	{
		if (memory.get() != nullptr && previous != nullptr && previous != HGDI_ERROR)
			SelectObject(memory.get(), previous);
	}
};

BezelPicture::BezelPicture(std::unique_ptr<Impl> impl)
    : mImpl(std::move(impl))
{
}

BezelPicture::~BezelPicture() = default;

HDC BezelPicture::device() const
{
	return mImpl->memory.get();
}

std::unique_ptr<BezelPicture> BezelPicture::create(const std::filesystem::path& image, int width, int height)
{
	std::vector<char> bytes = Utils::FileSystem::readAllBytes(image.string());
	size_t imageWidth = 0;
	size_t imageHeight = 0;
	unsigned char* rgba = bytes.empty() ? nullptr : ImageIO::loadFromMemoryRGBA32(reinterpret_cast<const unsigned char*>(bytes.data()), bytes.size(), imageWidth, imageHeight);
	std::unique_ptr<unsigned char[]> rgbaGuard(rgba);
	if (rgba == nullptr || imageWidth == 0 || imageHeight == 0)
	{
		LOG(LogWarning) << "BezelPicture: cannot read or decode " << image;
		return nullptr;
	}

	DcPtr memory(CreateCompatibleDC(nullptr), deleteDc);
	if (memory == nullptr)
	{
		LOG(LogWarning) << "BezelPicture: cannot create the decoration context: " << GetLastError();
		return nullptr;
	}
	BITMAPINFO info = bitmapInfo(width, height);
	void* pixels = nullptr;
	BitmapPtr bitmap(CreateDIBSection(memory.get(), &info, DIB_RGB_COLORS, &pixels, nullptr, 0), deleteBitmap);
	if (bitmap == nullptr || pixels == nullptr)
	{
		LOG(LogWarning) << "BezelPicture: cannot allocate the decoration bitmap: " << GetLastError();
		return nullptr;
	}
	es_overlay_pixels(rgbaGuard.get(), imageWidth, imageHeight, static_cast<uint8_t*>(pixels), width, height);
	HGDIOBJ previous = SelectObject(memory.get(), bitmap.get());
	if (previous == nullptr || previous == HGDI_ERROR)
	{
		LOG(LogWarning) << "BezelPicture: cannot select the decoration bitmap";
		return nullptr;
	}

	auto impl = std::make_unique<Impl>();
	impl->memory = std::move(memory);
	impl->bitmap = std::move(bitmap);
	impl->previous = previous;
	return std::unique_ptr<BezelPicture>(new BezelPicture(std::move(impl)));
}
