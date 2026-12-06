#pragma once

#include "math/Transform4x4f.h"

#include <vector>

// Drawing helpers for ComponentList rows. They are free functions so the
// public component header stays small; render() passes the geometry and state.
void renderComponentListRowBackground(const Transform4x4f& trans, float selectorOffset, float width, float y, float rowHeight,
    float opacity, bool selected, bool hot);

void renderComponentListSeparators(const Transform4x4f& trans, const std::vector<float>& rowHeights, const std::vector<bool>& groups,
    float width, float sizeY, float cameraOffset, float opacity, unsigned int separatorColor, unsigned int groupSeparatorColor);
