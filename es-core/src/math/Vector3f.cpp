#include "math/Vector3f.h"

#include "es_rust_core_helpers.h"

Vector3f& Vector3f::round()
{
	es_core_vector3_round(&mX, &mY, &mZ);
	return *this;
} // round

Vector3f& Vector3f::lerp(const Vector3f& _start, const Vector3f& _end, const float _fraction)
{
	es_core_vector3_lerp(_start.x(), _start.y(), _start.z(), _end.x(), _end.y(), _end.z(), _fraction, &mX, &mY, &mZ);
	return *this;
} // lerp
