// The bridge between the Windows layout migration and the rules of Rust (windows_layout.rs).
#include "windows/WindowsLayoutHost.h"

#include "Settings.h"
#include "utils/FileSystemUtil.h"
#include "utils/RustText.h"

namespace
{
	void appendText(const std::string& text, void* out, EsAppend append) noexcept
	{
		append(out, reinterpret_cast<const uint8_t*>(text.data()), text.size());
	}

	void addFixedMove(void* out, EsText shown, EsText source, EsText destination) noexcept
	{
		static_cast<std::vector<WindowsLayoutFixedMove>*>(out)->push_back(
		    { Utils::RustText::text(shown), Utils::RustText::text(source), Utils::RustText::text(destination) });
	}

	void addEmulatorMove(void* out, EsText shown, EsText destination) noexcept
	{
		static_cast<std::optional<WindowsLayoutEmulatorMove>*>(out)->emplace(
		    WindowsLayoutEmulatorMove{ Utils::RustText::text(shown), Utils::RustText::text(destination) });
	}

	void getSetting(void*, EsText setting, void* out, EsAppend append) noexcept
	{
		appendText(Settings::getInstance()->getString(Utils::RustText::text(setting)), out, append);
	}

	void resolveSetting(void*, EsText written, void* out, EsAppend append) noexcept
	{
		const std::string path = Utils::FileSystem::getGenericPath(Utils::FileSystem::resolveRelativePath(Utils::RustText::text(written), "", true));
		appendText(path, out, append);
	}

	void setSetting(void*, EsText setting, EsText value) noexcept
	{
		Settings::getInstance()->setString(Utils::RustText::text(setting), Utils::RustText::text(value));
	}

	void saveSettings(void*) noexcept
	{
		Settings::getInstance()->saveFile();
	}

	void addLog(void* out, EsText line) noexcept
	{
		static_cast<std::vector<std::string>*>(out)->push_back(Utils::RustText::text(line));
	}
}   // namespace

bool windowsLayoutIsPortable(const std::string& home, const std::string& data, const std::string& media)
{
	return es_windows_layout_is_portable(Utils::RustText::view(home), Utils::RustText::view(data), Utils::RustText::view(media));
}

std::vector<WindowsLayoutFixedMove> windowsLayoutFixedMoves(const std::string& home, const std::string& library, const std::string& media, const std::string& cores)
{
	std::vector<WindowsLayoutFixedMove> moves;
	es_windows_layout_fixed_moves(Utils::RustText::view(home), Utils::RustText::view(library), Utils::RustText::view(media), Utils::RustText::view(cores), &moves, addFixedMove);
	return moves;
}

std::optional<WindowsLayoutEmulatorMove> windowsLayoutEmulatorMove(const std::string& name, const std::string& standalone)
{
	std::optional<WindowsLayoutEmulatorMove> move;
	es_windows_layout_emulator_move(Utils::RustText::view(name), Utils::RustText::view(standalone), &move, addEmulatorMove);
	return move;
}

std::optional<std::string> windowsLayoutMoveLog(const std::string& home, const std::string& shown, const std::string& destination, const EsMoveCounts& counts)
{
	std::string line;
	const bool logged = es_windows_layout_move_log(Utils::RustText::view(home), Utils::RustText::view(shown), Utils::RustText::view(destination), counts.moved, counts.kept, counts.failed, &line,
	    Utils::RustText::append);
	return logged ? std::optional<std::string>(line) : std::nullopt;
}

std::vector<std::string> windowsLayoutForgetDefaults(const std::string& home)
{
	std::vector<std::string> logs;
	const EsWindowsLayoutDefaultsHost host = { nullptr, getSetting, resolveSetting, setSetting, saveSettings };
	es_windows_layout_forget_defaults(&host, Utils::RustText::view(home), &logs, addLog);
	return logs;
}
