#include "versus/VersusPlayers.h"

#include "HttpReq.h"
#include "LocaleES.h"
#include "ThemeData.h"
#include "components/TextComponent.h"
#include "utils/RustText.h"
#include "utils/StringUtil.h"
#include "versus/VersusServer.h"

namespace
{
	std::string waitingText(int count)
	{
		return Utils::String::format(_("WAITING: %i").c_str(), count);
	}
}   // namespace

VersusPlayers::VersusPlayers() = default;
VersusPlayers::~VersusPlayers() = default;

std::shared_ptr<TextComponent> VersusPlayers::add(Window* window, const std::shared_ptr<const Versus>& versus)
{
	const auto& theme = ThemeData::getMenuTheme()->Text;
	auto text = std::make_shared<TextComponent>(window, "", theme.font, theme.color, ALIGN_RIGHT);
	text->setSize(theme.font->sizeText(waitingText(99)));   // the row keeps its place for the answer
	mRows.push_back({ versus, text });
	return text;
}

void VersusPlayers::update(int deltaTime)
{
	mWait -= deltaTime;
	if (mRequest == nullptr && mWait <= 0 && !mRows.empty())
		mRequest = VersusServer::askPlayers();
	else if (mRequest != nullptr && mRequest->status() != HttpReq::REQ_IN_PROGRESS)
		show();
}

void VersusPlayers::show()
{
	constexpr int pause = 15000;

	const std::string answer = mRequest->status() == HttpReq::REQ_SUCCESS ? mRequest->getContent() : "";
	for (const auto& [versus, text] : mRows)
	{
		const int count = es_versus_waiting(Utils::RustText::view(answer), versus->get());
		text->setText(count > 0 ? waitingText(count) : "");
	}
	mRequest.reset();
	mWait = pause;
}
