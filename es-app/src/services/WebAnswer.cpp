#include "services/WebAnswer.h"

#include "resources/ResourceManager.h"
#include "utils/RustText.h"

using Utils::RustText::view;

WebAnswer::WebAnswer(EsWebAnswer* answer)
    : mAnswer(answer)
{
}

void WebAnswer::json(const std::string& content, uint16_t status)
{
	es_web_reply(mAnswer, status, view("application/json"), view(content));
}

void WebAnswer::html(uint16_t status, const std::string& content)
{
	es_web_reply(mAnswer, status, view("text/html"), view(content));
}

void WebAnswer::text(uint16_t status, const std::string& content)
{
	es_web_reply(mAnswer, status, view("text/plain"), view(content));
}

bool WebAnswer::file(const std::string& path)
{
	const auto file = ResourceManager::getInstance()->getFileData(path);
	if (file.ptr)
		es_web_reply_file(mAnswer, view(path), { file.ptr.get(), file.length });
	return file.ptr != nullptr;
}
