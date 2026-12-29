#include "online/OnlineAvatar.h"

#include "es_rust_online_pages.h"
#include "guis/SettingsRow.h"
#include "utils/RustText.h"

using Utils::RustText::append;
using Utils::RustText::text;
using Utils::RustText::view;

std::string OnlineAvatar::name(size_t avatar)
{
	return text(es_online_avatar_name(avatar));
}

size_t OnlineAvatar::find(const std::string& name)
{
	return es_online_avatar_find(view(name));
}

std::string OnlineAvatar::file(const std::string& name)
{
	std::string result;
	es_online_avatar_file(view(name), &result, append);
	return result;
}

std::vector<std::string> OnlineAvatar::labels()
{
	std::vector<std::string> labels;
	es_online_avatar_labels(&labels, [](void* out, EsRowLabel label)
	    { static_cast<std::vector<std::string>*>(out)->push_back(settingsRowText(label)); });
	return labels;
}
