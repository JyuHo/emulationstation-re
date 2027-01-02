#include "versus/VersusServer.h"

#include "es_rust_online_play.h"
#include "utils/RustText.h"
#include "versus/OnlinePlayHost.h"

using namespace Utils;

void VersusServer::forget(const std::string& key, std::string& error)
{
	es_versus_forget_player(OnlinePlayHost::get(), RustText::view(key), &error, RustText::append);
}

void VersusServer::replace(const std::string& key, const std::string& next, std::string& error)
{
	es_versus_replace_key(OnlinePlayHost::get(), RustText::view(key), RustText::view(next), &error, RustText::append);
}
