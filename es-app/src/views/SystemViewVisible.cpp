#include "views/SystemView.h"

#include "es_rust.h"

// Only the extras on screen update: the selected system, and both sides of a slide or a fade
void SystemView::updateVisibleExtras(int deltaTime)
{
	for (const int32_t system : visibleSystems())
		for (auto extra : mEntries[system].backgroundExtras)
			extra->update(deltaTime);
}
