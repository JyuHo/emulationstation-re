#include "math/Transform4x4f.h"

#include "es_rust.h"

// The 16 numbers, for es-utils/src/geometry.rs
static_assert(sizeof(Transform4x4f) == 16 * sizeof(float) && sizeof(Vector3f) == 3 * sizeof(float));

static float* numbers(Transform4x4f& transform)
{
	return &transform.r0().x();
}

static const float* numbers(const Transform4x4f& transform)
{
	return &transform.r0().x();
}

const Transform4x4f Transform4x4f::operator*(const Transform4x4f& _other) const
{
	Transform4x4f result;
	es_transform_after(numbers(*this), numbers(_other), numbers(result));
	return result;
}

const Vector3f Transform4x4f::operator*(const Vector3f& _other) const
{
	Vector3f result;
	es_transform_apply(numbers(*this), &_other.x(), &result.x());
	return result;
}

Transform4x4f& Transform4x4f::orthoProjection(float _left, float _right, float _bottom, float _top, float _near, float _far)
{
	const float limits[6] = { _left, _right, _bottom, _top, _near, _far };
	es_transform_project(numbers(*this), limits);
	return *this;
}

Transform4x4f& Transform4x4f::invert(const Transform4x4f& _other)
{
	const Transform4x4f other = _other;   // it can be this one
	es_transform_inverse(numbers(other), numbers(*this));
	return *this;
}

Transform4x4f& Transform4x4f::scale(const Vector3f& _scale)
{
	es_transform_scale(numbers(*this), &_scale.x());
	return *this;
}

Transform4x4f& Transform4x4f::rotate(const float _angle, const Vector3f& _axis)
{
	es_transform_rotate(numbers(*this), _angle, &_axis.x());
	return *this;
}

Transform4x4f& Transform4x4f::rotateZ(const float _angle)
{
	es_transform_rotate_z(numbers(*this), _angle);
	return *this;
}

Transform4x4f& Transform4x4f::translate(const Vector3f& _translation)
{
	es_transform_translate(numbers(*this), &_translation.x());
	return *this;
}

Transform4x4f& Transform4x4f::translate(const float x, const float y)
{
	const float by[3] = { x, y, 0.0f };
	es_transform_translate(numbers(*this), by);
	return *this;
}

Transform4x4f& Transform4x4f::round()
{
	es_transform_round(numbers(*this));
	return *this;
}
