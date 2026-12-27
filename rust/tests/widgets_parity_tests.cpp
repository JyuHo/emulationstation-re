// Compares the stars of Rust with the C++ code they replaced (reference/).
// Built with -DES_TESTS=ON, run with ctest.

#include "reference/OldWidgets.h"

#include "es_rust.h"

#include <cstdio>
#include <random>

namespace
{
	int failures = 0;
	std::mt19937 generator(20261225);   // always the same data, so a failure can be reproduced

	int below(int limit)
	{
		return static_cast<int>(generator() % static_cast<unsigned int>(limit));
	}

	float number(int limit)
	{
		return below(4) == 0 ? static_cast<float>(below(limit)) : static_cast<float>(below(limit * 7)) / 7.0f;
	}

	void check(bool same, const std::string& what)
	{
		if (!same && ++failures <= 10)
			printf("FAILED %s\n", what.c_str());
	}

	void corners(const OldWidgets::Vertex* old, const EsImageCorner* now, int count, const std::string& what)
	{
		for (int i = 0; i < count; ++i)
		{
			check(old[i].pos == Vector2f(now[i].place[0], now[i].place[1]), what + " place " + std::to_string(i));
			check(old[i].tex == Vector2f(now[i].texture[0], now[i].texture[1]), what + " texture " + std::to_string(i));
		}
	}

	Vector4f padding()
	{
		return below(3) == 0 ? Vector4f::Zero() : Vector4f(number(30), number(30), number(30), number(30));
	}

	void stars()
	{
		Vector2f old(below(3) == 0 ? 0.0f : number(600), below(3) == 0 ? 0.0f : number(200));
		Vector2f now = old;
		const Vector4f around = padding();
		OldWidgets::sizeRating(old, around);
		es_rating_size(&now.x(), &around.x());
		check(old == now, "size of the stars");

		const float value = below(3) == 0 ? static_cast<float>(below(6)) / 5.0f : static_cast<float>(below(1001)) / 1000.0f;
		const bool isRight = below(2) == 0;
		OldWidgets::Vertex vertices[8];
		EsImageCorner places[8];
		OldWidgets::buildRating(old, around, value, isRight, vertices);
		es_rating_corners(&now.x(), &around.x(), value, isRight, places);
		corners(vertices, places, 8, "stars");
		check(OldWidgets::nextRating(value) == es_rating_next(value), "next star");
	}
}   // namespace

int main()
{
	for (int i = 0; i < 200000; ++i)
	{
		stars();
	}

	if (failures == 0)
		printf("OK: the same as the C++ code\n");
	return failures == 0 ? 0 : 1;
}
