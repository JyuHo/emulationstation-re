# Control center and shortcuts

## Control center

While a game runs, hold **Hotkey** and press **Select** to open a translucent sidebar over it.
The game is paused while the sidebar is open, so menu inputs do not reach it, and resumes when
the sidebar closes.

* **VOLUME**: left/right changes the system volume, **A** mutes and restores it.
* **SAVE STATES**: lists the game's states with a game screenshot next to each one; **A** loads
  the selected state, **B** goes back. **CREATE NEW STATE** makes a new state, and **Y** asks for
  confirmation before deleting the selected state.
* **SHORTCUTS**: lists the controller shortcuts the emulator generators set up (save state,
  load state, screenshot, fast forward, ...), with the same button images as the controller
  configuration screen.
* **QUIT GAME**: stops the emulator and returns to ES.
* **RESUME**: closes the sidebar and gives the game the screen back.

The save-state page reads ES's save-state repository for the emulators that support it, and
melonDS's own slots (`<rom>.ml1` to `.ml8`) for melonDS. Loading a melonDS state sends F1-F8 to
the running game; for the other emulators, ES restarts the game on the selected state.

Creating a state works in two ways. melonDS is automatic: the panel sends Shift+F1-F8 and gets a
screenshot of the game as its thumbnail, captured before the shortcut with grim, spectacle,
ffmpeg, ImageMagick or scrot, whichever is available (on Windows ES captures the game itself).
**RetroArch/libretro, Dolphin, DuckStation,
PCSX2 and PPSSPP** use their own save shortcut: **CREATE NEW STATE** shows a prompt, lets the game
run, and waits for the player to press **Hotkey + Y**; the panel then refreshes the list. This is
the same chord as the shortcuts page (Hotkey + X loads, Hotkey + up/down changes the slot).
Existing melonDS states without a screenshot show an empty thumbnail; ES states use their own
screenshot.

The sidebar is drawn on ES's own transparent window above the game; on Linux it uses the system
mixer (`wpctl`, `pactl` or `amixer`) when one is available, and ES's ALSA mixer otherwise; on
Windows it changes the master volume of Windows.
**HideWindow** must be off (the default), because the sidebar needs the ES window and renderer
to stay alive. `ControlCenter=false` in `es_settings.cfg` disables it, and
`ControlCenterHotkey=select` changes the button held with Hotkey (for example
`ControlCenterHotkey=y`).

This version deliberately has no performance graphs, and only melonDS can create a state from
the sidebar: the other emulators have no portable save-state shortcut. Deleting works for both
melonDS and ES states. The shortcuts page reflects the standard chords written by the emulator
generators (Hotkey + Start quits, Hotkey + Y saves, Hotkey + X loads, Hotkey + L1 takes a
screenshot, ...); emulators without those shortcuts ignore them.

When the memory is known, the sidebar also shows the RAM used by the computer and the VRAM of the
graphics card. On Windows the RAM comes from the system itself (`GlobalMemoryStatusEx`) and the
VRAM from `nvidia-smi` when an NVIDIA driver provides it, as on Linux; an unknown value simply
hides its line.

## Pad to keyboard profiles

Some emulators only accept keyboard shortcuts for pause, save states, fast-forward or quit.
The per system and per game options of an emulator that declares the `padtokeyboard` feature
have **CREATE PADTOKEY PROFILE** and **EDIT PADTOKEY PROFILE**. A profile maps pad buttons,
including chords such as hotkey + start, to Linux key names; ES-RE injects them on a uinput
virtual keyboard on Linux, and sends them with `SendInput` on Windows, while the emulator runs.

Profiles are JSON `.keys` files: next to the game (`<game>.keys`), or for a whole system in
`~/.config/emulationstation/padtokey/<system>.keys`. The editor's **EMULATE MOUSE CURSOR** row
turns an analog stick into the mouse cursor; left, middle and right mouse buttons are available
from the target keyboard as `BTN_LEFT`, `BTN_MIDDLE` and `BTN_RIGHT`. Example for melonDS
(Ctrl + Q quits the Qt window) plus mouse support:

```json
{
  "actions_player1": [
    {
      "trigger": [ "hotkey", "start" ],
      "type": "key",
      "target": [ "KEY_LEFTCTRL", "KEY_Q" ]
    },
    { "trigger": "joystick2", "type": "mouse" },
    { "trigger": "r2", "type": "key", "target": "BTN_LEFT" },
    { "trigger": "l2", "type": "key", "target": "BTN_RIGHT" }
  ]
}
```

The right stick moves the cursor with a 20% dead zone and a quadratic acceleration curve. The
tool reads the pad without grabbing it, so the buttons still reach the emulator; it is meant for
shortcuts and simple pointer control, not for replacing the pad entirely. Full remapping would
need a virtual gamepad. On Linux, it needs write access to `/dev/uinput`, which most desktop
distributions grant to the logged-in user with a udev `uaccess` rule. If the profile does nothing,
check the ES log for `PadToKey: cannot open /dev/uinput`.
