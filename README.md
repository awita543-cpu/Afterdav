# DAV MOD 6.1.7

6.1.6: a plain jump is no longer swallowed by the orb buffer when it survives without the orb, and the orb buffer probe and scan use a smaller reserve of work per frame.
6.1.5: the orb and cube assist of 6.1.4 without the extra lag. Clicks far from any orb skip the orb scan, the time reserve is shared inside a frame and capped lower, and the hazard index rebuilds from a cached list.

6.0.7: Shadow Mode is now a real layout and not a filter: no extra lag, black blocks and hazards over a white background and a visible wave trail.

6.0.6: Bismuth gives many more fps on phones: draw ratio up to 24x, a faster auto ratio, reused frames that rarely fall back to full frames and a lighter draw for the GPU driver.

6.0.5: Shadow Mode now shows the obstacles that stayed white and Bismuth gives many more fps on phones.

6.0.4: Shadow Mode forces every obstacle to be visible, keeps decorations hidden and no longer lags.

6.0.2: new Shadow Mode in simple mode, fps locker up to 99999, four new bismuth options, draw divide can pass 1000 fps on PC, bismuth fixes for phones, better remove duplicates, a clearer fps help and Spanish names fixed.

6.0.0: new Bismuth (beta) module with Draw Divide for every platform, a steady screen on phones while it divides, and the screen no longer stutters while the assist helps.

5.5.8: the screen moves at the exact same pace with and without the assist, and speed changes work without a hitch.

5.5.7: dynamic resolution and low resolution give real fps, lite mode optimizes geometry heavy levels, and clicks saved by the assist no longer cause a hitch or a screen jump.

5.5.6: dynamic resolution no longer zooms the screen on any device.

5.5.5: unlock fps on every platform, faster modules, better path assist and new Pulse click sounds.

5.5.4: configs keep background, ground and wave trail, extreme uses 380 ticks, glass fixes, new credit.

5.5.3: new configs button with five included configs and your own saved ones.

5.5.2: the orb buffer value is locked on built in stages. use a custom stage to change it.

5.5.1: new versions window with animations, smaller project and extra build optimizations. help timing is the same as 5.5.0.

5.5.0: more fps, new settings and a direct interface. input buffer, path assist and spam assist were not touched, so their timing, delays and help are exactly the same as 5.4.5.

- fps: 8 new boost modules in the fps tab, each one hides a real player effect: player circles, scale circle, bump effect, spawn effect, complete effect, dart streak, fade streak and spider run. they only work inside levels and are off by default.
- fps: the extra list now has 30 modules.
- new settings: auto lite start delay, auto lite recovery delay and slow frame threshold. the defaults (40 frames, 600 frames and 115%) are the same values 5.4.5 used.
- menu: the intro popup and the button look button open the AfterDav interface directly instead of the Geode settings window. all geode settings is still in the preferences list.
- stages: choosing a stage now also sets the orb buffer ticks (tight 2, quick 4, steady 8, flow 16, deep 24, wide 32, max 40, ultra 80). custom stages use their own ticks up to 120. raw leaves the orb buffer as it is. the value only changes when you switch stage, so you can still adjust it by hand afterwards.
- speed: the fps tab no longer builds a long text every refresh to know if it changed.
- code: all comments were removed from the source.

# DAV MOD 6.0.5

5.4.5: bug reports now go to DavStudio on discord. includes the 5.4.4 changes: input buffer engine from 4.6.2 with the 380 tick limit, and credits with only Dav and Ale.

5.4.2: when no wave tick is fully safe, the buffer presses on the best tick instead of the last one.

5.4.1: the deferred save log explains why a wave click was delivered.

5.4.0: wave taps made early wait for their safe tick up to the full buffer and keep the hold you made, so the buffer answers at high ticks.

5.3.9: while you spam in wave, a click or release waits at most about three quarters of the time between your own clicks.

5.3.8: the buffer helps in wave while you spam, presses and releases.

5.3.7: wave spam no longer holds clicks for long.

5.3.6: wave clicks and releases that arrive while another click is waiting are now predicted on their own, so the tick saver works in narrow wave spam.

# DAV MOD 6.0.5

5.3.5: wave spam clicks are no longer sent early, they are checked by the buffer like every other click.

# DAV MOD 6.0.5

5.3.4: the buffer now keeps fixing early clicks while you spam. Fast clicks are no longer passed raw, and spam assist clicks go through the same buffer.

# DAV MOD 6.0.5

5.1.5: Full saw hitbox, no long dead clicks in wave and quick taps are kept by the buffer.

5.1.4: Input Buffer checks every saw and spike of the level by itself and can delay a deadly wave click much longer.

5.1.3: Input Buffer in wave can hold a deadly early click longer, so it can clear saws and spikes.

5.1.2: Prediction uses the full icon hitbox against spikes and saws in every mode, and Path Assist returns to the 5.0.9 planner.

5.1.1: Path Assist plans full routes in ship, ufo, swing and wave with less lag, and Input Buffer in wave handles spike and saw sections.

5.1.0: Path Assist is more accurate in ship, ufo, swing and wave, holding from the start or a respawn no longer spams, and Input Buffer works better with spikes and saws.

5.0.9: red hitboxes (spikes, saws, round hazards) of every size are now helped in wave, ship, ufo and swing. Max stage no longer dies on early clicks in wave and ship, and big delay windows no longer stall the frame.

# DAV MOD 6.0.5

Frame extrapolation, dynamic resolution, particle budget and auto lite: fps modules for heavy levels on every platform. 4.3.1 adds a movable FPS and temperature HUD when mini mode is shrunk to 70% or less. 4.2.7 fixes crashes when picking a color and when opening Simple Mode, makes disable terminal/logs work, fixes the click sounds menu crash and the missing sound files, and fixes the color picker layout. 4.2.5 fixes language cycling (EN/ES only) in mini mode and versions page. 4.2.3 adds terminal disable option, 10 new FPS Turbo modules (shadows, post-processing, bloom, lens flare, motion blur, ambient occlusion, reflections, water, fog, clouds), 10 Simple Mode options, 14 new themes, improved culling, mini mode FPS/resolution/temp display, help button, removes Russian (font issues). 4.2.0 adds 40 new click sounds, spam CPS up to 200, 10 FPS Turbo modules, wave assist scaled 0–380 ticks, mobile optimizations, redesigned Versions page.

# DavMod

by DavStudio

a predictive input cheat that fixes your early clicks and makes them accurate.

built for **geometry dash 2.2** (gd 2.2091, geode 6.0.0) on windows, macos, android and ios. **f6** cycles stages anywhere. **f9** opens a custom in-game control panel with stage controls, a live log, copy log and a terminal shortcut. on mobile, a draggable **AF** button opens the same panel. both desktop keys are geode keybinds, so you can rebind them in mod settings or the keybinds popup.

## v5.0.0 path assist

new **path assist**. while you spam, the mod simulates the road ahead with the same ghost physics the buffers use and steers through curves and narrow corridors, instead of only holding a line. it plans with real collisions and never teleports you or goes through objects.

- turn it on with the **path assist** toggle at the end of the panel preferences list, or in mod settings, section **path assist** (off by default). it takes over with the same trigger as spam assist and hands control back when you stop spamming
- **assistance strength** (1 to 10): how far ahead it looks and how early it turns. higher keeps more distance from walls and costs more cpu
- **modes**: wave and ship on by default, ufo and swing optional. it does not run in platformer levels
- if a plan runs out of its time budget the current input is kept; if planning keeps failing it hands control back and spam assist works as usual

## what it does

geometry dash runs physics at a fixed **240 ticks per second**. after dav keeps a hidden ghost player and for every press or release it checks each delay tick from 1..n, without skipping values in large windows. if pressing now would kill you but a delayed version survives, the input is held back and delivered on the first surviving tick. the same check runs for releases so early clicks and early let-gos can both be corrected.

the prediction understands cube, ball, ufo, spider, swing, wave, robot and ship movement plus orbs, pads, gravity portals, size portals, speed portals and click between frames' mid tick clicks. it never changes the real level state since ghosts are simulated in a detached layer and every object they touch is restored afterwards.

## controls

after dav uses geode keybind settings. open **mod settings -> after dav** (or geode's **keybinds** popup) to change them.

| Setting | Default | Where |
| ------- | ------- | ----- |
| Cycle Stage | F6 | anywhere |
| Control Panel | F9 | everywhere |

the first launch shows a one time note with the current bindings and a shortcut to mod settings. a saved flag records that it was seen so it does not come back.

on mobile the panel key is replaced by the floating **AF** button. drag it anywhere to move it; tap it to open the panel. the position is remembered between sessions.

## control panel

press **f9** (or your bound panel key) to open the panel. while it is open the game pauses so you can change settings without dying. press **f9** again, click **CLOSE**, click the **X**, or click outside the panel to resume.

the panel shows:

- the current stage with previous/next arrows and numbered stage pills for direct selection
- a live log of recent predictions, saved inputs and stage changes
- **COPY** to copy the recent log to the clipboard
- **DIAGNOSTICS** (settings tab) to copy version, device, settings, enabled mods and the last log lines for a bug report
- **TERMINAL** to open or close the after dav log window (desktop only, when **enable terminal** is on)
- **CLOSE** to dismiss the panel

## v3.7.0

new **minimized mode**. press the **mini** button in the control panel header (or turn on **minimized panel** in the mod settings) and the panel shrinks into a small floating card that stays on screen, also during a level.

- every stage is one tap away: tight, quick, steady, flow, deep, wide, max, ultra, raw and your custom stages (c1 to c4)
- **orb** and **spam** toggles and the live timing readout of the current stage
- drag it from anywhere to move it across the whole screen. drag the corner grip, or pinch with two fingers, to make it bigger or smaller. position and size are remembered
- the gear opens a small settings page: style (classic, glass or potato), theme color, size, opacity, language and a shortcut to the full conf window
- the expand button opens the full control panel and closing it brings the minimized panel back. the x button turns minimized mode off
- it follows the same classic, glass and potato styles as the main panel and uses the theme colors, so it stays readable on any background

## v3.6.2

delay candidates are now generated consecutively from 1 to the selected limit, up to 380, instead of skipping values in large windows. the repeated-collision early-stop rule was removed, and the search budget was increased for larger windows; the search can still stop if its time budget is exhausted. the control panel and cards now have softer, more rounded corners.

## v3.5.5

performance pass, the glass backdrop no longer creates and frees five full render textures every time it refreshes, it reuses the same ones, and the floating button glass skips a refresh when the frame is already running slow. fewer stutters in menus with glass on, nothing changes inside levels

## v3.5.4

fixed the floating button showing up two, three or more times after entering or leaving menus, there is now always a single one per scene and the extra copies are removed

## v3.5.3

fixed the interface sounds sometimes not playing inside a level, in the pause menu or while screen recording, they now play on their own audio channel and recover by themselves if the audio engine drops them. the conf window and the click sounds window now open, switch pages and close with animations

## v3.5.2

the prefs button is now called **conf**, and the buffer status in the header no longer overlaps it

## v3.5.1

fixed safe mode, while it is on no percentage is saved to the level either, normal or practice, so a death at 3% no longer counts. the safe mode button is now bigger and highlighted in the log header

## v3.5.0

new preferences window: the **prefs** button in the header opens a page for the look (classic, glass or potato, glow, interface sounds, panel and text size), the colors, every keybind, the stage keys and the system toggles, so nothing needs the geode settings page anymore. new **safe mode** button in the log header, when it is on the levels you finish are not counted as completed, off by default. performance protection is now off by default. the click sounds, performance protection and safe mode moved to their own source files as the first step of splitting main.cpp

## v3.4.9

startup is now fault tolerant: each step of the mod load runs on its own, so one failing step is logged instead of closing the game. fixed the crash check failing on user names with special characters, it now skips itself if the folder path cannot be read. fixed the automatic jump after respawning or starting a level, the held click is cleared after the level resets.

## v3.4.8

saws and spikes that touch the player when the prediction starts are no longer ignored for the whole prediction, only while the player keeps touching them, so the assist stops choosing paths that hug a saw and crash.

## v3.4.7

the delay search now covers the whole window: instead of testing every delay from 1 upwards and running out of time after about 0.1 seconds, it samples the full range and refines to the first delay that survives, so 360 ticks really reaches 1.5 seconds. every value from 0 to 380 has its own time budget and search density, low values stay light and high values help a lot. performance protection no longer shrinks the budget of big windows.

## v3.4.6

the orb buffer and the delay window are now faithful to the number you set: the prediction horizon grows with the window (up to 428 ticks), so 360 ticks really looks about 1.5 seconds ahead instead of stopping early. a big window also keeps its time budget after a long frame. the 40 click sounds were replaced with thick, low pitched mouse and keyboard clicks.

## v3.4.5

**performance protection** can now be turned off and on: mod settings -> performance protection, on by default, or with the new **toggle performance protection** keybind. potato mode no longer forces it on, the setting is the only switch. includes the 3.4.2 fixes: the android and ios build error, the update popup repeating after updating, and the controls popup now follows the English / Spanish setting.

## v3.4.1

updater and support update. the update popup now shows the release changelog inside it and has a **skip** button for one version, and **check for updates** can be turned off in the mod settings. a **diagnostics** button in the settings tab copies everything needed for a bug report, and after a crash the main menu offers it automatically. new **potato mode** (off by default) for low end devices turns off glass and glow, lightens the panel and caps the prediction time budget, and **performance protection** lowers the search budget by itself when the game drops frames.

## v3.3.1

crash fix: a random crash during a level (memory error while the game cleared the player collision log) is hardened. the prediction keeps every object it touches alive until it restores it, and the ghost players no longer hold pointers to objects they do not own. this is the first update delivered by the automatic update popup.

## v3.3.0

after dav now updates itself. when a new release is published on github, a popup appears in the main menu: press **update** and the new version is downloaded, installed and the game restarts on its own. press **dismiss** to skip it until the next launch. the check is silent in the background and never blocks the game, even without internet.

## v3.2.0

the tick limit is now **380**. every value from 0 to 380 has its own help level: the prediction time budget, the number of delays tested and the patience before giving up all grow with each tick, so random values no longer stop helping and 380 searches the whole window with a much bigger time budget. the stage tab also shows a highlighted **advantage** readout in seconds (240 ticks = 1 second), for example 120 ticks is `advantage 0.50s`. you can now change the stage, a custom value, a mode delay or the orb buffer in the middle of a level and it applies right away, no restart needed.

## v3.1.9

stability: leaving and entering levels quickly, or running with many mods, no longer leaves stale buffer players or a stale panel behind.

## v3.1.8

the assist is stronger at every window size: the prediction time budget is bigger and starts growing from 60 ticks, so values up to 120 feel normal again and values near 360 give a lot of help.

## v3.1.7

fixed the prediction time limit that cut almost every search short: the time budget now scales with the tick window, so wave, ship and the other modes keep working with up to 360 ticks.

## v3.1.6

the panel is wider, has a **?** button that explains the current tab, an **EN / ES** language button and optional interface sounds (mod settings -> interface sounds). the first-run tutorial now covers modes and spam assist. prediction time per click is capped by frame time so high stages stay smooth.

## spam assist (v3.1.2)

hold your spam and the mod takes the click button over at a steady rate, then gives it back the moment you stop. it lives in the **spam** tab of the panel (**f9**) and in mod settings; **f7** turns it on or off.

- **trigger cps**: how fast you must spam before it takes over (quick start: after 2 clicks instead of 3).
- **go straight**: ship, wave, ufo and swing hold the height you started at. **wave path** can also spam up or down at **wave angle**.
- **match speed**: spam at your own rate, perfectly even, instead of the per-mode cps.
- one tile per mode with its own on / off and cps (2–200). ufo spam climbs by default (setting `ufo go straight` levels it).

## orb buffer (v2.31.0, reworked in v2.32.0)

the stage tab has a gold **orb buffer** row under wave. the switch turns it on or off, and the line sets how many ticks (0 to 380) before an orb your click can be held back so it lands on the orb. it works on every stage, is saved between sessions and is ignored by ship and wave. values over 120 ticks show the usual warning.

since v2.32.0 the buffer scans the whole window for the orbs you are about to reach, takes the first one that a click really fires and delivers the click on the tick of contact, so a click made earlier in the air is no longer lost or half-ignored.

## click sounds (v3.0.7, reworked in v3.1.0, expanded in v4.2.0)

the settings tab has a **sounds** button. it opens a glass panel with a `pc` and a `mobile` tab, 40 click sounds in each (mouse, keyboards, screen taps and virtual keys), a `release sound` switch and a volume bar from 0% to 200%. every sound has a press and a release part, both synced with the tick assist delay. tap a sound to hear it and pick it. all 80 sounds work on every device (windows, mac, android 32 / 64 and ios), whichever set you pick. above 100% the bar turns from yellow to red and the sound gets louder and more saturated. the same values are in mod settings (`click sound choice`, `click sound volume`). option 81 randomly picks from 15 trimmed click variations.

## ui customization

open **mod settings -> after dav -> ui customization** to change the panel appearance. changes apply live while the panel is open.

| Setting | Default | Range |
| ------- | ------- | ----- |
| Primary Color | `#E5232B` | any color |
| Secondary Color | `#FF8A80` | any color |
| Surface Color | `#170C0D` | any color |
| Text Color | `#F7E6E6` | any color |
| Panel Scale | `1.0` | `0.4` - `1.4` |
| Font Scale | `1.2` | `0.8` - `2.0` |
| Panel Position | `center` | `left` / `center` / `right` |
| Language | `en` | `en` / `es` / `ru` |

the panel uses bundled Sora fonts. if the font files are missing it falls back to geometry dash's `bigFont.fnt`.

## stages

press **f6** (or your bound cycle stage key) anywhere to cycle. the stage is remembered across sessions. outside a level the selected stage is written to the terminal log. the key also works while the panel or terminal is open.

| Stage | All modes | Wave |
| ----- | --------- | ---- |
| 1 | 2 ticks | 2 ticks |
| 2 | 4 ticks | 4 ticks |
| 3 | 8 ticks | 8 ticks |
| 4 | 16 ticks | 8 ticks |
| 5 | 24 ticks | 12 ticks |
| 6 | 32 ticks | 16 ticks |
| 7 | 40 ticks | 20 ticks |
| 8 | off - 100% raw input | off |

at 60 fps one frame is 4 ticks so 4 ticks is `1.0f @ 60fps` and 16 ticks is `4.0f @ 60fps`.

## terminal

the **TERMINAL** button in the control panel opens the after dav log window. the **enable terminal** setting shows or hides that button; it defaults to on. the terminal is not available on mobile.

the game runs as a windows process under proton so it cannot start a linux program directly. after dav writes a live log to `/dev/shm/afterdav-<user>/terminal.log` (where `<user>` is your linux username) and drops a trigger file at `/dev/shm/afterdav-<user>/open-kitty`. `/dev/shm` is memory-backed, so the log and runtime files disappear on reboot; if `/dev/shm` is unavailable after dav falls back to `/tmp/afterdav-<user>`. a small systemd user service watches the trigger and toggles the real **kitty** window on the host while tailing that log.

on native windows the terminal button launches **powershell** directly with a small winforms log viewer (title `Afterdav`). the log is a transient `%TEMP%\afterdav-terminal-<pid>.log` opened with delete-on-close, so windows removes it when the game exits. the viewer stays on top and tails the log. the systemd/kitty path is only used under proton.

if the viewer does not appear, after dav writes the powershell error to the terminal log and the geode console. if the game is in exclusive fullscreen, switch to borderless or windowed so the viewer can be raised above it.

on native macos the terminal button opens **terminal.app** with a bash log viewer (title `Afterdav`) that tails `$TMPDIR/afterdav-<user>/terminal.log`. the runtime directory is per-user and temporary, and no service or extra dependency is needed.

the terminal captures **f6** and **f9** so key escape sequences are not echoed. f6 forwards a stage cycle request to the game and f9 closes the terminal window. on linux the kitty window maps f6 directly to a cycle helper, and on windows the log viewer handles f6 itself. if you rebind the settings the in-game keys change but the terminal's capture keys stay f6/f9. the same capture works in the native windows and macos terminals.

the service is included as `afterdav-terminal-watch.sh` + `afterdav-terminal.service`:

```sh
install -Dm755 afterdav-terminal-watch.sh ~/.local/bin/afterdav-terminal-watch.sh
mkdir -p ~/.config/systemd/user
cp afterdav-terminal.service ~/.config/systemd/user/
systemctl --user daemon-reload
systemctl --user enable --now afterdav-terminal.service
```

the service starts with your user session and reads the running compositor environment itself (hyprland, sway, niri, kde, gnome, or x11), so you do not need to import wayland variables manually. after updating, re-copy both the script and the unit, then run `systemctl --user daemon-reload`, `systemctl --user enable afterdav-terminal.service`, and `systemctl --user restart afterdav-terminal.service`. if the terminal button does nothing, check `/dev/shm/afterdav-<user>/watch.log`, `/dev/shm/afterdav-<user>/kitty.log`, and `journalctl --user -u afterdav-terminal.service`; `watch.log` records the detected wayland and display values.

requires `kitty` on linux/proton. native windows uses powershell and needs no service. on hyprland the service also applies a floating centered window rule and raises the window above the game. on other compositors the log window still opens but placement is left to the window manager.

## build

you need geode sdk 5.11.2, cmake 3.29+ and the 2.2081 bindings. on windows, use clang-cl (the visual studio clang toolset or llvm) and ninja for large translation units. if `build/` was previously configured with msvc, delete it first so cmake picks up clang-cl.

```sh
# linux cross compiling a windows mod
export GEODE_SDK=/path/to/geode-sdk
export GEODE_BINDINGS_REPO_PATH=/path/to/geode-bindings   # only needed for the 2.2081 binding fixes
geode build -p windows

# windows (clang-cl + ninja)
set GEODE_SDK=C:\path\to\geode-sdk
set CC=clang-cl
set CXX=clang-cl
geode build --ninja

# macos (native, builds arm64 and x86_64 by default)
export GEODE_SDK=/path/to/geode-sdk
geode build

# android (requires the android ndk)
export GEODE_SDK=/path/to/geode-sdk
geode build -p android
```

the packaged mod ends up in `build-win/` when cross compiling from linux (`build/` on windows and macos) and it also gets copied into the game's `geode/mods` folder automatically.

## installation

copy the resulting .geode file into geometry dash's geode/mods folder and restart the game. enable **DavMod** in the geode mod list. the defaults work out of the box so you can rebind the keys in mod settings if you want different ones.

## credits

Dav - modified version
Ale - bug reporter
Myzix_ig - helper, gives good ideas

## warnings

this is a cheat. it changes input timing so your runs are not legit. dont use it on rated levels or leaderboard submissions or anything you want to claim as legit. some levels and lists have input buffer or macro detectors so you can get flagged.
