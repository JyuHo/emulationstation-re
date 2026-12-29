#pragma once

// What QrCodeComponent did before it was written in Rust, for the parity test.

#include "WidgetRecorder.h"
#include "reference/qrcodegen.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <string>
#include <vector>

namespace OldQrCode
{
	constexpr int QUIET_ZONE = 4;

	struct Code
	{
		std::vector<bool> modules;
		int moduleCount = 0;
		float width = 0.0f;
		float height = 0.0f;
		bool visible = true;

		bool setText(const std::string& text)
		{
			modules.clear();
			moduleCount = 0;
			if (text.empty())
				return false;
			try
			{
				qrcodegen::QrCode qr = qrcodegen::QrCode::encodeText(text.c_str(), qrcodegen::QrCode::Ecc::MEDIUM);
				const int size = qr.getSize();
				modules.resize(static_cast<size_t>(size) * size);
				for (int y = 0; y < size; y++)
					for (int x = 0; x < size; x++)
						modules[static_cast<size_t>(y) * size + x] = qr.getModule(x, y);
				moduleCount = size;
				return true;
			}
			catch (const std::exception&)
			{
			}
			return false;
		}

		void draw(WidgetRecorder& recorder, float parentX, float parentY, float positionX, float positionY, float originX, float originY) const
		{
			if (!visible || moduleCount <= 0)
				return;
			const float baseX = parentX + positionX - originX * width;
			const float baseY = parentY + positionY - originY * height;
			recorder.drawings.push_back({ 'm', { baseX, baseY }, {} });

			const int total = moduleCount + QUIET_ZONE * 2;
			const float side = std::min(width, height);
			float cell = std::floor(side / static_cast<float>(total));
			if (cell < 1.0f)
				cell = side / static_cast<float>(total);
			const float codeSide = cell * total;
			const float x0 = std::round((width - codeSide) / 2.0f);
			const float y0 = std::round((height - codeSide) / 2.0f);

			recorder.drawings.push_back({ 'r', { x0, y0, codeSide, codeSide }, { 0xFFFFFFFFu } });
			for (int y = 0; y < moduleCount; y++)
			{
				int x = 0;
				while (x < moduleCount)
				{
					if (!modules[static_cast<size_t>(y) * moduleCount + x])
					{
						x++;
						continue;
					}
					const int start = x;
					while (x < moduleCount && modules[static_cast<size_t>(y) * moduleCount + x])
						x++;
					recorder.drawings.push_back({ 'r',
					    { x0 + (start + QUIET_ZONE) * cell, y0 + (y + QUIET_ZONE) * cell, (x - start) * cell, cell }, { 0x000000FFu } });
				}
			}
		}
	};
}   // namespace OldQrCode
