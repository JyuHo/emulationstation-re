// Media selection of the screensaver lives in rust/es-utils/src/screensaver/media.rs. The state
// keeps the cached lists and forgets them on request.
#include "SystemScreenSaver.h"

#include "es_rust_screensaver.h"

void SystemScreenSaver::resetCounts()
{
	es_saver_reset_counts(mState);
}
