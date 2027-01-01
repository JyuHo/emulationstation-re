#include "math/Misc.h"
#include "es_rust_math.h"

#include <math.h>

namespace Math
{
	// Small wrappers so translation units do not need <cmath> and so all easing
	// helpers share the same clamped semantics. The rules and the scrolling
	// helpers live in Rust (es-utils/src/math.rs).
	// added here to avoid including math.h whenever these are used
	float cosf(const float _num)
	{
		return ::cosf(_num);

	}   // Math::cos

	float sinf(const float _num)
	{
		return ::sinf(_num);

	}   // Math::sin

	float floorf(const float _num)
	{
		return ::floorf(_num);

	}   // Math::floor

	float ceilf(const float _num)
	{
		return ::ceilf(_num);

	}   // Math::ceil

	int min(const int _num1, const int _num2)
	{
		return (_num1 < _num2) ? _num1 : _num2;

	}   // Math::min

	int max(const int _num1, const int _num2)
	{
		return (_num1 > _num2) ? _num1 : _num2;

	}   // Math::max

	float min(const float _num1, const float _num2)
	{
		return (_num1 < _num2) ? _num1 : _num2;

	}   // Math::min

	float max(const float _num1, const float _num2)
	{
		return (_num1 > _num2) ? _num1 : _num2;

	}   // Math::max

	float clamp(const float _min, const float _max, const float _num)
	{
		return es_math_clamp(_min, _max, _num);

	}   // Math::clamp

	float round(const float _num)
	{
		return es_math_round(_num);

	}   // Math::round

	unsigned int rasterSize(const float _size)
	{
		// larger than any GL texture: rasterizing beyond it only wastes memory
		return es_math_raster_size(_size);

	}   // Math::rasterSize

	float lerp(const float _start, const float _end, const float _fraction)
	{
		return es_math_lerp(_start, _end, _fraction);

	}   // Math::lerp

	float smoothStep(const float _left, const float _right, const float _x)
	{
		return es_math_smooth_step(_left, _right, _x);

	}   // Math::smoothStep

	float smootherStep(const float _left, const float _right, const float _x)
	{
		return es_math_smoother_step(_left, _right, _x);

	}   // Math::smootherStep

	float easeOutCubic(const float _t)
	{
		return es_math_ease_out_cubic(_t);
	}   // Math::easeOutCubic

	float easeOutQuint(const float _t)
	{
		return es_math_ease_out_quint(_t);
	}   // Math::easeOutQuint

	float easeOutExpo(const float _t)
	{
		return es_math_ease_out_expo(_t);
	}   // Math::easeOutExpo

	namespace Scroll
	{
		float bounce(const float _delayTime, const float _scrollTime, const float _currentTime, const float _scrollLength)
		{
			return es_math_scroll_bounce(_delayTime, _scrollTime, _currentTime, _scrollLength);

		}   // Math::Scroll::bounce

		float loop(const float _delayTime, const float _scrollTime, const float _currentTime, const float _scrollLength)
		{
			return es_math_scroll_loop(_delayTime, _scrollTime, _currentTime, _scrollLength);

		}   // Math::Scroll::loop

	}   // namespace Scroll

}   // namespace Math
