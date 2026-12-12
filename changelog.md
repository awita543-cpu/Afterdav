# 4.3.5

- Fix: Particle limit, culling and thinning no longer add lag. Particle checks now run on a fixed timer instead of every few frames, so they cost the same at 60 and 240 FPS, and the particle type is checked far less often.
- Fix: Click sounds no longer load and resolve every sound file on each level load when click sounds are off. Resolved sound paths are now cached, which makes loading levels faster, mostly on PC.
- Fix: Dying by a pixel at high FPS (240 and up). A click between frames splits a physics step, and the shortened step was being used as the normal tick length for the next prediction. Short steps are now ignored and the tick length only changes after several equal steps.
- Fix: Wave assist turning off in tight sections. The spam bypass for wave now starts at 8 ticks between clicks instead of 16, so dense wave corridors keep the assist.
- New: Ale added to the credits as Bug Reporter.
- Change: The credits rows are slightly smaller to fit the new entry.
- Build: Version bumped to 4.3.5.

# 4.3.4

- Fix: Click sounds no longer glitch with Unlock FPS. They are now limited once per game tick instead of by wall clock time, so fast frames and catch-up ticks no longer drop or misorder click and release sounds.
- Fix: High spam assist rates are no longer cut off by the old 15 ms click sound limit.
- Change: The click sound mute on death and respawn is now 40 ms instead of 150 ms.
- Build: Version bumped to 4.3.4.

# 4.3.3

- New: Unlock FPS now works on iOS. It raises the display link rate to the frame limit you pick (60, 120, 144, 240, 360, no limit or extreme), capped by what the screen supports.
- Note: On iPhones with a 120 Hz screen the system only allows more than 60 fps if the game declares it in its Info.plist. If the game stays at 60 fps there, the limit comes from the system and not from the mod.
- Change: Cool mode and turning Unlock FPS off give the original frame rate back on iOS.
- Build: Version bumped to 4.3.3.

# 4.3.2

- Fix: Build errors in the FPS Boost and Simple Mode refresh (wrong number of format arguments and an undeclared frame limit variable).
- Fix: A click sound no longer plays when you die and when you respawn.
- Change: The help button of the FPS tab now explains Unlock FPS and its frame limits, in English and Spanish.
- Build: Version bumped to 4.3.2.

# 4.3.1

- New: Gear button next to Unlock FPS to pick the frame limit: 60, 120, 144, 240, 360, no limit or extreme.
- New: Extreme mode removes frame pacing and forces vsync off every frame. It asks for confirmation because it can heat up the phone, and it may bring back uneven frame times.
- Build: Version bumped to 4.3.1.

# 4.3.0

- Fix: Unlock FPS stutter. Frames are now paced evenly to what the device can sustain instead of running with no control.
- Performance: Reduced resolution uses less GPU memory bandwidth on Android (depth buffer discard and screen clear before upscaling).
- Performance: Better culling now also slows down the simulation of offscreen particles, not only their drawing.
- Note: Lowering the resolution only raises FPS when the graphics chip is the limit.
- Build: Version bumped to 4.3.0.

# 4.2.9

- New: Unlock FPS (beta), in FPS > Boost. Android only. Raises the game frame limit and turns vsync off so frames are rendered past the screen refresh rate when the device allows it. The screen still displays at most its refresh rate, and some phones keep the limit anyway. Uses more battery and heat.
- Change: Performance modules keep using the original frame rate target while Unlock FPS is on.
- Change: Cool mode still limits menus and pause while Unlock FPS is on.
- Change: The Boost page rows are more compact to fit the new switch.
- Build: Version bumped to 4.2.9.

# 4.2.8

- New: FPS HUD. Shrink mini mode to 70% or less and it turns into a movable card with live FPS, frame time, min, max, average, 1% low, drop counter, verdict, resolution, temperature and a color graph. Tap it to go back to mini mode. Stats reset when entering or leaving a level.
- Fix: Device temperature was never read (it always returned "unavailable"). It now reads the Android system sensors when the phone allows it and shows "--" otherwise.
- Fix: The help button in mini settings stuck out past the panel edge.
- Fix: The manual release workflow suggested version 4.1.2.
- Performance: The HUD only samples while visible, updates text only when it changes and reads the temperature every 3 seconds.
- Cleanup: Removed leftover code comments and unused JNI includes.
- Build: Version bumped to 4.2.8.

# 4.2.7

- Fix: Crash when selecting any color. The theme table declared 47 entries but only 46 existed, so the last slot was empty. The count is now derived from the table itself.
- Fix: Crash when opening FPS > Simple mode. The 10 new options had no names and the layout only had 3 rows for 5. Layout is now 5 rows with all names in EN/ES.
- Fix: Disable terminal completely now works: logging stops entirely (terminal, log file and live log), the terminal closes right away and it can be switched back on live.
- Fix: New colors overlapped the settings below them. The picker is now 2 compact rows; mini mode and the preferences sheet were adjusted too.
- Fix: Crash when opening the click sounds menu. Only 20 of the 40 sound names per set existed, so half the buttons had no label. All 80 names are in and the grid is now 7 columns so it fits.
- Fix: The 156 sound files for click sounds 21-40 (PC) and 22-40 (touch) were listed in mod.json but missing from the build. They are now included, so every sound plays its own file.
- Fix: The random click pack was wired to slot 21, so PC sound 21 played a random click instead of its own file. Random now has its own slot.
- Fix: FPS > Extra tables (min, max, step) now cover all 17 rows.
- Docs: the changelog/README/help for 4.2.0 and 4.2.3 listed turbo modules that do not exist in the build (Low Res Background, Shadows, Post Processing, Bloom, Lens Flare, Motion Blur, AO, Reflections, Water, Fog, Clouds). The help now lists the 9 that really exist.
- Rename: Afterflow is now Afterdav everywhere (namespaces, files, resources, build).
- Build: Version bumped to 4.2.7.

# 4.2.6

- Fix: Simple mode crash on entry (OPT_COUNT array size mismatch).
- Fix: Theme swatches layout overlap (increased row pitch to 44, moved Y up, mini columns to 10).
- Build: Version bumped to 4.2.6.

# 4.2.5

- Fix: Language cycling in mini mode and versions page (EN/ES only, removed RU references)
- Fix: Versions page Russian text removed (EN/ES only)
- Fix: Help button language cycling fixed
- Build: Version bumped to 4.2.5.

# 4.2.3

- New: Terminal disable option — completely disables terminal subsystem to avoid lag and mid-click registration issues on all platforms.
- New: 10 additional FPS Turbo modules — No Shadows, No Post Processing, No Bloom, No Lens Flare, No Motion Blur, No Ambient Occlusion, No Reflections, No Water Effects, No Fog, No Clouds. All off by default, fully configurable in FPS → Extra.
- New: 10 new Simple Mode options — Coin Particles, Star Particles, Portal Particles, Pad Particles, Orb Particles, Death Particles, Checkpoint Particles, Complete Particles, Grid Lines, Border. All configurable in FPS → Simple.
- New: Improved culling — tighter margins (180 vs 260), smaller player reach (90 vs 110), faster verdict interval (2 vs 4 frames), higher limit (4096 vs 2048).
- New: 14 new color themes added (total 42) — Ruby, Emerald, Sapphire, Topaz, Amethyst, Bronze, Silver, Copper, Neon, Plasma, Viridian, Electric, Sunburst, Midnight, Blush, Chartreuse, Orchid, Tangerine.
- Improved: Mini mode — when scaled below 70%, shows only FPS counter, current resolution, and device temperature (Android).
- New: Help button (?) in mini mode settings page with full feature overview in EN/ES.
- Fix: Click sounds menu crash when entering (random pack choice 81 handled correctly).
- Removed: Russian language support (font rendering issues, incomplete translations).
- Language: EN/ES only in panel, settings, versions, tutorial, orb warning.
- Build: Version bumped to 4.2.3.

# 4.2.1

- Fix: compilation errors on Android (ButtonSprite langBtn cast, loc() table merge, tutorial lambda arity)
- Fix: UI language cycle EN → ES working correctly in panel and versions page
- Fix: orb buffer warning shows EN/ES texts
- Build: Version bumped to 4.2.1

# 4.2.0

- New: 20 new PC click sounds (afterdav-pc-21 through afterdav-pc-40) and 20 new touch click sounds (afterdav-touch-21 through afterdav-touch-40), each with press/release/hot variants.
- New: Spam assist CPS limit increased from 150 to 200 for all modes.
- New: 10 FPS Turbo modules — No Glow, No Ground, No Middleground, No Death Effect, No Screen Shake, No Menu Particles, No Background, Low Res Background, No Particles At All, No Trails At All. All off by default, live in FPS → Extra page.
- Performance: Wave assist now scales help at every tick from 0 to 380, not just at max window. The prediction time budget and search density grow smoothly per tick so even small windows feel stronger.
- Mobile: Extra optimizations — texture uploads batched, particle culling tighter, lift hooks skip work when features are off, frame loop caches level state once per frame.
- UI: Versions page redesigned — bigger cards, release badges (LATEST/INSTALLED), scrolling changelog in popup, Download installs & restarts after 3s, Reload/Retry buttons on network errors.
- Build: Version bumped to 4.2.0, CMake project version updated, mod.json resources list expanded for new sounds.

# 4.1.2

- Fix: click sounds are now preloaded when a level opens, so the first click of every variation plays with no load delay.
- Performance: the lift hooks no longer ask the game for the active level on every sprite, particle and trail; the state is cached once per frame.
- Performance: fast start pos switch window, hud stride, particle stride, trail stride, invisible sprite skip and label cache are now fully wired to the frame loop.
- UI: left and right side panels keep their slide animation when the panel is resized or the style changes while it is open.

# 4.1.1

- Performance: buffer players are now created only when the prediction buffer is first used. Level startup and stage changes no longer create two hidden PlayerObjects unnecessarily.
- UI: the main panel can be aligned left, center or right from the Geode settings. Position changes animate while the panel is open.
- New click sound: five randomized variations are built from the supplied click sample. The audio is trimmed to the audible click, removing the long silent lead-in and tail.
- Every click now plays with a slightly higher or deeper pitch, so it never sounds the same twice in a row.
- The pitch variation also applies to the other 40 click sounds and to the interface sounds.
- Sounds menu: the new random click pack remains available as option 41.
- Update: version number remains 4.1.1.

# 4.1.0 Stable

- Fix: the "?" help and other popups looked cut in half inside a level with a lowered resolution. While a popup is on screen the game now draws at full resolution.
- New fps modules: no glow, no ground, no middleground, no death effect, no screen shake and no menu particles. All are off by default and work on every platform.
- FPS "extra" page redesigned: big rows, five at a time. Swipe on phones or use the mouse wheel on PC and Mac.
- Mouse wheel also changes the preferences pages on PC and Mac.
- New "mod" page in preferences with the main settings and a button that opens all the Geode settings.
- New slide animations when changing fps pages and scrolling the module list.
- Potato mode now turns off the panel animations.
- Performance: the background, ground and middleground are only touched when their visibility really changes.
- Update: version number is now 4.1.0.

# 4.0.7

- Fix: the wave could keep going up after you let go of the click, or answer late when you clicked, and the ship had the same problem a few times. The save window from 4.0.6 was centered, so for the wave and the ship the assist could wait too long (up to the middle of the window) and the prediction only checks a short time ahead, so it could die right after. Now for the wave and the ship the assist picks a tick close to the start of the window, with the safe margin on both sides, so the input comes as soon as it is safe.
- With random save tick on, the wave and the ship only vary by a few ticks instead of the whole window, so they never wait long. The other modes keep the centered pick from 4.0.6.
- The assist strength, the window size and how long it helps did not change.
- Works the same on PC, Android and iOS.
- Update: version number is now 4.0.7.

# 4.0.6

- Fix: dying by one pixel after an early click or an early release that the assist saved. The 4.0.4 fix only kept one safe tick on each side of the save, and that was not enough because the obstacles are moving, so a tiny difference between the prediction and the real game still killed you. Now the assist picks a tick in the middle of the save window and checks that two ticks on each side are safe too (scaled with your ticks).
- Fix: with random save tick turned off, the assist now picks the middle of the save window instead of staying one tick from the edge. With random save tick on, the random pick only happens in the safe middle part of the window.
- Fix: the wave save follows the same rule, so it no longer stays right next to the wall.
- Fix: frame extrapolation made the cube look split, with its background cut off and sitting beside it. The patch that redraws the player now only covers the player (sized to the icon instead of a fixed big square) and its edges fade out softly, so there is no hard cut line.
- Fix: parts of the interface shook with frame extrapolation on. The game interface (progress bar, percent, pause button, attempts) used to be shifted with the camera in the skipped frames and then jumped back. Now it is drawn on its own, so it stays still and sharp.
- Fix: the spider looked very glitchy when teleporting or clicking with frame extrapolation on. When the player teleports, flips gravity or jumps far in one frame, that frame is drawn normally instead of being guessed, and the camera limit for guessed frames is now much smaller.
- If the save window is too small for two ticks of margin, it uses the biggest margin that fits, and if the save only fits in one or two ticks it keeps the first one like before.
- Works the same on PC, Android and iOS. The window size, how long the assist helps and the single time budget from 4.0.5 did not change.
- Update: version number is now 4.0.6.

# 4.0.5

- Fix: big lag spike on low end phones and PCs when clicking way too early with the ticks at max. After finding the save, the assist ran a couple of extra checks and each one got a brand new time budget, so one click could freeze the game for two or three times longer than it should. Now all those checks share a single budget, so the worst freeze per click is much shorter.
- Fix: if that last check runs out of time it no longer throws away a save that was already found.
- The help, the window and the one pixel hitbox fix from 4.0.4 are the same.
- Update: version number is now 4.0.5.

# 4.0.4

- Fix: dying by one pixel of hitbox after an early click or an early release that the assist saved. The assist used to pick the very first tick that saved you (or the last one of the window), which is right on the edge of the hitbox, so any tiny difference between the prediction and the real game killed you. Now it always keeps at least one safe tick on each side of the one it picks. If the save only fits in one or two ticks it keeps the first one like before.
- Fix: with random save tick turned off, the save also moves one tick away from the edge when the next two ticks are safe too.
- Works the same on PC, Android and iOS. The window size and how long the assist helps did not change.
- Update: version number is now 4.0.4.

# 4.0.3

- Fix: the game no longer freezes after leaving the app and coming back. The image stayed stuck while the clicks kept sounding. The fps tools and the glass effect now let go of their screen buffers when the game goes to the background and build new ones when it comes back.
- Fix: a click held right before leaving the app no longer stays queued when you come back.
- Fix: cool mode gives the normal frame rate back when the game goes to the background or comes back, so it can't stay capped.
- Performance: big stutter drop with high ticks. Random save tick used to test every tick of the save window one by one (up to 120 extra tests per click) and could use the whole time budget on every saved click. It now finds the edge of the window in a few jumps and only checks the tick it picks. Same window, same random pick, same help.
- Performance: the object list used by the prediction keeps its memory between clicks instead of allocating it again each time.
- Performance: release builds for Android, iOS and Mac use stronger compiler optimization. Windows builds too.
- Fix (PC): the stage cycle watcher works out its file path once instead of every time it checks, and checks 4 times per second instead of 10.
- PC: the panel looks like a desktop window now. It opens smaller and centered instead of filling the screen like on a phone, and the corners are sharper. Phones keep the same look as before.
- PC: Esc closes the panel.
- PC: the glass effect in the menus refreshes 8 times per second instead of 15, which helps a lot on weak integrated graphics.
- PC: on Windows the game asks for a 1 ms system timer and a slightly higher process priority. Frames come out more even and clicks get read on time on slow PCs (tested with 4 GB of RAM in mind).
- Release: the 2.2091 and 2.2081 packages are published on their own. Whichever finishes building first goes up to the release right away, and the other one gets added when it's done, so you don't have to wait for both.
- Update: version number is now 4.0.3.

# 4.0.2

- New: spam assist cps per mode now goes from 2 up to 150 (it was 60).
- New: every mode tile in the spam tab has -10 and +10 buttons next to - and +, so you can move the cps 10 at a time.
- New: high cps warning with its own card in the spam tab. It opens when a mode goes to 50 cps or more and explains that high numbers can cause lag, mostly on phones or with many mods. Tiles at 50 cps or more show their value in the warning color with a "!".
- New: random save tick. When a frame perfect can be saved on several ticks in a row, the assist picks one of them at random instead of always the first one, so you are not always glued to the wall. It works with any window size, from 2 ticks up to 120 ticks after the first save (around 30 frames at 60 fps), so short and long frame perfects both get a random save. When the window has 4 ticks or more it stays one tick away from the last safe one. It is on by default and can be turned off with the "random save tick" setting.
- Change: the help (?) and the hint in the spam tab explain the new range and the 10 by 10 buttons.
- Fix: the release no longer gets stuck when GitHub has no free Mac. The macOS and iOS builds now have 150 minutes, and if they get cancelled or fail, the release is still published with Windows, Android32 and Android64, with a warning saying which platform is missing. Re-running the failed macOS/iOS jobs later adds them to the release.
- Update: version number is now 4.0.2.

# 4.0.1

Hotfix for 4.0.0. It does not change how the assist, the interface, the fps tools or the resolution behave; it fixes the release and the version information.

- Fix: the project version in the build files said 4.1.6 while the mod said 4.0.0. Every file now reports the same version.
- Fix: the manual release workflow suggested a very old default version (2.29.0). It now suggests the current one.
- Fix: the macOS and iOS builds (GD 2.2091 and 2.2081) were cancelled by the 40 minute limit. They now have 90 minutes, build without LTO, and reuse compiler output between runs with ccache. The macOS and iOS jobs use the macos-latest runners, which have more free capacity than macos-26, where the jobs waited in the queue for a long time. The release workflow no longer runs twice at once, and the test build only runs by hand so it does not compete with the release for macOS runners.
- Check: every setting used by the code exists in the mod settings, every resource listed in the mod exists, and the delay ladder and spam tests pass (delays 1 up to 380 ticks, trigger cps 3 to 50, resolution 20 to 100, dynamic floor 30 to 90).
- Update: version number is now 4.0.1.

# 4.0.0

First stable release of AfterDav 4.0. It brings together everything from the 4.0 and 4.1 alphas and betas and the 3.0 betas.

- New: new logo. The red part follows the selected theme color, and the floating button, the panel logo and the glow change color together with the theme. The red After Dav theme is the default.
- New: redesigned interface. A wider side menu with taller buttons (stage, modes, spam, fps, log, settings and versions), a bottom row with mini, conf and the language button, larger header buttons, 40 px theme colors in two rows, rounder card corners, and a panel that is lower, centered and has more room between rows. Every button shrinks its text to fit, and the header shows "AfterDav 4.0".
- New: Versions tab in the glass style of the panel. It lists the published releases with LATEST and INSTALLED badges, "?" shows the full release notes in a scrolling window, and Download installs the version and restarts the game after 3 seconds. A Reload button and a Retry button appear when there is no internet or GitHub fails.
- New: fps tab with resolution, render mode (blurry, pixelated, mixed), msaa and presets of 20, 30, 40, 50, 60, 70, 80 and 100.
- New: 4 more theme colors (peach, violet, jade and azure), for 28 in total in two rows of 14.
- New: simple mode with its own switch. Every option works alone: player particles, effect particles, level particles, icon trail, fade trail, wave trail, rings, impacts, spawn effects and better culling. The wave trail stays visible unless you hide it.
- New: boost page. Frame extrapolation (2x, 3x or 4x, with an auto mode), dynamic resolution (floor from 30% to 90%), particle budget (4 to 128) and auto lite, with a live readout of each one.
- New: extra page. Particle density, offscreen freeze, texture cleaner, 16 bit textures, cool mode (15 to 60 fps in menus and pause) and a light 16 bit buffer, with sliders and a live readout.
- New: FPS counter and an FPS page in the mini mode with quick switches, plus three more options: no particles, no trails and no background.
- New: spam assist trigger cps goes from 3 up to 50.
- New: official versions win over alpha and beta versions in the update check. The check reads the list of releases from github.com/awita543-cpu/Afterdav, skips drafts and ignores alpha builds. Every new setting also appears in the mod settings.
- New: the tutorial, the help (?) and the welcome note cover every new page.
- Fix: the assist at high delay settings. The search now tests every single delay from 1 up to your setting in every mode, the custom stages, the per mode ticks and the orb buffer, and the highest delay is 380 ticks. If the time for a click runs out, the delay that kept you alive the longest is used instead of throwing the click away, and a save found at the last moment is kept.
- Fix: a new click is no longer held back behind an older delayed click.
- Fix: ground jumps get one extra tick of safety margin when there is room, so a save no longer clips a spike by a pixel.
- Fix: the prediction sees the 2.2 modifier blocks (such as the head collision and flip blocks) and no longer treats a safe ceiling touch as a death. Speed portals work again in practice and normal mode.
- Fix: the stretched interface. The panel now scales evenly in width and height, so the theme colors are real circles again and nothing looks squashed or tall.
- Fix: the panel is bigger on every screen, using almost all the width and height available without stretching.
- Fix: the fps pages (extra, boost, simple and spam) no longer overflow their rows when the text size is set high. The panel is now taller instead of stretched, with taller rows and buttons, bigger side tabs, and text that always stays inside its row up to 200%.
- Fix: while the panel is open, taps and clicks can no longer reach the menus, levels and buttons behind it. The panel now takes touches before everything else in the game.
- Fix: the letters in the settings page are larger and easier to read, and text still shrinks to fit inside its button.
- Fix: a missing font could leave a label empty and crash the panel. Labels now fall back to the default font.
- Fix: the spam assist no longer reads an invalid time window when the trigger cps is above 31.
- Fix: the freezes of about half a second near orbs and blocks, the stutter when a level starts, the lag near the end of a level and the big fps drops when touching effect blocks.
- Fix: the crash when leaving a level and the black screens when starting, pausing, finishing or leaving a level, when minimizing the game and when entering with a resolution below 100. The lower resolution pass only runs inside a level, restores the screen when it stops, and turns itself off after repeated render errors.
- Fix: heavy levels no longer look zoomed in, and lists and scroll windows draw correctly. Frame extrapolation no longer shows a doubled, shaking icon.
- Fix: the mod compiles on windows again, and the help popups are centered and fully visible.
- Fix: popup buttons such as the X no longer stay enlarged, and the close buttons are easier to hit.
- Fix: the release notes window of the Versions tab no longer overflows the screen, and the Versions window no longer shows white blocks or thin vertical lines.
- Change: the mini mode is lighter and draws without glow, shadow or glass during a level, and the minimized panel no longer causes stutter when you respawn.
- Change: releases are published as DavMod, and the macOS and iOS builds run on faster runners.
- Change: the license no longer allows modifying the mod, or sharing modified versions, without written permission from DavStudio.
- Performance: the fps render pass, the particle filter and the mod settings are cached and refreshed only when needed, and the render target stays allocated while the level exists.
- Update: version number is now 4.0.0. The 3.0 betas were only published so the auto update system would not be disturbed, and 4.0.0 is the real stable release that follows them.

# 3.7.1

- Fix: removed the stutter when respawning with the minimized panel visible. During a level the panel now draws in a light style (no glow, shadow or glass blur) and refreshes itself only when something actually changes.
- Fix: click sounds no longer go through the Geometry Dash SFX channel. Lowering or muting the game SFX volume does not affect them anymore.
- Improvement: the click sound volume is now controlled only by the "click sound volume" setting of the mod.

# 3.7.0

- New: minimized mode. A small floating panel with every stage (tight to raw and your custom stages), quick orb buffer and spam toggles, and the current timing readout.
- New: move it anywhere on the screen, resize it by dragging the corner grip or pinching with two fingers. Position and size are remembered.
- New: tap the gear inside it to change style (classic, glass, potato), theme color, size, opacity and language, or jump to the full conf window.
- New: mini button in the control panel header to minimize the panel, and a "minimized panel" setting plus opacity setting in the mod settings.
- Improvement: the minimized panel adapts to light and dark themes and to any background, with a soft shadow and border so it stays readable.
- Improvement: expanding the minimized panel opens the full control panel, and closing the full panel brings the minimized one back.

# 3.6.7

- Fix: restored the original prediction acceptance and recovery flow so the assist can find valid saves again.
- Improvement: increased the adaptive search budget progressively for every configured delay value from 0 to 380 ticks.
- Safety: capped the maximum prediction budget at 500 ms to reduce the risk of long game stalls.

# 3.6.2

- Fix: delay candidates are now generated consecutively from 1 through the selected limit, up to 380 ticks, instead of skipping values in large windows
- Fix: removed the repeated-collision early-stop rule, so it no longer abandons the search for that reason
- Performance: increased the search budget for larger delay windows; the search can still stop if its time budget is exhausted
- Interface: softened the control panel and card corners with larger rounded radii
