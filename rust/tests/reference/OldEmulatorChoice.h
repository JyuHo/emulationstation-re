#pragma once
// The C++ code that es-utils/src/emulator_choice.rs replaced: parts of SystemDataEmulator.cpp,
// SystemDataFeatureChecks.cpp and FileDataEmulator.cpp. The choices of the user are given instead of read in SystemConf.

#include <cstdint>
#include <string>
#include <vector>

namespace OldEmulatorChoice
{
	struct CoreData
	{
		std::string name;
		std::string customCommandLine;
		uint32_t features = 0;
		bool netplay = false;
		bool isDefault = false;
	};

	struct EmulatorData
	{
		std::string name;
		std::string customCommandLine;
		uint32_t features = 0;
		std::vector<CoreData> cores;
	};

	struct System
	{
		std::vector<EmulatorData> mEmulators;
		std::string chosenEmulator;
		std::string chosenCore;

		std::string getEmulator(bool resolveDefault)
		{
			std::string emulator = chosenEmulator;

			for (const auto& emul : mEmulators)
				if (emul.name == emulator)
					return emulator;

			if (resolveDefault)
				return getDefaultEmulator();

			return "";
		}

		std::string getCore(bool resolveDefault)
		{
			std::string core = chosenCore;

			if (!core.empty() && core != "auto")
			{
				auto emul = getEmulator(true);

				for (const auto& memul : mEmulators)
					if (memul.name == emul)
						for (const auto& mcore : memul.cores)
							if (mcore.name == core)
								return core;
			}

			if (!getEmulator(false).empty())
				return getDefaultCore(getEmulator(false));

			if (resolveDefault)
				return getDefaultCore(getEmulator(true));

			return "";
		}

		std::string getDefaultEmulator()
		{
			// Seeking default="true" attribute
			for (const auto& emul : mEmulators)
				for (const auto& core : emul.cores)
					if (core.isDefault)
						return emul.name;

			if (mEmulators.size() > 0)
				return mEmulators.begin()->name;

			return "";
		}

		std::string getDefaultCore(const std::string& emulatorName)
		{
			std::string emul = emulatorName;
			if (emul.empty() || emul == "auto")
				emul = getDefaultEmulator();

			if (emul.empty())
				return "";

			for (const auto& it : mEmulators)
			{
				if (it.name == emul)
				{
					for (const auto& core : it.cores)
						if (core.isDefault)
							return core.name;

					if (it.cores.size() > 0)
						return it.cores.begin()->name;
				}
			}

			return "";
		}

		std::string getLaunchCommand(const std::string& emulatorName, const std::string& coreName)
		{
			for (const auto& emulator : mEmulators)
			{
				if (emulator.name == emulatorName)
				{
					for (auto& core : emulator.cores)
						if (coreName == core.name && !core.customCommandLine.empty())
							return core.customCommandLine;

					if (!emulator.customCommandLine.empty())
						return emulator.customCommandLine;
				}
			}

			return "";
		}

		int isFeatureSupported(const std::string& emulatorName, const std::string& coreName, uint32_t feature)
		{
			for (const auto& emulator : mEmulators)
			{
				if (emulator.name == emulatorName)
				{
					for (auto& core : emulator.cores)
						if (coreName == core.name)
							if ((core.features & feature) == feature)
								return 1;

					return (emulator.features & feature) == feature ? 1 : 0;
				}
			}

			return -1;
		}

		bool isNetplaySupported()
		{
			for (const auto& emul : mEmulators)
				for (const auto& core : emul.cores)
					if (core.netplay)
						return true;

			return false;
		}

		bool isSupportedByACore(uint32_t feature)
		{
			for (const auto& emul : mEmulators)
				for (const auto& core : emul.cores)
					if ((core.features & feature) == feature)
						return true;

			return false;
		}

		std::string getCompatibleCoreNames(uint32_t feature)
		{
			std::string ret;

			for (const auto& emul : mEmulators)
			{
				if ((emul.features & feature) == feature)
					ret += ret.empty() ? emul.name : ", " + emul.name;
				else
				{
					for (const auto& core : emul.cores)
					{
						if ((core.features & feature) == feature)
						{
							std::string name = emul.name == core.name ? core.name : emul.name + "/" + core.name;
							ret += ret.empty() ? name : ", " + name;
						}
					}
				}
			}

			return ret;
		}
	};

	struct Game
	{
		System& system;
		std::string chosenEmulator;
		std::string chosenCore;

		std::string getEmulator()
		{
			std::string emulator = chosenEmulator;

			if (emulator == "auto")
				emulator = "";

			if (!emulator.empty())
			{
				// Check emulator exists
				bool exists = false;

				for (const auto& emul : system.mEmulators)
					if (emul.name == emulator)
					{
						exists = true;
						break;
					}

				if (!exists)
					emulator = "";
			}

			return emulator;
		}

		// emulator: getEmulator(), or the one of the system
		std::string getCore(const std::string& emulator)
		{
			std::string core = chosenCore;

			if (core == "auto")
				core = "";

			if (!core.empty())
			{
				// Check core exists
				if (emulator.empty())
					core = "";
				else
				{
					bool exists = false;

					for (const auto& emul : system.mEmulators)
					{
						if (emul.name == emulator)
						{
							for (const auto& cr : emul.cores)
							{
								if (cr.name == core)
								{
									exists = true;
									break;
								}
							}

							if (exists)
								break;
						}
					}

					if (!exists)
						core = "";
				}
			}

			return core;
		}

		bool isNetplaySupported(const std::string& emulName, const std::string& coreName)
		{
			for (const auto& emul : system.mEmulators)
				if (emulName == emul.name)
					for (const auto& core : emul.cores)
						if (coreName == core.name)
							return core.netplay;

			return false;
		}
	};
}   // namespace OldEmulatorChoice
