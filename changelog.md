# 4.3.6

- New: PC interface. The control panel opens as a minimal half screen panel on the left side. It is on by default on Windows and macOS and off by default on Android and iOS, and you can switch it on or off on any device in the mod settings (pc interface).
- New: Background blur. The game behind the panel is blurred while the panel is open. It can be turned off in the mod settings (background blur).
- New: Five FPS Boost modules: no shine effects, no orb rings, no spider dash effect, no wave trail and no progress bar. They are saved, off by default and apply right away.
- Change: Rounded corners are less round across the whole interface, panels, cards, buttons and the mini panel. They are still slightly rounded. The floating mobile button stays round.
- Change: New open and close animation. The panel slides and scales in with a smooth ease, the side panel fades in, and the blur and the dim layer fade with it.
- Change: The side panel edge is thinner and the panel is a little more transparent when the blur is on.
- Change: The FPS extra list now has 22 rows.
- Fix: Optimization. The blur refreshes at most 6 times per second and only in menus, inside a level it is captured once when the panel opens, and nothing is captured when both the glass look and the blur are off.
- Build: The release workflow now builds Windows and Android together and macOS and iOS together, for GD 2.2091 and 2.2081. The Windows and Android package is published first and the full package replaces it when macOS and iOS finish.
- Build: Version bumped to 4.3.6.

