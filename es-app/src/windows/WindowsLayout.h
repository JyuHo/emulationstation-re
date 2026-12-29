#pragma once

// Moves the data of the former flat Windows layout (ROMs, bios, saves... next to emulationstation.exe) into the
// grouped portable layout (library, media, emulators), and updates the folders chosen in es_settings.cfg that
// pointed to the former defaults. Runs once at startup; doing it again changes nothing.
namespace WindowsLayout
{
	void migrate();
	void logMigration();   // after Log::init
}   // namespace WindowsLayout
