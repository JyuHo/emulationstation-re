#include "math/Vector2f.h"

#include "es_rust_core_helpers.h"
#include "utils/RustText.h"

Vector2f& Vector2f::round()
{
	const float vector[2] = { mX, mY };
	float rounded[2];
	es_core_vector2_round(vector, rounded);
	mX = rounded[0];
	mY = rounded[1];
	return *this;
} // round

Vector2f& Vector2f::lerp(const Vector2f& _start, const Vector2f& _end, const float _fraction)
{
	const float start[2] = { _start.x(), _start.y() };
	const float end[2] = { _end.x(), _end.y() };
	float out[2];
	es_core_vector2_lerp(start, end, _fraction, out);
	mX = out[0];
	mY = out[1];
	return *this;
} // lerp

const Vector2f Vector2f::parseString(const std::string& _input)
{
	float out[2];
	es_core_vector2_parse(Utils::RustText::view(_input), out);
	return Vector2f(out[0], out[1]);
}

const std::string Vector2f::toString()
{
	const float vector[2] = { mX, mY };
	std::string text;
	es_core_vector2_to_string(vector, &text, Utils::RustText::append);
	return text;
}