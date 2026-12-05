#pragma once

#include "renderers/Renderer.h"

// Layout constants shared by the MenuComponent implementation files. The
// title height depends on the component members, so it is a macro used inside
// MenuComponent member functions only.
#define BUTTON_GRID_VERT_PADDING (Renderer::getScreenHeight() * 0.0296296)
#define BUTTON_GRID_HORIZ_PADDING (Renderer::getScreenWidth() * 0.0052083333)

#define TITLE_HEIGHT (mTitle->getFont()->getLetterHeight() + (mSubtitle ? TITLE_WITHSUB_VERT_PADDING : TITLE_VERT_PADDING) + (mSubtitle ? mSubtitle->getSize().y() + SUBTITLE_VERT_PADDING : 0))
