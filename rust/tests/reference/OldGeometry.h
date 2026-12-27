#pragma once
// The C++ code that es-utils/src/geometry.rs replaced: Transform4x4f, and parts of RendererClip.cpp and RendererScreen.cpp.

#include "math/Misc.h"
#include "math/Vector2f.h"
#include "math/Vector2i.h"
#include "math/Vector3f.h"
#include "math/Vector4f.h"

#include <cmath>
#include <map>
#include <stack>
#include <string>
#include <vector>

namespace OldGeometry
{
	// clang-format off
class Transform4x4f
{
public:

	Transform4x4f()                                                                                                                            { }
	Transform4x4f(const Vector4f& _r0, const Vector4f& _r1, const Vector4f& _r2, const Vector4f& _r3) : mR0(_r0), mR1(_r1), mR2(_r2), mR3(_r3) { }

	const Transform4x4f operator* (const Transform4x4f& _other) const;
	const Vector3f      operator* (const Vector3f& _other) const;
	Transform4x4f&      operator*=(const Transform4x4f& _other) { *this = *this * _other; return *this; }

	inline       Vector4f& r0()       { return mR0; }
	inline       Vector4f& r1()       { return mR1; }
	inline       Vector4f& r2()       { return mR2; }
	inline       Vector4f& r3()       { return mR3; }
	inline const Vector4f& r0() const { return mR0; }
	inline const Vector4f& r1() const { return mR1; }
	inline const Vector4f& r2() const { return mR2; }
	inline const Vector4f& r3() const { return mR3; }

	Transform4x4f& orthoProjection(float _left, float _right, float _bottom, float _top, float _near, float _far);
	Transform4x4f& invert         (const Transform4x4f& _other);
	Transform4x4f& scale          (const Vector3f& _scale);
	Transform4x4f& rotate         (const float _angle, const Vector3f& _axis);
	Transform4x4f& rotateZ        (const float _angle);
	Transform4x4f& translate      (const Vector3f& _translation);
	Transform4x4f& translate	  (const float x, const float y);
	Transform4x4f& round          ();

	inline       Vector3f& translation()       { return mR3.v3(); }
	inline const Vector3f& translation() const { return mR3.v3(); }

	static const Transform4x4f Identity() { return { { 1, 0, 0, 0 }, { 0, 1, 0, 0 }, { 0, 0, 1, 0 }, { 0, 0, 0, 1 } }; }

protected:

	Vector4f mR0;
	Vector4f mR1;
	Vector4f mR2;
	Vector4f mR3;

}; // Transform4x4f

inline const Transform4x4f Transform4x4f::operator*(const Transform4x4f& _other) const
{
	const float* tm = (float*)this;
	const float* om = (float*)&_other;

	return
	{
		{
			tm[ 0] * om[ 0] + tm[ 4] * om[ 1] + tm[ 8] * om[ 2],
			tm[ 1] * om[ 0] + tm[ 5] * om[ 1] + tm[ 9] * om[ 2],
			tm[ 2] * om[ 0] + tm[ 6] * om[ 1] + tm[10] * om[ 2],
			0
		},
		{
			tm[ 0] * om[ 4] + tm[ 4] * om[ 5] + tm[ 8] * om[ 6],
			tm[ 1] * om[ 4] + tm[ 5] * om[ 5] + tm[ 9] * om[ 6],
			tm[ 2] * om[ 4] + tm[ 6] * om[ 5] + tm[10] * om[ 6],
			0
		},
		{
			tm[ 0] * om[ 8] + tm[ 4] * om[ 9] + tm[ 8] * om[10],
			tm[ 1] * om[ 8] + tm[ 5] * om[ 9] + tm[ 9] * om[10],
			tm[ 2] * om[ 8] + tm[ 6] * om[ 9] + tm[10] * om[10],
			0
		},
		{
			tm[ 0] * om[12] + tm[ 4] * om[13] + tm[ 8] * om[14] + tm[12],
			tm[ 1] * om[12] + tm[ 5] * om[13] + tm[ 9] * om[14] + tm[13],
			tm[ 2] * om[12] + tm[ 6] * om[13] + tm[10] * om[14] + tm[14],
			1
		}
	};

} // operator*

inline const Vector3f Transform4x4f::operator*(const Vector3f& _other) const
{
	const float* tm = (float*)this;
	const float* ov = (float*)&_other;

	return
	{
		tm[ 0] * ov[0] + tm[ 4] * ov[1] + tm[ 8] * ov[2] + tm[12],
		tm[ 1] * ov[0] + tm[ 5] * ov[1] + tm[ 9] * ov[2] + tm[13],
		tm[ 2] * ov[0] + tm[ 6] * ov[1] + tm[10] * ov[2] + tm[14]
	};

} // operator*

inline Transform4x4f& Transform4x4f::orthoProjection(float _left, float _right, float _bottom, float _top, float _near, float _far)
{
	float*      tm       = (float*)this;
	const float o[6]     = {  2 / (_right - _left),
	                          2 / (_top   - _bottom),
	                         -2 / (_far   - _near),
	                         -(_right + _left)   / (_right - _left),
	                         -(_top   + _bottom) / (_top   - _bottom),
	                         -(_far   + _near)   / (_far   - _near) };
	const float temp[12] = { tm[ 0] * o[0],
	                         tm[ 1] * o[0],
	                         tm[ 2] * o[0],
	                         tm[ 4] * o[1],
	                         tm[ 5] * o[1],
	                         tm[ 6] * o[1],
	                         tm[ 8] * o[2],
	                         tm[ 9] * o[2],
	                         tm[10] * o[2],
	                         tm[ 0] * o[3] + tm[ 4] * o[4] + tm[ 8] * o[5] + tm[12],
	                         tm[ 1] * o[3] + tm[ 5] * o[4] + tm[ 9] * o[5] + tm[13],
	                         tm[ 2] * o[3] + tm[ 6] * o[4] + tm[10] * o[5] + tm[14] };

	tm[ 0] = temp[ 0];
	tm[ 1] = temp[ 1];
	tm[ 2] = temp[ 2];
	tm[ 4] = temp[ 3];
	tm[ 5] = temp[ 4];
	tm[ 6] = temp[ 5];
	tm[ 8] = temp[ 6];
	tm[ 9] = temp[ 7];
	tm[10] = temp[ 8];
	tm[12] = temp[ 9];
	tm[13] = temp[10];
	tm[14] = temp[11];

	return *this;

} // orthoProjection

inline Transform4x4f& Transform4x4f::invert(const Transform4x4f& _other)
{
	float*       tm = (float*)this;
	const float* om = (float*)&_other;

	// Optimized invert ( om[3, 7 and 11] is always 0, and om[15] is always 1 )
	tm[ 0] =  ((om[ 5] * om[10]) - (om[ 9] * om[ 6]));
	tm[ 1] = -((om[ 1] * om[10]) - (om[ 9] * om[ 2]));
	tm[ 2] =  ((om[ 1] * om[ 6]) - (om[ 5] * om[ 2]));
	tm[ 3] =  0;
	tm[ 4] = -((om[ 4] * om[10]) - (om[ 8] * om[ 6]));
	tm[ 5] =  ((om[ 0] * om[10]) - (om[ 8] * om[ 2]));
	tm[ 6] = -((om[ 0] * om[ 6]) - (om[ 4] * om[ 2]));
	tm[ 7] =  0;
	tm[ 8] =  ((om[ 4] * om[ 9]) - (om[ 8] * om[ 5]));
	tm[ 9] = -((om[ 0] * om[ 9]) - (om[ 8] * om[ 1]));
	tm[10] =  ((om[ 0] * om[ 5]) - (om[ 4] * om[ 1]));
	tm[11] =  0;
	tm[12] = -((om[ 4] * (om[ 9] * om[14] - om[10] * om[13])) - (om[ 8] * (om[ 5] * om[14] - om[ 6] * om[13])) + (om[12] * (om[ 5] * om[10] - om[ 6] * om[ 9])));
	tm[13] =  ((om[ 0] * (om[ 9] * om[14] - om[10] * om[13])) - (om[ 8] * (om[ 1] * om[14] - om[ 2] * om[13])) + (om[12] * (om[ 1] * om[10] - om[ 2] * om[ 9])));
	tm[14] = -((om[ 0] * (om[ 5] * om[14] - om[ 6] * om[13])) - (om[ 4] * (om[ 1] * om[14] - om[ 2] * om[13])) + (om[12] * (om[ 1] * om[ 6] - om[ 2] * om[ 5])));
	tm[15] =  1;

	float Determinant = om[ 0] * tm[ 0] +
	                    om[ 4] * tm[ 1] +
	                    om[ 8] * tm[ 2] +
	                    om[12] * tm[ 3];

	if(Determinant != 0)
		Determinant = 1 / Determinant;

	tm[ 0] *= Determinant;
	tm[ 1] *= Determinant;
	tm[ 2] *= Determinant;
	tm[ 4] *= Determinant;
	tm[ 5] *= Determinant;
	tm[ 6] *= Determinant;
	tm[ 8] *= Determinant;
	tm[ 9] *= Determinant;
	tm[10] *= Determinant;
	tm[12] *= Determinant;
	tm[13] *= Determinant;
	tm[14] *= Determinant;

	return *this;

} // invert

inline Transform4x4f& Transform4x4f::scale(const Vector3f& _scale)
{
	float*       tm = (float*)this;
	const float* sv = (float*)&_scale;

	tm[ 0] *= sv[0];
	tm[ 1] *= sv[0];
	tm[ 2] *= sv[0];
	tm[ 4] *= sv[1];
	tm[ 5] *= sv[1];
	tm[ 6] *= sv[1];
	tm[ 8] *= sv[2];
	tm[ 9] *= sv[2];
	tm[10] *= sv[2];

	return *this;

} // scale

inline Transform4x4f& Transform4x4f::rotate(const float _angle, const Vector3f& _axis)
{
	float*       tm      = (float*)this;
	const float* av      = (float*)&_axis;
	const float  s       = Math::sinf(-_angle);
	const float  c       = Math::cosf(-_angle);
	const float  t       = 1 - c;
	const float  x       = av[0];
	const float  y       = av[1];
	const float  z       = av[2];
	const float  tx      = t * x;
	const float  ty      = t * y;
	const float  tz      = t * z;
	const float  sx      = s * x;
	const float  sy      = s * y;
	const float  sz      = s * z;
	const float  r[9]    = { tx * x + c,
	                         tx * y - sz,
	                         tx * z + sy,
	                         ty * x + sz,
	                         ty * y + c,
	                         ty * z - sx,
	                         tz * x - sy,
	                         tz * y + sx,
	                         tz * z + c };
	const float  temp[9] = { tm[ 0] * r[0] + tm[ 4] * r[1] + tm[ 8] * r[2],
	                         tm[ 1] * r[0] + tm[ 5] * r[1] + tm[ 9] * r[2],
	                         tm[ 2] * r[0] + tm[ 6] * r[1] + tm[10] * r[2],
	                         tm[ 0] * r[3] + tm[ 4] * r[4] + tm[ 8] * r[5],
	                         tm[ 1] * r[3] + tm[ 5] * r[4] + tm[ 9] * r[5],
	                         tm[ 2] * r[3] + tm[ 6] * r[4] + tm[ 0] * r[5],
	                         tm[ 0] * r[6] + tm[ 4] * r[7] + tm[ 8] * r[8],
	                         tm[ 1] * r[6] + tm[ 5] * r[7] + tm[ 9] * r[8],
	                         tm[ 2] * r[6] + tm[ 6] * r[7] + tm[10] * r[8] };

	tm[ 0] = temp[0];
	tm[ 1] = temp[1];
	tm[ 2] = temp[2];
	tm[ 4] = temp[3];
	tm[ 5] = temp[4];
	tm[ 6] = temp[5];
	tm[ 8] = temp[6];
	tm[ 9] = temp[7];
	tm[10] = temp[8];

	return *this;

}; // rotate

inline Transform4x4f& Transform4x4f::rotateZ(const float _angle)
{
	float*      tm      = (float*)this;
	const float s       = Math::sinf(-_angle);
	const float c       = Math::cosf(-_angle);
	const float temp[6] = { tm[ 0] * c + tm[ 4] * -s,
	                        tm[ 1] * c + tm[ 5] * -s,
	                        tm[ 2] * c + tm[ 6] * -s,
	                        tm[ 0] * s + tm[ 4] *  c,
	                        tm[ 1] * s + tm[ 5] *  c,
	                        tm[ 2] * s + tm[ 6] *  c };

	tm[ 0] = temp[0];
	tm[ 1] = temp[1];
	tm[ 2] = temp[2];
	tm[ 4] = temp[3];
	tm[ 5] = temp[4];
	tm[ 6] = temp[5];

	return *this;

}; // rotateZ

inline Transform4x4f& Transform4x4f::translate(const Vector3f& _translation)
{
	float*       tm = (float*)this;
	const float* tv = (float*)&_translation;

	tm[12] += tm[ 0] * tv[0] + tm[ 4] * tv[1] + tm[ 8] * tv[2];
	tm[13] += tm[ 1] * tv[0] + tm[ 5] * tv[1] + tm[ 9] * tv[2];
	tm[14] += tm[ 2] * tv[0] + tm[ 6] * tv[1] + tm[10] * tv[2];

	return *this;

} // translate

inline Transform4x4f& Transform4x4f::translate(const float x, const float y)
{
	float*       tm = (float*)this;

	tm[12] += tm[0] * x + tm[4] * y;
	tm[13] += tm[1] * x + tm[5] * y;
	tm[14] += tm[2] * x + tm[6] * y;

	return *this;

} // translate

inline Transform4x4f& Transform4x4f::round()
{
	float* tm = (float*)this;

	tm[12] = (float)(int)(tm[12] + 0.5f);
	tm[13] = (float)(int)(tm[13] + 0.5f);
	tm[14] = (float)(int)(tm[14] + 0.5f);

	return *this;

} // round
	// clang-format on

	struct Rect
	{
		Rect(const int _x, const int _y, const int _w, const int _h) : x(_x), y(_y), w(_w), h(_h) {}

		int x;
		int y;
		int w;
		int h;
	};

	struct Vertex
	{
		Vector2f pos;
	};

	inline int windowWidth;
	inline int windowHeight;
	inline int screenWidth;
	inline int screenHeight;
	inline int screenOffsetX;
	inline int screenOffsetY;
	inline int screenRotate;
	inline Vector2i screenMargin;
	inline std::stack<Rect> clipStack;
	inline std::stack<Rect> nativeClipStack;

	inline Rect clip(int x, int y, int w, int h)
	{
		Rect box(x, y, w, h);

		if (box.w == 0)
			box.w = screenWidth - box.x;
		if (box.h == 0)
			box.h = screenHeight - box.y;

		switch (screenRotate)   // NOLINT
		{
		case 0:
		{
			box = Rect(screenOffsetX + box.x, screenOffsetY + box.y, box.w, box.h);
		}
		break;
		case 1:
		{
			box = Rect(windowWidth - screenOffsetY - box.y - box.h, screenOffsetX + box.x, box.h, box.w);
		}
		break;
		case 2:
		{
			box = Rect(windowWidth - screenOffsetX - box.x - box.w, windowHeight - screenOffsetY - box.y - box.h, box.w, box.h);
		}
		break;
		case 3:
		{
			box = Rect(screenOffsetY + box.y, windowHeight - screenOffsetX - box.x - box.w, box.h, box.w);
		}
		break;
		}

		// make sure the box fits within clipStack.top(), and clip further accordingly
		if (clipStack.size())
		{
			const Rect& top = clipStack.top();
			if (top.x > box.x)
			{
				box.w += (box.x - top.x);
				box.x = top.x;
			}
			if (top.y > box.y)
			{
				box.h += (box.y - top.y);
				box.y = top.y;
			}
			if ((top.x + top.w) < (box.x + box.w))
				box.w = (top.x + top.w) - box.x;
			if ((top.y + top.h) < (box.y + box.h))
				box.h = (top.y + top.h) - box.y;
		}

		if (box.w < 0)
			box.w = 0;
		if (box.h < 0)
			box.h = 0;

		return box;
	}

	inline bool valueInRange(int value, int min, int max)
	{
		return (value >= min) && (value <= max);
	}

	inline bool rectOverlap(Rect& A, Rect& B)
	{
		bool xOverlap = valueInRange(A.x, B.x, B.x + B.w) ||
		    valueInRange(B.x, A.x, A.x + A.w);

		bool yOverlap = valueInRange(A.y, B.y, B.y + B.h) ||
		    valueInRange(B.y, A.y, A.y + A.h);

		return xOverlap && yOverlap;
	}

	inline bool isVisibleOnScreen(float x, float y, float w, float h)
	{
		Rect screen = Rect(0, 0, screenWidth, screenHeight);

		if (w > 0 && x + w <= 0)
			return false;

		if (h > 0 && y + h <= 0)
			return false;

		if (x == screen.w || y == screen.h)
			return false;

		Rect box = Rect(x, y, w, h);

		if (!rectOverlap(box, screen))
			return false;

		if (nativeClipStack.empty())
			return true;

		return rectOverlap(nativeClipStack.top(), box);
	}

	inline Rect screenToviewport(const Rect& rect)
	{
		Rect rc = rect;

		float dx = (screenWidth - 2 * screenMargin.x()) / (float)screenWidth;
		float dy = (screenHeight - 2 * screenMargin.y()) / (float)screenHeight;

		rc.x = screenMargin.x() + rc.x * dx;
		rc.y = screenMargin.y() + rc.y * dy;
		rc.w = (float)rc.w * dx;
		rc.h = (float)rc.h * dy;

		return rc;
	}

	inline Rect getScreenRect(const Transform4x4f& transform, const Vector2f& size)
	{
		auto rc = Rect(
		    (int)Math::round(transform.translation().x()),
		    (int)Math::round(transform.translation().y()),
		    (int)Math::round(size.x() * transform.r0().x()),
		    (int)Math::round(size.y() * transform.r1().y()));

		return rc;
	}

	inline Vector2i physicalScreenToRotatedScreen(int x, int y)
	{
		int mx = x;
		int my = y;

		switch (screenRotate)
		{
		case 1:
			mx = screenHeight - mx;
			std::swap(mx, my);
			break;
		case 2:
			mx = screenWidth - mx;
			my = screenHeight - my;
			break;
		case 3:
			my = screenWidth - my;
			std::swap(mx, my);
			break;
		}

		return Vector2i(mx, my);
	}

	inline std::map<std::string, float> ratios = {   // NOLINT
		{ "4/3", 4.0f / 3.0f },
		{ "16/9", 16.0f / 9.0f },
		{ "16/10", 16.0f / 10.0f },
		{ "16/15", 16.0f / 15.0f },
		{ "21/9", 21.0f / 9.0f },
		{ "1/1", 1 / 1 },   // NOLINT
		{ "2/1", 2.0f / 1.0f },
		{ "3/2", 3.0f / 2.0f },
		{ "3/4", 3.0f / 4.0f },
		{ "4/1", 4.0f / 1.0f },
		{ "9/16", 9.0f / 16.0f },
		{ "5/4", 5.0f / 4.0f },
		{ "6/5", 6.0f / 5.0f },
		{ "7/9", 7.0f / 9.0f },
		{ "8/3", 8.0f / 3.0f },
		{ "8/7", 8.0f / 7.0f },
		{ "19/12", 19.0f / 12.0f },
		{ "19/14", 19.0f / 14.0f },
		{ "30/17", 30.0f / 17.0f },
		{ "32/9", 32.0f / 9.0f }
	};

	inline std::string getAspectRatio()
	{
		float nearDist = 9999999;
		std::string nearName = "";

		float prop = screenHeight == 0 ? 1.0f : (float)screenWidth / (float)screenHeight;

		for (auto ratio : ratios)   // NOLINT
		{
			float dist = std::abs(prop - ratio.second);
			if (dist < nearDist)
			{
				nearDist = dist;
				nearName = ratio.first;
			}
		}

		return nearName;
	}

	inline float fontScale(float chosen)
	{
		if (chosen > 0 && chosen < 4)
			return chosen;

		float sz = Math::min(screenWidth, screenHeight);
		if (sz < 320)
			return 1.5f;   // GPI 320x240

		if (sz >= 320 && sz < 720)   // ODROID 480x320;
			return 1.31f;

		return 1.0f;
	}

#define ROUNDING_PIECES 8.0f

	inline void addRoundCorner(float x, float y, double sa, double arc, float r, float pieces, std::vector<Vertex>& vertex)
	{
		// centre of the arc, for clockwise sense
		float cent_x = x + r * Math::cosf(sa + ES_PI / 2.0f);
		float cent_y = y + r * Math::sinf(sa + ES_PI / 2.0f);

		// build up piecemeal including end of the arc
		int n = ceil(pieces * arc / ES_PI * 2.0f);

		float step = arc / (float)n;

		Vertex vx;

		for (int i = 0; i <= n; i++)
		{
			float ang = (float)(sa + (double)step * i);

			// compute the next point
			float next_x = cent_x + r * Math::sinf(ang);
			float next_y = cent_y - r * Math::cosf(ang);

			vx.pos[0] = next_x;
			vx.pos[1] = next_y;
			vertex.push_back(vx);
		}
	}

	inline std::vector<Vertex> createRoundRect(float x, float y, float width, float height, float radius)
	{
		float pieces = Math::min(3.0f, Math::max(radius / 3.0f, ROUNDING_PIECES));

		std::vector<Vertex> vertex;
		addRoundCorner(x, y + radius, 3.0f * ES_PI / 2.0f, ES_PI / 2.0f, radius, pieces, vertex);
		addRoundCorner(x + width - radius, y, 0.0, ES_PI / 2.0f, radius, pieces, vertex);
		addRoundCorner(x + width, y + height - radius, ES_PI / 2.0f, ES_PI / 2.0f, radius, pieces, vertex);
		addRoundCorner(x + radius, y + height, ES_PI, ES_PI / 2.0f, radius, pieces, vertex);
		return vertex;
	}
}   // namespace OldGeometry
