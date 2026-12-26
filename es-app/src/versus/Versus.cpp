#include "es_rust.h"
#include "versus/VersusMatch.h"

#include "utils/RustText.h"

#include <sstream>

using namespace Utils;

namespace
{
	std::optional<VersusCode> toCode(const std::vector<std::string>& parts)
	{
		if (parts.size() != 2)
			return std::nullopt;
		return VersusCode{ parts[0], parts[1] };
	}

	void setRoom(void* out, const EsVersusRoom* room) noexcept
	{
		*static_cast<std::optional<VersusRoom>*>(out) = VersusRoom{ RustText::text(room->host), RustText::text(room->game),
			RustText::text(room->address), RustText::text(room->session), room->port, room->prints };
	}
}   // namespace

Versus::Versus(EsVersus* versus)
    : Versus(versus, es_versus_info(versus))
{
}

Versus::Versus(EsVersus* versus, const EsVersusInfo& info)
    : id(RustText::text(info.id)), name(RustText::text(info.name)), genre(RustText::text(info.genre)), system(RustText::text(info.system)),
      core(RustText::text(info.core)), cartridge(RustText::text(info.cartridge)), isCoop(info.isCoop), isFlycast(info.isFlycast), mVersus(versus, es_versus_close)
{
}

std::shared_ptr<const Versus> Versus::read(std::string_view json, std::string& error)
{
	EsVersus* versus = es_versus_read(RustText::view(json), &error, RustText::append);
	return versus != nullptr ? std::make_shared<const Versus>(versus) : nullptr;
}

std::vector<std::string> Versus::games() const
{
	std::vector<std::string> games;
	es_versus_games(get(), &games, RustText::addItem);
	return games;
}

bool Versus::isCartridgeOf(const VersusRoom& room) const
{
	return es_versus_has_print(get(), room.prints.game);
}

std::optional<VersusCode> VersusCode::create()
{
	std::string text;
	es_versus_new_code(&text, RustText::append);
	return read(text);
}

std::optional<VersusCode> VersusCode::read(const std::string& typed)
{
	std::vector<std::string> parts;
	es_versus_read_code(RustText::view(typed), &parts, RustText::addItem);
	return toCode(parts);
}

std::optional<VersusRoom> VersusRoom::findNear(const VersusCode& code)
{
	std::optional<VersusRoom> room;
	es_versus_find_near(RustText::view(code.text), &room, setRoom);
	return room;
}

std::optional<VersusRoom> VersusRoom::findInLobby(const std::string& json, const VersusCode& code, bool& isReadable)
{
	std::optional<VersusRoom> room;
	isReadable = es_versus_find(RustText::view(json), RustText::view(code.text), &room, setRoom);
	return room;
}

std::string readVersusRelay(const std::string& answer)
{
	constexpr const char* letters = "abcdefghijklmnopqrstuvwxyz0123456789.-";
	std::string address, port;
	std::istringstream lines(answer);
	for (std::string line; std::getline(lines, line);)
	{
		if (line.starts_with("tunnel_addr="))
			address = line.substr(12);
		else if (line.starts_with("tunnel_port="))
			port = line.substr(12);
	}
	// it goes in a configuration file
	const bool isRight = !address.empty() && address.find_first_not_of(letters) == std::string::npos &&
	    !port.empty() && port.size() <= 5 && port.find_first_not_of("0123456789") == std::string::npos;
	return isRight ? address + "|" + port : "";
}

bool VersusMatch::openBridge()
{
	if (!room)
		return false;
	bridge.reset(es_versus_open_bridge(RustText::view(room->address), room->port, !room->session.empty(), RustText::view(password), &bridgePort),
	    es_versus_close_bridge);
	return bridge != nullptr;
}
