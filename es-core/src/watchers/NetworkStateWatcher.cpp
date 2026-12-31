#include "NetworkStateWatcher.h"
#include "components/IExternalActivity.h"
#include "es_rust_core_socle.h"
#include "utils/Platform.h"
#include "utils/RustText.h"

NetworkStateWatcher::NetworkStateWatcher()
{
	mIsPlaneModeSupported = IExternalActivity::Instance != nullptr && IExternalActivity::Instance->isReadPlaneModeSupported();
	mState = es_core_network_watcher_new(mIsPlaneModeSupported);
}

bool NetworkStateWatcher::check()
{
	std::string ipAddress = Utils::Platform::queryIPAddress();
	bool planemodeEnabled = mIsPlaneModeSupported && IExternalActivity::Instance != nullptr && IExternalActivity::Instance->isPlaneMode();
	EsCoreNetworkState state = {};
	bool changed = es_core_network_watcher_update(mState, Utils::RustText::view(ipAddress), planemodeEnabled, &state);
	mIsConnected = state.isConnected;
	mIsPlaneMode = state.isPlaneMode;
	return changed;
}
