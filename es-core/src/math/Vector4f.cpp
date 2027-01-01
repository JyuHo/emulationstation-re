#include "math/Vector4f.h"

#include "es_rust_core_helpers.h"
#include "math/Vector2f.h"

Vector4f& Vector4f::round()
{
	es_core_vector4_round(&mX, &mY, &mZ, &mW);
	return *this;
} // round

Vector4f& Vector4f::lerp(const Vector4f& _start, const Vector4f& _end, const float _fraction)
{
	es_core_vector4_lerp(_start.x(), _start.y(), _start.z(), _start.w(), _end.x(), _end.y(), _end.z(), _end.w(), _fraction, &mX, &mY, &mZ, &mW);
	return *this;
} // lerp

Vector4f& Vector4f::operator*=(const Vector2f& _other)
{
	es_core_vector4_scale_vector2(&mX, &mY, &mZ, &mW, _other.x(), _other.y());
	return *this;
}