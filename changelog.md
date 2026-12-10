# 3.0.6-beta

- Change: the macOS and iOS builds now run on faster Apple Silicon runners instead of the slow Intel ones. The macOS package still contains both arm64 and Intel code.
- Update: version number is now 3.0.6-beta.

# 3.0.5-beta

- Fix: the Versions window no longer shows thin vertical lines next to its buttons, badges and title bar. They came from duplicated corner points in the rounded shapes of the pill buttons.
- Update: version number is now 3.0.5-beta.

# 3.0.4-beta

- Fix: the Versions window drew as a white block with broken lines. Its shapes now use the same alpha blending as the main panel, so the glass, the cards, the badges and the buttons show correctly.
- Update: version number is now 3.0.4-beta.

# 3.0.3-beta

- Fix: releases are now published as "DavMod" instead of "Afterflow". The release title, the release notes header, the tag message and the workflow names use the new name.
- Update: version number is now 3.0.3-beta.

# 3.0.2-beta

- Change: the Versions window was redesigned with the glass style of the panel. It has rounded cards, LATEST and INSTALLED badges and clearer buttons.
- New: Reload button in the Versions window. When there is no internet or GitHub fails, the window shows the error with a Retry button, so you no longer have to leave the whole menu.
- Fix: the Versions window keeps the correct page and hides the page arrows when there is nothing to page through.
- Change: the main panel no longer wastes the empty strip at the bottom. It sits lower, centered, with a little more margin to the screen edges.
- Change: the cards are taller and the stage page has more room between its rows, so the title, the tick rows and the warning line no longer touch.
- Update: version number is now 3.0.2-beta.

# 3.0.1-beta

- Fix: the notes window of the Versions tab ("?") no longer overflows the screen. The text now scrolls inside the window and shows the full release notes instead of cutting them at 600 characters.
- Update: version number is now 3.0.1-beta.

# 3.0.0-beta

- Hotfix: speed portals work again in practice and normal mode. The prediction was colliding with them as if they were head blocks.
- Hotfix: the update check no longer offers the old 4.x alpha builds as newer versions.
- Change: the panel is up to 22% taller when the screen has room, so buttons are easier to press.
- Update: version number is now 3.0.0-beta.

# 4.1.9-alpha

- New: Versions tab. It lists the published releases, "?" shows what each one brings and Download installs it and restarts the game after 3 seconds.
- New: three FPS options in the extra page and in the mini mode: no particles, no trails and no background.
- Change: the release workflow also runs for alpha tags.
- Update: version number raised to 4.1.9-alpha.

# 4.1.8-alpha

- New: FPS counter in the mini mode.
- New: FPS page in the mini mode with quick switches for draw less, lite, particle budget, thin fx, offscreen freeze, auto clean, 16 bit textures, cool mode, 16 bit buffer and dynamic resolution.
- Change: the mini mode is lighter. During a level it draws without glow, shadow or glass, and it no longer recaptures the glass background on a timer.
- Update: version number raised to 4.1.8-alpha.

# 4.1.7-alpha

- Fix: a new click is no longer held back behind an older delayed click. If the old press is still waiting a long time and you click again, the new click takes its place.
- Fix: ground jumps now get one extra tick of safety margin when there is room, so a save no longer clips a spike by a pixel.
- Fix: the prediction now sees the 2.2 modifier blocks (such as the head collision and flip blocks), so it no longer treats a safe ceiling touch as a death.
- Update: version number raised to 4.1.7-alpha.

# 4.1.6-alpha

- Change: the highest delay is 380 ticks again, like before 4.1.5.
- Fix: every tick of the delay now counts. Since 4.0.9 the search tested every delay one by one only up to 63 ticks and then jumped in steps of 2 to 6, so most values above 63 were never really tested and 380 did not reach 380. The search now tests every single delay from 1 up to your setting, in every mode, the custom stages, the per mode ticks and the orb buffer.
- Fix: when the time for one click runs out before the search ends, the click is no longer thrown away. The delay that kept you alive the longest is used instead, so high settings still help even on a slow frame. This applies to the normal search and to the wave.
- Change: at high delay settings one click may now search up to about two and a half frames (around 42 ms at 60 fps, 45 ms at most) so the search can actually reach the top of the range. Below 60 ticks nothing changes.
- Update: version number raised to 4.1.6-alpha in the mod, the readme and the update check.

# 4.1.5-alpha

- Change: the highest delay is now 360 ticks again, instead of 380. The custom stages, the per mode ticks and the orb buffer all go up to 360, and the assist strength is spread over 0 to 360 so the top of the bar is the strongest setting.
- Update: version number raised to 4.1.5-alpha in the mod, the readme and the update check.

# 4.1.4-alpha

- Change: the update check now uses the new repository, github.com/awita543-cpu/Afterdav. The old repository is no longer read.
- Change: the update check reads the list of releases instead of only the latest one, picks the newest version for you and downloads the file from that exact release.
- New: official versions win over alpha versions. While you are on an alpha, any official release (like 3.0.0) is offered as an update even if its number is lower. Once you are on an official version, only higher official versions are offered (3.0.1, 3.0.2 and so on), and alpha releases are ignored.
- Change: draft releases are skipped.
- Note: nothing in this version touches ticks, prediction, spam assist or the fps tab.
- Update: version number raised to 4.1.4-alpha in the mod, the readme and the update check.

# 4.1.3-alpha

- Fix: the mod did not compile on windows. The particle table of offscreen freeze had a field named "far", and windows.h turns that word into an empty macro, so the line was left broken and the build failed. The field has a new name and the build works again. Nothing changes on android, ios or macos.
- New: 16 bit textures in the extra page of the fps tab. The game loads its textures in 16 bit color instead of 32 bit, half the memory and half the bandwidth for every texture the gpu reads. It is the biggest gain on weak phones. It takes effect after restarting the game, and turning it off goes back to normal color on the next restart.
- New: cool mode in the extra page, with a slider from 15 to 60 fps. In menus, pause and the level complete screen the frame rate is limited to that value, so the phone heats less and does not lower its speed when you go back to play. Gameplay and the editor are never limited, and your own frame rate setting comes back as soon as you play.
- New: light buffer in the extra page. The reduced resolution frame of the fps tab is drawn into a 16 bit color buffer, and dithering is turned off. Less memory bandwidth per frame, mostly on phones. The buffer part works while the resolution is below 100%, dynamic resolution or extrapolation is on. It is skipped with msaa, and if a phone cannot create the 16 bit buffer it goes back to the normal one by itself.
- New: mod settings turbo-tex16, turbo-cool, turbo-cool-fps and turbo-buffer16. All of them are off by default and work on windows, macos, android and ios.
- Change: the extra page now has eight rows. The rows are a bit shorter so everything fits, and rows without a value show a short note instead of a slider.
- Change: the fps switch and the status show "extra: n/6".
- Note: nothing in this version touches ticks, prediction or spam assist.
- Update: version number raised to 4.1.3-alpha in the mod, the readme and the update check.

# 4.1.2-alpha

- Fix: the help popups (the ? button of every tab) were pushed to the left, with the start of the lines cut off. The text was drawn at a reduced scale, and the game scales the text block from its left edge instead of its center, so it slid away from the middle of the box by a third of its width. The popups now use the normal text scale, so the text sits centered and every line is fully visible. Long help texts scroll inside the box.
- Update: version number raised to 4.1.2-alpha in the mod, the readme and the update check.

# 4.1.1-alpha

- Fix: frame extrapolation no longer shows a doubled, shaking icon. The skipped frames moved the whole picture with the camera, and since the icon stays almost still on screen, it was pushed back and forth on every other frame. The icon is now redrawn from the last real frame in its own small area, moved by its own movement, and the area where the old copy would have been is cleaned up. It works for both players in dual.
- Fix: the extrapolated picture is moved by whole pixels only. Half pixel moves blurred the frame and made thin objects tremble from frame to frame.
- New: extra page in the fps tab, with a fourth switch button. It holds the three new modules and five rows, each row with a tile to turn the module on and off and a slider bar to drag. Tap the bar or drag it to choose the value.
- New: particle density. It lowers how many particles every particle system emits, from 10% to 100% kept, so the effects stay but cost much less. It restores the original emission by itself when you turn it off. It is the biggest gain on phones.
- New: offscreen freeze. Particle systems far outside the screen are not drawn and stop updating until they come back near, with a distance slider from 100 to 800 units. The old culling only skipped the drawing, this one also skips the update work.
- New: texture cleaner. A few seconds after a level starts, from 1 to 30 with a slider, it frees the textures nothing uses anymore. Less memory and fewer stutters, mostly on phones.
- New: sliders for dynamic resolution floor (30% to 90%) and particle budget limit (4 to 128) in the extra page. The same two settings and the extrapolation ratio also show a slider in the mod settings now.
- New: live readout in the extra page with the particles thinned, the systems frozen and the cleanups done.
- New: mod settings turbo-thin, turbo-thin-percent, turbo-freeze, turbo-freeze-margin, turbo-clean and turbo-clean-delay.
- Performance: the new particle code does nothing and keeps no data while its modules are off. Entries of systems that were not drawn for a while are pruned, so the table cannot grow without limit.
- Change: the fps switch shows "extra: n/3" with the modules that are on.
- Note: nothing in this version touches ticks, prediction or spam assist.
- Update: version number raised to 4.1.1-alpha in the mod, the readme and the update check.

# 4.1.0-alpha

- New: frame extrapolation in the new boost page of the fps tab. It skips drawing some frames and shows the last real frame moved with the camera instead, while the game logic keeps running every frame. It works on windows, macos, android and ios.
- New: frame extrapolation ratio, 2x, 3x or 4x. One real frame is drawn and the next ones are extrapolated.
- New: frame extrapolation auto, on by default. It only extrapolates while real frames take longer than the frame rate limit.
- New: dynamic resolution. It lowers the render resolution by itself while the game is below its frame rate limit and raises it back when it recovers. The resolution of the first page is the maximum and the floor tile sets the minimum, from 30% to 90%. It changes the viewport inside the same render target, so it never rebuilds it and causes no hitches. If the lowest resolution does not help, it pauses itself for 30 seconds.
- New: particle budget. It draws at most the chosen number of particle systems per frame, 4 to 128, and never draws the ones far outside the screen.
- New: auto lite. When the game stays below its frame rate limit it hides player, effect and level particles, icon and fade trails, rings, impacts and spawn effects by itself, and brings them back after the game is smooth for 10 seconds. The wave trail is never hidden.
- New: boost page in the fps tab with tiles for the four modules, a live readout of the dynamic resolution, the particles drawn and skipped, the state of auto lite, the share of extrapolated frames and the current fps. The fps tab now has three pages and the switch shows how many boost modules are on.
- New: mod settings for every boost option: fps-extrap, fps-extrap-ratio, fps-extrap-auto, fps-dynres, fps-dynres-floor, turbo-budget, turbo-budget-limit and turbo-lite.
- Change: the scaling shader now uses high precision on graphics chips that support it, and it samples only the part of the render target that holds the frame.
- Change: the msaa copy on windows only copies the area that was drawn.
- Change: the simple mode particle filter and the particle budget share one draw hook.
- Change: the tutorial, the help (?) and the welcome note cover the boost page.
- Update: version number raised to 4.1.0-alpha in the mod, the readme and the update check.

# 4.0.9-alpha

- Fix: the assist is much stronger at high delay settings. The search used to test every delay one by one, 1, 2, 3 and so on up to 380, so at high settings it ran out of time long before it reached the delays that actually save the click. It now tests every delay one by one up to 63 ticks, then jumps in steps of 2 to 6 ticks across the rest of the range (157 tests instead of 380 at the highest setting) and, once a delay saves the click, goes back and finds the smallest one in that gap. The whole range up to 380 is now covered in the same time.
- Change: the time one click may search now grows smoothly with the delay setting, tick by tick, from half a frame up to about one and a half frames (around 25 ms at 60 fps) at 380. Below 60 ticks nothing changes. The long freezes stay gone.
- Fix: a save found right when the time limit ran out is no longer thrown away. The final check of the click now gets its own short time window instead of failing instantly.
- Update: version number raised to 4.0.9-alpha in the mod, the readme and the update check.

# 4.0.8-alpha

- Fix: the assist is stronger again at high delay settings. 4.0.7 capped the time a click could spend searching at 3 to 8 ms for every setting, which cut the search short when the delay was high. The cap now grows with the delay, from half a frame up to about 1.2 frames (roughly 20 ms at 60 fps) at the highest settings, so the search has room to finish and the half second freezes stay gone.
- Change: the license no longer allows modifying the mod, or sharing modified versions, without written permission from DavStudio.
- Update: version number raised to 4.0.8-alpha in the mod, the readme and the update check.

# 4.0.7-alpha

- Fix: the freezes of about half a second when you click near orbs and blocks. The prediction search could keep the game thread busy for up to 500 ms at high delay settings, with the screen frozen and the fps counter falling to single digits. The time one click may spend searching is now capped at half a frame, between 3 and 8 ms, for every mode and every delay setting. If the search does not finish in time the click is passed through untouched.
- Fix: the big fps drops in specific parts of levels, when touching effect blocks and when a level starts or ends. The particle filter of simple mode re-read its settings every 128 particle draws, which in busy sections meant dozens of settings lookups per frame, and it wiped its whole cache whenever a level had more than 2048 particle systems. Settings are now refreshed twice a second by frame count and old entries are pruned instead of clearing everything.
- Fix: the render target of the fps module is no longer destroyed and rebuilt every time the pause menu or the level complete screen opens. It stays allocated while the level exists and is only released when you leave it, which removes the hitch when finishing, pausing and resuming a level.
- Performance: the fps module hook on node drawing now exits on its first check for every node that has a parent, so it no longer asks the director for the running scene on every node of the level.
- Change: the name shown in the panel header is now "AfterDav 4.0" and the texts of the tour, credits, help and popups say "AfterDav" with capitals.
- Update: version number raised to 4.0.7-alpha in the mod, the readme and the update check.

# 4.0.6-alpha

- Fix: the crash when leaving a level (Scudo "corrupted chunk header") and most black screens. The fps module called the engine state reset in the middle of drawing the scene, which freed the matrix stacks and left the draw loop popping from an empty stack. That corrupted the heap and blanked the projection. The reset is gone, the quad is now drawn with explicit shader, texture and blend binds, and the array buffer is unbound first.
- Fix: black screens when starting a level, finishing it, pausing or quitting. The window framebuffer and viewport are no longer captured while the level is still loading, they are only read at the top of a real frame and are ignored if the viewport is invalid.
- Fix: the pause button, the level complete screen and the exit button no longer depend on releasing the render target inside the pause or quit hooks. The pass shuts itself down on the next frame when a menu is open.
- Fix: the lag when a level starts. The render target is no longer built during level init, and the mod settings it reads every frame are cached and refreshed twice a second instead of being looked up by name each time.
- Change: render errors no longer end in a black screen. A failed shader, a lost or incomplete render target is written to the activity log of the panel, and after 3 errors the lower resolution pass turns itself off for the session so the game keeps drawing at full resolution. Changing the resolution, the render mode or msaa in the fps tab arms it again.
- Fix: the close buttons (x) of credits, preferences, click sounds and the activity log are easier to hit, their touch area is now 12 units larger on every side.
- Performance: simple mode no longer classifies and culls every particle system on every frame. The result is cached for a few frames per system and cleared when a level starts or ends.
- Performance: the performance protection setting is no longer read on every physics step.
- Update: version number raised to 4.0.6-alpha in the mod, the readme and the update check.

# 4.0.5-beta

- Fix: the stutter of about a second when a level starts is gone. The render target, the shader and the multisample buffer are now built while the level loads instead of on the first frame you play.
- Fix: the lag near the end of a level is gone. The lower resolution pass no longer asks the graphics driver about the state of its objects on every frame, it only checks them after the game was paused or a frame took too long.
- Fix: the black screen when leaving a level. The window framebuffer, the viewport and the projection are saved before the pass and restored every time the pass stops, is interrupted or the level is quit, so the real screen is always drawn again.
- Fix: the screen no longer turns black or crashes when you pause. The render target is released right before the pause menu opens and while the pause menu or the level complete screen is shown, and the window state is restored.
- Change: the render target is kept while the level loads and is released when you pause or leave the level.
- Change: the fps module writes how long the render target took to build to the log.
- Update: version number raised to 4.0.5-beta in the mod, the readme and the update check.

# 4.0.4-beta

- Fix: the screen no longer turns black when you leave a level, on the level complete screen or when you come back to the game after leaving the app. The lower resolution pass now stops on the level complete screen and during the exit transition, and a pass that did not finish is closed so the real screen is always drawn again.
- Fix: heavy and decorated levels no longer look zoomed in. Effects that draw into their own texture reset the viewport in the middle of the lower resolution pass, and it is now restored right after each one, so the whole screen is visible again.
- Fix: the help window of the fps tab is smaller and scrolls, so the text no longer covers the screen.
- Fix: a slow frame, such as when you respawn in a heavy level, no longer rebuilds the render target. It is only rebuilt when it is really lost.
- Fix: the black screen when entering Geometry Dash with a resolution below 100 is gone. The lower resolution pass now only runs while you are inside a level, so the loading screen, the main menu and every other menu are always drawn normally.
- Fix: lists and scroll windows such as My Levels, saved levels, search results and the icon kit no longer draw cut, shifted or half empty. They were clipped with the wrong area because the menu was being drawn at a lower resolution.
- Change: the lower resolution pass pauses by itself while the pause menu is open, so the options window and its scroll lists look correct, and it resumes when you go back to the level.
- Change: the render target is released as soon as you leave a level, which frees memory in the menus.
- Note: the fps tab and its settings work as before. Resolution, render mode and msaa only affect gameplay now.
- Update: version number raised to 4.0.4-beta in the mod, the readme and the update check.

# 4.0.3-beta

- Fix: the game no longer freezes when you minimize it or leave the app and come back quickly with a lower resolution set. The render target and shader are rebuilt after the game was paused and the frame is only used when its framebuffer is valid.
- Fix: the glass blur capture no longer triggers a second resolution pass while it takes its snapshot.
- Fix: the pass state can no longer stay stuck if a frame is interrupted.
- Fix: game buttons such as the X of popups no longer stay enlarged without answering. The panel stops turning its touch handler off and on every time a popup opens or closes and ignores touches while a popup is visible.
- New: simple mode particles are split in three options: player particles, effect particles (portals, pads, orbs) and level particles (decoration). Each one can be turned on or off on its own.
- New: simple mode trails are split in three options: icon trail, fade trail and wave trail.
- Change: the simple mode page has ten options in three rows. All but wave and none still pick everything or clear everything in one tap. The same options are in the mod settings.
- Change: better culling now skips only the particles that are far outside the screen and applies on top of the particle options you picked.
- Tutorial and help (?): the simple mode text lists the new particle and trail options.

# 4.0.2-beta

- Interface: mini, conf and the language button moved out of the header into a row at the bottom of the side menu, under a divider. The header now only has the buffer status, help and close.
- Interface: the side menu tabs are a bit more compact so the six sections (stage, modes, spam, fps, log, settings) and the bottom row fit together.
- Fix: every panel button now shrinks its text to fit inside it, in width and in height, so labels no longer overlap at large font sizes.
- New: fps tab shows a short description of the selected render mode (blurry, pixelated, mixed) and how many pixels the game is really drawing.
- New: fps presets are now 20, 30, 40, 50, 60, 70, 80 and 100 in two rows.
- Tutorial: new steps for the bottom buttons and for the fps tab, the side menu order now includes fps, and the cursor can tap the fps tab. The tour plays once again after updating.
- Help (?): the explanation of every section was rewritten and now covers theme, safe mode, custom stages and what each fps option does.
- Credits: Dav is highlighted in red with a stronger row, the rest use neutral colors.
- Change: the red After Dav theme is applied once more on update so it is the default again. Pick any other color afterwards and it stays.
- New: simple mode in the fps tab. The fps tab now has two pages, resolution and simple mode, switched with the two buttons at the bottom. Simple mode has a master switch that reads simple mode: on or off.
- New: every simple mode option is configurable on its own, so you can enable all of them, a few, or only one: no particles, no trails, no rings, no impacts, no spawn fx, better culling and hide wave trail. All but wave and none buttons pick everything or clear everything in one tap. The same options are in the mod settings.
- New: the wave trail is kept visible in simple mode because it is very useful. It is only removed if you turn on hide wave trail.
- New: better culling. Particles that are far outside the screen are not drawn anymore, so only what you can see is rendered.
- Change: spam assist trigger cps now goes from 3 up to 50 (it was 30).
- Fix: the spam assist no longer reads an invalid time window when the trigger cps is above 31, which could make it release too early or too late.
- Performance: the fps render pass reuses its shader uniforms and texture filter instead of setting them again every frame, which saves cpu on low end phones.
- Tutorial: the fps step was rewritten and a new simple mode step explains every button. The tour also explains the new 3 to 50 trigger cps range.
- Help (?): the fps help now explains the two pages, every simple mode option, better culling and the wave trail.

# 4.0.1-beta

- New: new logo. The red part of the logo now follows the selected theme color while the white zigzag and the dark details stay untouched.
- Fix: the floating button, the control panel logo and the glow behind them now change color together with the interface theme.
- Interface: the sidebar with log, stage, settings, modes, spam and fps is wider, with taller buttons and larger labels, stacked from top to bottom on the left side.
- Interface: the header buttons (conf, mini, language, help and close) are bigger and the text fits inside them. The buffer on / buffer off status pill moved to keep a clean gap from the buttons.
- Interface: theme colors are now large 40 px targets arranged in two rows of 12 so they are easy to see and tap. The settings page below them was spaced to match.
- Change: the red After Dav theme is applied once on update, so it is the default for everyone. You can pick any other color afterwards and it stays.
- Packaging: the release archive is now named Afterdav.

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
