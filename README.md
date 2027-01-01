# Frontroom Multichat

Native Qt dock for OBS Studio 33.0.3 x64 on Windows. Uses existing Firebot 5.67 Twitch accounts. No browser dock, new OAuth flow or background application.

## Install

1. Stop any stream or recording. Back up the OBS profile, scene collection, user.ini and global.ini, plus your Firebot profile and plugins.json. Close OBS.
2. Extract the release ZIP. Copy the frontroom-multichat folder (including bin and 64bit) into %ProgramData%\obs-studio\plugins. The DLL belongs at %ProgramData%\obs-studio\plugins\frontroom-multichat\bin\64bit\frontroom-multichat.dll. The build is unsigned.
3. Import Frontroom-Multichat.js into the active Firebot profile via its plugin manager and enable it. Connect Firebot to Twitch. Use one instance per PC.
4. For Instagram, enable the separate Frontroom Instagram Chat receiver with its local chat overlay enabled on port 8765. Keep its existing capture extension and permissions. That integration is a prerequisite for Instagram and is not bundled.
5. Start OBS normally. Select Docks > Frontroom Multichat and drag its title bar to dock it. OBS saves its position. If missing, inspect the OBS log for the DLL, check the x64 Visual C++ runtime and ensure OBS is outside safe mode.

## Use

Select Streamer or Bot, type a Twitch message and press Enter. Click a Twitch username to target a reply. Click the reply banner to cancel. Instagram is receive-only. Slash commands are disabled. Normal Firebot command handling stays with Firebot.

Scroll up to pause following, then choose Jump to live. Settings controls visible platforms, font size (0 uses the OBS font) and history (25–2000 messages, default 250). Settings are per Windows user. History is in memory. The adapter keeps 50 recent Twitch messages for reconnects. To hide bracketed Twitch roles such as [broadcaster], [subscriber] and [twitch-dj], clear **Settings ? Show badges**. The change applies immediately to existing and incoming messages and persists across restarts. Badges are visible by default. Supported Firebot emote parts include Twitch, BTTV, FFZ and 7TV. Images use a static frame. Missing or unsupported images stay readable as text.

## Connectivity and privacy

The two checkmarks confirm local feeds, not upstream Twitch or Instagram login. If chat is quiet check Firebot's connection and Instagram capture. The dock retries closed feeds every four seconds. Failed sends are never automatically retried.

Twitch uses the included Firebot adapter at 127.0.0.1 port 18765. Instagram uses the existing loopback /chat/events feed on 8765. No port forwarding is needed. Do not expose either service or the Firebot API. The adapter rejects browser origins and requires a custom header. Local applications can still send as your accounts. Use only on a trusted computer. Public emote images are requested directly from approved HTTPS CDN hosts. No chat log is written by the dock.

## Build and remove

Use an x64 Visual Studio 2022 developer shell, Windows SDK and Qt 6.11.1 MSVC x64. Set QTDIR to that Qt prefix and run build.cmd from a writable folder. The plugin resolves obs_frontend_add_dock_by_id from the host and targets the OBS 33.0.3 module ABI. Do not ship alternate Qt DLLs alongside OBS.

To remove, close OBS, remove the frontroom-multichat plugin directory and disable or remove only Frontroom Multichat in Firebot. Keep other integrations installed. Restore the backed-up configuration if needed.
