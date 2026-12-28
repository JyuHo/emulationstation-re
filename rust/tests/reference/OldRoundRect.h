#pragma once
// The round corners of the C++ code that es-utils/src/geometry.rs replaced: a part of RendererClip.cpp.

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace OldRoundRect
{
	using Points = std::vector<std::pair<float, float>>;

	constexpr float ROUNDING_PIECES = 8.0f;
	constexpr double PI = 3.1415926535897932384626433832795;

	inline void addRoundCorner(float x, float y, double sa, double arc, float r, float pieces, Points& vertex)
	{
		// centre of the arc, for clockwise sense
		const float cent_x = x + r * std::cos(static_cast<float>(sa + PI / 2.0f));
		const float cent_y = y + r * std::sin(static_cast<float>(sa + PI / 2.0f));

		// build up piecemeal including end of the arc
		const int n = static_cast<int>(std::ceil(pieces * arc / PI * 2.0f));
		const float step = static_cast<float>(arc / static_cast<float>(n));

		for (int i = 0; i <= n; i++)
		{
			const float ang = static_cast<float>(sa + static_cast<double>(step) * i);
			vertex.emplace_back(cent_x + r * std::sin(ang), cent_y - r * std::cos(ang));
		}
	}

	inline Points points(float x, float y, float width, float height, float radius)
	{
		const float pieces = std::min(3.0f, std::max(radius / 3.0f, ROUNDING_PIECES));

		Points vertex;
		addRoundCorner(x, y + radius, 3.0f * PI / 2.0f, PI / 2.0f, radius, pieces, vertex);
		addRoundCorner(x + width - radius, y, 0.0, PI / 2.0f, radius, pieces, vertex);
		addRoundCorner(x + width, y + height - radius, PI / 2.0f, PI / 2.0f, radius, pieces, vertex);
		addRoundCorner(x + radius, y + height, PI, PI / 2.0f, radius, pieces, vertex);
		return vertex;
	}
}   // namespace OldRoundRect
