# 4.3.8

- Fix: Android now loads on any game version reported by the device (mod.json `gd.android` is `*`). Geode 6 is still required, so GD 2.2081 / Geode 5 users keep using `after.dav-2.2081.geode`. This fixes the "game version not supported" message that some GD 2.2091 Android users saw.
- Change: The PC interface is now much bigger. It fills almost the whole window (95%) and is centered, so it looks like a desktop app instead of a phone card. Text and buttons scale with it.
- Build: Version bumped to 4.3.8.

# 4.3.7

- Fix: The PC interface is now a floating card on the left, with margins, rounded corners and a soft shadow, instead of a full height slab. The panel is scaled evenly to fit, so buttons and text are never stretched.
- Fix: The background blur was drawn zoomed in on the right half of the screen. It now covers the whole screen at the right size.
- Fix: The mouse wheel now scrolls the help popup (the question mark) and any other popup with a scroll list. The panel no longer takes the wheel while a popup is open.
- Change: The PC card uses up to 56% of the screen width so the text is easier to read.
- Change: The help text now lists the 14 Boost modules.
- Build: Version bumped to 4.3.7.

