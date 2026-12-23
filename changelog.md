# 6.2.2 — Correcciones de interfaz y compatibilidad

- Fix: en CONFIGS, la pestaña activa (Incluidas, Las tuyas o Comunidad) queda resaltada.
- Fix: las configs de la comunidad aplicadas se marcan como activas.
- UI: transición animada al cambiar de pestaña en CONFIGS (sin animación en modo patata).
- UI: nuevas advertencias de ticks altos para Orb Buffer e Input Buffer con estilo Liquid Glass.
- New: opción "No volver a mostrar" en ambas advertencias; la preferencia se guarda por separado para cada una.
- Fix: Hazard deja de consumir el tiempo de búsqueda de Orb Buffer y Tick Saver revisando peligros fijos lejanos; la predicción de peligros en movimiento se mantiene igual.
- Fix: el desenfoque y el efecto Liquid Glass se recuperan al volver del segundo plano o al cerrar ventanas.
- Change: tras actualizar, Geode se reinicia en cuanto termina la instalación, sin espera.
- Fix: corregido un error que impedía compilar en Windows.
- Change: eliminada del repositorio la copia antigua de la versión 6.1.6 que venía dentro de la carpeta `Afterdav-main/`.

# 6.2.1 — Hotfix de rendimiento

- Performance: al hacer spam, la predicción revisa muchos menos peligros en cada tick simulado, sobre todo en niveles cargados de pinchos y sierras. La asistencia, los ticks y la precisión no cambian.
- Performance: VSync agresivo ya no repite en cada frame la lectura de su ajuste.
- Performance: en Android, VSync agresivo consulta la frecuencia de la pantalla con mucho menos trabajo, para evitar micro tirones periódicos.
- Performance: en Windows, cuando el sistema ignora VSync, la frecuencia del monitor ya no se consulta en cada frame.

# 6.2.0 — Nueva ayuda

Nuevo parche


- UI: la ayuda del botón ? es ahora una sección nativa del panel, con menú lateral, páginas por módulo y recreaciones de los controles.
- UI: al tocar un control de la imagen se resalta y se muestra su explicación; las flechas recorren todos los controles sin deslizar.
- UI: el ? del panel mini abre la misma ayuda.
- UI: acceso al recorrido guiado desde la ayuda.

# 6.2.0 — Correcciones de interfaz y configs

- Fix: los nombres y autores de CONFIGS aceptan ñ, vocales acentuadas, comas, guiones y puntuación habitual; el campo usa la fuente del mod y el límite cuenta caracteres, no bytes.
- Fix: el botón SÍ / NO de Orb Buffer ya no pisa su etiqueta.
- Fix: en Unlock FPS, el texto informativo ya no queda debajo de la casilla de FPS.
- UI: Liquid Glass con más transparencia, más desenfoque, bordes más marcados, y reflejo y sombra en los botones. El estilo clásico no cambia.
- UI: el botón ? se resalta con un color contrastado según el tema y un anillo animado (sin animación en modo patata).
- UI: el tutorial muestra recreaciones de botones, interruptores, barras y colores, y tiene un paso nuevo para Orb Buffer y Hazard.
- Fix: corregida una letra errónea en el tutorial en español.

# 6.2.0 — Interfaz y comunidad

- New: Dynamic Hazard Tracking se activa y desactiva con botones SÍ / NO.
- New: etapas fijas de Dynamic Tracking: tight, quick, steady, flow, deep, wide, max, ultra y raw (raw no predice). Reemplazan los controles de calidad, horizonte y auto refresco; los ajustes anteriores se convierten a la etapa equivalente.
- New: Orb Buffer usa los mismos botones SÍ / NO.
- New: CONFIGS tiene las pestañas Incluidas, Las tuyas y Comunidad.
- New: integración para publicar, probar, guardar, actualizar y borrar configuraciones de la comunidad sin cuenta. Conectada al servidor `https://afterdav-configs.davstudioconfigs.workers.dev`.
- New: las configuraciones guardan el estado y la etapa de Dynamic Tracking.
- UI: nuevo estilo de esquinas cortadas en paneles y botones, barra de pestañas con marca lateral y CONFIGS rediseñado.
- UI: el efecto cristal queda solo en las superficies grandes.
- Performance: los paneles y botones se dibujan con 6 vértices en lugar de curvas.
- Performance: los textos del panel solo se regeneran cuando cambian.
- Traducciones: corregidos textos en español del panel y de CONFIGS.
- Fix: corregido el error de compilación por usar `yesNoRect` antes de declararla.

# 6.2.0 — Hotfix de rendimiento y estabilidad

- Change: en DHT, el horizonte ahora es una barra de 30, 60, 120, 240 y 380 ticks; activar, calidad y auto refresco siguen como botones en la misma fila.
- Performance: DHT no consulta ni vacía el registro cuando está vacío.
- UI: los botones del panel crecen al presionarlos y vuelven suavemente al soltar.
- Fix: cada Stage custom guarda su propio valor de Orb Buffer y su estado on/off; los Stages fijos usan su valor de tabla. Antes un Stage custom cargaba sus ticks generales como valor de Orb Buffer.
- Change: Input Buffer / Tick Saver con hasta 10% más de presupuesto de búsqueda en los valores altos (no aplica en Potato Mode). El límite sigue en 380.
- Performance: la lista de retrasos de la búsqueda se reutiliza en lugar de crearse en cada clic.
- Performance: cambiar ticks de Orb Buffer ya no escribe en disco en cada paso de la barra.

# 6.2.0 — en desarrollo

## Dynamic Hazard Tracking, Stage
- New: fila Dynamic Hazard Tracking en la pestaña Stage: activar, calidad, horizonte y auto refresco, guardados entre sesiones. Funciona junto al Stage de ticks elegido.
- New: Light observa cada 2 ticks con 600 de alcance; Balanced cada tick con 900; Precise cada tick con 1200 y error máximo 1.5.
- New: horizonte de 30, 60, 120, 240 o 380 ticks; más allá se usa el comportamiento original.
- New: con auto refresco apagado, las posiciones se actualizan cada 8 ticks.
- Performance: con DHT apagado no se observa ni se predice y la búsqueda de peligros usa el alcance original.
- Change: versión 6.2.0.

## Dynamic Hazard Tracking, parte 2: integración con Tick Saver
- New: los peligros cercanos (240 atrás, 900 adelante) se observan una vez por tick real, fuera de la simulación.
- New: la simulación de Tick Saver evalúa los peligros en movimiento en su posición predicha; si la predicción no es fiable se conserva el comportamiento anterior. La planificación de ruta no usa DHT.
- New: la búsqueda de peligros se amplía para incluir los que pueden acercarse durante la simulación.
- Fix: DHT se vacía al entrar, salir o reiniciar un nivel.
- Note: capacidad de 384 objetos (compartida con peligros estáticos). Orb Buffer, Input Buffer y el límite de 380 ticks no se modifican.

## Dynamic Hazard Tracking, parte 1: motor
- New: módulo independiente `src/dht/dht.hpp`. Registra posiciones, estima velocidad y aceleración, detecta cambios de dirección y clasifica cada objeto como estático, lineal, curvo, oscilatorio o errático.
- New: predicción de hasta 380 ticks con estimación de error y marca de fiabilidad. Los ciclos periódicos se reproducen a partir del historial.
- Performance: memoria reservada una sola vez (192 objetos, unos 820 KB), sin asignaciones al observar, muestreo reducido de objetos estáticos y filtro por ventana alrededor del jugador.
- Note: el motor todavía no se llama desde el juego, así que Tick Saver, Input Buffer, Orb Buffer, las físicas y el límite de 380 ticks no cambian.
- Tests: `tests/dht_test.cpp` compilado y ejecutado en Linux x86_64 con g++ y clang++. El mod no se ha compilado con Geode ni probado en el juego (Android, Windows u otra plataforma).

# 6.1.6 — ESTABLE

## Wave spam performance patch
- Performance: The Wave save search no longer simulates the first safe delay a second time while choosing the save tick; the result already calculated in the same search is reused.
- Note: Prediction, tick limits, assist timings, input buffer and other gamemodes are not modified.

## Input Buffer fixes on Windows
- Fix: A queued press and the opposite input can no longer be delivered on the same tick; the second one now waits at least one tick, so a buffered click or wave direction change is not cancelled at once.
- Fix: A sub tick input still waiting to be delivered is now sent before a new input is processed, so their order is kept.
- Fix: Clearing the buffer (death, reset, stage change) now also discards the waiting sub tick input, which could otherwise fire later.
- Note: Android, macOS and iOS behaviour is unchanged. The 380 tick limit is unchanged.

Esta versión consolida todos los cambios publicados desde 6.1.6 hasta 6.1.8 bajo una única versión estable.

## Bismuth light
- New: LIGHT switch at the bottom of the Bismuth page (off by default, needs Bismuth on).
- New: LIGHT pauses the cocos actions of portals and collectibles and skips their shine effect.
- New: LIGHT hides a collected pickup at once and stops its pickup actions.
- New: LIGHT removes the portal, size and dual rings of the player.
- New: LIGHT draws one of each run of equal portals (same ID, rotation, scale and flip, within 300 x 90 units, no different portal of the same category in between) and one of each stack of equal pickups within 12 units. The next pickup of a stack is shown when the visible one is collected.
- New: hidden objects are not activated again, so they are not sent to the renderer. Hitboxes, activation and counters are not modified.
- Safety: grouped objects and teleport portals are never hidden. Secret coins and user coins are not touched.
- Change: the Bismuth page rows are 2 units shorter to fit the new switch.

## Corrección de compilación de 6.1.6 estable
- Build: Se corrigió la lambda de selección parcial de Bismuth para acceder a `cands`, que tiene almacenamiento estático, sin intentar capturarla. Esto elimina el error de compilación `cannot be captured because it does not have automatic storage duration` en los targets que compilan este archivo compartido.

## Correcciones y mejoras originales de 6.1.6
- Fix: A normal jump was swallowed while the orb buffer was on. A click on the ground with an orb inside the buffer window was held for the orb, so the cube kept running without jumping and only reached the orb when it fell onto it, too late to cross the obstacle. Before holding the click the assist now checks that a plain jump, with the delays of its own window, does not survive without the orb. If the plain jump survives, the click goes through the normal assist and the jump is made. The orb is still held when the jump alone would not survive.
- Fix: The orb buffer probe and the scan at the orb used the full reserve of work, up to 24 ms in one frame, which caused the stutter on click with many orbs. Both now use at most 5 ms of reserve per frame. A probe that runs out of time falls back to the orb position check, and a scan that runs out of time resumes on the next tick, as before.
- Build: The 380 tick limit, the sub tick precision and the 6.1.4 and 6.1.5 fixes are kept.

## Cambios integrados de 6.1.7
- New: Aggressive VSync, an independent switch next to the bismuth switch. It locks the swap interval to the screen refresh and removes the game frame cap so every refresh shows a new frame. It does not unlock fps, takes over from Unlock fps while on, and falls back to the screen refresh if the driver ignores vsync.
- New: Bismuth free textures frees unused textures when you leave a level.
- New: Bismuth steady ratio makes the auto ratio move one step at a time and only after a few slow samples in a row.
- New: Bismuth recheck rate chooses how often hidden objects are checked again (every 1, 2 or 4 frames). These options are behind the gear, next to aggressive mode.
- Change: Bismuth no longer has the BETA label.
- Change: Level loading reads the glow setting once per level instead of once per object.
- Build: Tick Saver, Input Buffer and Orb Buffer are untouched.
- Change: Bismuth remove duplicates finds exact copies by sorting a compact list instead of a hash map with one allocation per object, so level load makes far fewer allocations.
- Change: Changing only the aggressive strength or flags no longer repeats the duplicate scan; the duplicate result is kept while the level and the option do not change.
- Change: Aggressive mode no longer marks already hidden objects as changed on every reset, so the batch nodes redo less work.
- Change: Aggressive VSync on Android asks the system for the real screen refresh rate through JNI. It never requests a rate, it only uses it to detect an ignored vsync and to fall back to the real refresh rate instead of 60.
- New: Bismuth fast reset (off by default, behind the gear). On restart it only re-hides the discarded objects near the player and finishes the rest as the player gets close, and it stops pausing the schedulers again on every restart.
- Change: Remove duplicates frees its temporary lists before the aggressive scan, so the memory peak while a level starts is lower.
- New: Bismuth remove duplicates now also thins crowded decoration of any kind. Decoration is grouped in 45 unit cells, the biggest 8 are kept and only a third of the rest survives. Large decorations are always kept. Obstacles, hitboxes, triggers and orbs are never touched.
- Change: Hidden duplicates are re-hidden in a 1700 unit window instead of 2600, so the per tick pass walks fewer objects.
- Change: The orb buffer remembers a failed arm for the same tick and position, so spamming clicks on one tick no longer repeats the probe and the plain jump check. The time spent arming now counts against the per frame budget of the orb scan. The 380 tick limit is unchanged.
- New: Bismuth remove duplicates also thins decorations of the same kind, rotation, flip and layer that sit in the same 15 unit cell. About half are hidden (two out of three in crowded cells, three out of four in extreme ones), always keeping the biggest first. Unique decorations are kept. Obstacles are only removed when they are exact copies.
- Change: The duplicate scan walks the level objects once and sorts decoration cells instead of hashing every object twice. The result is kept across level resets, so changing the start position does not scan the level again.
- Fix: Dynamic resolution zoom on some devices. A stale or foreign GL viewport could be stored as the window viewport and the render target was sized from the frame instead of the real viewport. The captured viewport is now checked against the frame, a last good viewport is reused, and the target takes its size from the window viewport so the aspect ratio is kept.

## Cambios integrados de 6.1.8
- Performance: Bismuth's duplicate-classification pass now reuses its level-sized working buffers across rebuilds instead of repeatedly allocating and freeing the removed, live, hash, key, decoration and cluster arrays.
- Performance: the target-group set used during level classification now retains its hash buckets between rebuilds, avoiding repeated bucket allocation while clearing stale group IDs before each scan.
- Performance: the discarded-object pointer lookup now clears and repopulates its hash slots while retaining capacity between rebuilds, avoiding a fresh hash-table allocation for each level refresh.
- Performance: discarded-object adoption now reuses its position-sort buffers across rebuilds while preserving the existing fixed/moving ordering.
- Performance: clearing discarded-object state now retains the vector capacity for the next classification pass instead of releasing and reallocating it.
- Performance: render-target pool lookup and eviction now use constant-time swap removal; pool behavior and the two-target retention limit are unchanged.
- Performance: Bismuth aggressive-decoration collection now reuses its candidate, membership, drop-mark and fallback-index buffers between passes, reducing repeated heap allocations while retaining vector capacity.
- Performance: the aggressive-decoration fallback now uses partial selection with `std::nth_element` when only a subset of candidates is needed, avoiding a full sort of the entire fallback list. Selection keeps the existing area and original-order priority.
- Performance: the candidate buffer reserves against the actual pool size, avoiding repeated growth when a level contains more decorations than the previous half-pool estimate.
- Performance: Bismuth duplicate classification now stores each candidate signature once and reuses it during hash-collision verification, avoiding repeated position, rotation, scale and group reads for matching candidates.
- Performance: the render-target pool is capped at two retained targets to reduce graphics-memory retention when changing resolution or render modes.
- Fix: render-target dimensions are clamped against the device maximum texture size while preserving the requested aspect ratio, preventing oversized target allocations from silently disabling render scaling.
- Diagnostics: render-target creation logs now include the requested resolution percentage and allocated dimensions.
- Change: The hidden objects pass now scales its per-pass budget with the real time between passes. At 60 fps or below it is the same as before (384 on mobile, 1024 on PC). At higher frame rates it shrinks down to a quarter of that, so the cost per second stays constant instead of growing with the frame rate. It never exceeds the previous budget.
- Change: Once a hidden object has been seen shown again, the whole-window check runs at most once per 1/60 s of game time instead of on every pass. Below 60 fps it still runs on every pass, so the worst delay to hide a leaked object is the same as one frame at 60 fps. The rotating tail check keeps running on every pass.
- Change: Bismuth keeps its own frame counter, ticked in the draw hook, for its settings refresh. Each option query no longer reaches into the director to read the frame count.
- Change: The Bismuth report in the Geode log is now off by default and has its own switch in the Bismuth page (log report). It works with Bismuth on or off.
- Change: With the report off, the update, visibility, draw and frame hooks no longer read the clock to measure frames.
- Change: With Bismuth off, full, reused and forced frames are no longer counted.
- Change: After a restart the hidden objects pass checks the whole window for 30 passes instead of for the first 3400 units, then only new objects plus the fixed budget. It still goes back to the whole window if an object is shown again.
- Removed: The sharp player option. It was not connected to anything, so turning it on or off changed nothing. Its button is now the log report switch.
- Change: The Bismuth status line no longer counts the removed option.
- Fix: Bismuth no longer lowers the resolution on phones. Trim effects was forcing dynamic resolution down to 35%. Resolution now only changes if you set it yourself.
- Change: Draw Divide is off by default on phones, and it is turned off once if you already had it on. It adds an extra render pass on every full frame. You can turn it back on.
- Change: The Bismuth report in the Geode log now shows time per frame spent in update, visibility and draw, with Bismuth on or off.
- Change: With Bismuth off the draw hook no longer times each frame.
- Fix: The Bismuth status line says it draws every frame when Draw Divide is off.
- Change: Objects discarded by Bismuth (remove duplicates and aggressive mode) are blocked from activating while they are discarded, even if a trigger turns their group back on, so they do not re-enter the batch nodes. Instances are not destroyed.
- Change: The blocked objects are looked up in a compact hash table with one allocation, in constant time.
- Change: The hidden objects pass is incremental. It checks everything near the start position, then only the objects that just entered the window plus a fixed budget per pass (384 on mobile, 1024 on PC). If it finds an object shown again it goes back to checking the whole window for that level.
- Change: Discarded objects that belong to a group are kept in their own list and checked a fixed number per pass, because triggers can move them.
- Change: Discarded objects without a group are searched by a cached position list.
- Change: The level is no longer classified again on restart when the object count only changes slightly (up to 512), for example with practice checkpoints.
- Change: Aggressive deep mode only pauses objects that are running, instead of every discarded object on every restart.
- Change: Level load releases its temporary decoration lists earlier.
- Change: Level load sorts the discarded objects with one position read per object.
- Change: Bismuth re-reads its settings every 60 frames instead of every 20. Changes made from the mod menu still apply at once.
- Fix: Turning off remove duplicates or aggressive mode now restores the discarded objects with their original no touch, group, visibility and scheduler state. Before, they could stay disabled until you left the level.
- Fix: Changing the aggressive strength or flags, or the remove duplicates option, restores the objects before classifying again. Before, objects that were no longer discarded could stay disabled.
- Fix: Discarded objects are retained while they are listed, so the lists cannot point to destroyed or reused objects.
- Fix: Text objects and counter labels are never discarded. Two different texts in the same spot could be treated as duplicates.
- Change: With dynamic resolution on (Bismuth trim on phones turns it on), frames are drawn straight to the screen while the resolution is at 100% and no frame is going to be reused. Before, every one of those frames went through an extra render texture pass.
- Change: Draw Divide and frame extrapolation on the same path pause after 90 frames in a row where the camera or the player make reuse impossible, then tries again with a short probe. While paused at 100% resolution it skips the render texture.
- Fix: Discarded objects that belong to a group are checked again around the player near the start position, as well as in the fixed number per pass. Before, one that was shown again could stay visible for a while.
- Change: Bismuth remove duplicates now also removes exact copies of decoration that belongs to groups used by triggers, only when both copies have the same groups. Before, grouped copies were kept when a trigger targeted their group, and all of them in levels with spawn, random or sequence triggers. These copies are never thinned by the crowded decoration rules, and grouped obstacles are handled as before.
- New: On leaving a level the Geode log gets a short Bismuth report with average FPS, share of frames under 30 FPS, hidden objects, full and reused frames and why frames were not reused. It is written with Bismuth on or off, so both runs can be compared.
- Fix: On phones the full frame counter of the Bismuth status line always showed 0.
- Build: Tick Saver, Input Buffer and Orb Buffer are untouched.

- Build: versión consolidada 6.1.6 (estable).

# 6.1.5

- Fix: Lag spikes and screen stutter introduced in 6.1.4 are gone. The orb scan that looks for an orb ahead of an early click ran to its full 380 tick window on every click, also on clicks with no orb anywhere near. With the reserve of work added in 6.1.4 that full run could take tens of milliseconds, so ordinary jumps stalled the frame. The scan is now skipped when no orb and no teleport portal can be reached inside the window at the fastest speed and the dash speed in the game. A click that could not have found an orb gets the same answer as before and costs nothing.
- Fix: The reserve of work is shared inside a frame. The time already spent by assist searches in the current frame is taken off the reserve of the next search of that frame, which keeps at least a quarter of it. A click, the orb scan of the same tick and the next search no longer add up to one long frame.
- Change: The cap of the reserve of work went from 36 ms to 24 ms and the orb scan postpones its work inside a frame after one reserve instead of two. A search that is still running when the reserve ends is resumed on the next tick, as before.
- Change: The hazard index rebuild reads a cached list of the hazards of the level instead of walking every object of the level. The list is built once per level and is cleared with the other caches, so moving hazards no longer pay the full walk of a big level each time the index is rebuilt.
- Change: The orb list and the teleport portal list share one cache that is built once per level.
- Build: The 6.1.4 fixes are kept: orb detection with its own window and budget, the click that is never postponed when the search runs out of time, the cost sized by work and the 380 tick limit. The precision of the search is not changed.
- Build: Version is 6.1.5.

# 6.1.4

- Fix: The orb buffer scan before the orb ran with the budget of a plain click. The scan that looks for the orb ahead is called before the search window is known, so it used the smallest budget (7 ms at most) to simulate up to 380 ticks. In levels with many objects every simulated tick costs more, the scan ran out of time before reaching the orb, the orb was never found and the early click was not assisted. The scan now sets its own window and budget first, and it stops as soon as the first orb is touched instead of simulating the whole window.
- Fix: A search that ran out of time while the player was touching an orb postponed the click tick after tick. The contact with an orb lasts only a few ticks, so the press arrived after leaving it and the player died. If the search cannot decide in time the click is now pressed at once, as the player did it, and is never postponed.
- Fix: The scan for an orb that found nothing because it ran out of time no longer concludes that there is no orb. In that case the physics position of the orbs ahead is checked for every mode, not only for ufo and swing, and the click is held for the orb when one is within reach.
- Fix: The time of a search is sized by work and no longer by milliseconds. Every simulated tick is timed and the average cost is kept. Each click search reserves the time of about six full runs of its horizon at that cost, up to 36 ms, and never goes below it. Before, a fixed time was split between more expensive ticks in heavy levels, so fewer delays were tried, the search gave up (click left alone) and the assist failed exactly in the levels that need it most. Light levels keep the same time as before.
- Fix: Slow frames no longer cut the search. The reserve of work holds in the frames where a heavy level drops below the target frame rate, and the orb scan no longer postpones its work in a frame while it is inside that reserve.
- Fix: Building the hazard index inside a search no longer counts against the time of that search. The index is rebuilt when hazards move or the level changes, and in very big levels that rebuild alone could use the whole budget of the click.
- Change: The reserve of work applies to the cube, robot, spider, ufo, swing, ship and wave searches and to the orb buffer. The 380 tick limit of the assist, the precision of the picked tick and the sub tick refinement are not changed, and nothing is repeated or clicked automatically.
- New: Timing helpers for the average cost of a simulated tick and the reserve of work, with unit tests.
- Build: Version is 6.1.4.

# 6.1.3

- Fix: The prediction of a dual no longer lets one player hide a hazard from the other. A hazard that already touched the real icon on the first tick was marked as harmless for both ghost players, so a saw or spike that only grazed player 2 was ignored for player 1 too. Harmless hazards are now tracked per player and each ghost only uses its own real icon.
- Fix: The hazard index of the prediction follows hazards that move. It was built once and sorted by the starting x, so saws and spikes moved by move triggers (common in custom levels and layouts) could leave the search window and stop being checked. A slice of the index is now compared with the real positions every frame and the index is rebuilt, at most once every 12 frames, when a hazard drifted more than 150 units. The search window grew by the same margin.
- Fix: Open wave is assisted. The wave looked ahead only about 65 ticks, so when the free space was larger than that the plain click survived the whole horizon and the assist stepped aside, even if a saw, spike or ceiling was just beyond it. When the plain click survives the horizon the wave now looks up to three times further, inside half of the click time budget, and uses that longer horizon for the search if the click dies there. If that extra look runs out of time the click is left as before.
- Change: The hazard checks of the prediction, the harmless hazard set and the hazard index share one key per player, so they cannot disagree in a dual.
- Change: Bismuth remove duplicates builds its table with 64 bit hashes instead of the whole key, verifies the key only when two hashes match, and reserves a bounded amount of memory, so it uses much less memory and time on big levels. The cheap checks of every object run before the slow type check.
- Change: Bismuth keeps the removed duplicates hidden only around the player (2600 units) instead of walking the whole list every other frame. The list is sorted once when it is built.
- Change: The menu check of the frame reuse (pause, end level and alert layers) is cached for 4 frames and is refreshed at once when the scene or the level layer gets or loses a child. Before, every reused frame cast every child of the scene to find a menu.
- New: Timing helpers for press windows, a click duplicate guard and adaptive teleport detection.
- New: The exact moment of a click inside a tick is captured from the time of the split physics steps instead of the player position. The tick clock adds the length of every sub step in double precision, so the position of a click is kept to 1/1024 of a tick and no longer depends on the float precision of the player position at large x. The old position estimate is only used when the click arrives inside a physics update.
- New: Sub tick presses. When Click Between Frames is loaded, or sub steps were seen, a press that has a window smaller than two ticks is refined in fractions of a tick. The prediction bisects both edges of the safe window down to 1/128 of a tick, presses in the middle of it and verifies the result before saving it. Wide windows keep the whole tick pick and only pay two extra checks.
- New: The press is executed where it was predicted. The physics update of the player is split at the predicted fraction, the click is sent and the rest of the update runs. The simulation does exactly the same split on the ghost player, so the prediction and the real press share the same timing.
- New: The orb buffer looks for a sub tick press when no whole tick survives. It probes the fractions around the closest tick, finds both edges of the window, presses in the middle and keeps the fraction while it waits for the orb.
- Fix: A tick split in two by Click Between Frames is counted as one tick. Splits in any number of parts are accumulated until the tick is complete, and pieces that do not belong together are still counted as separate ticks at uneven frame rates.
- Fix: Ticks are no longer lost at very high or uneven frame rates. A physics update counts as a tick unless it is clearly a sub step (shorter than 60% of the tick).
- Fix: The tick length estimator is fed with whole ticks only, so frequent clicks no longer pull the estimated tick length down. It uses the median of the last 7 updates.
- Change: Teleport detection learns the normal movement of each axis, uses the vertical speed of the player and reacts to teleport portals, for player 1 and for player 2 in a dual. After a teleport the orb wait, the orb scan, the last pressed orb and the path assist anchor are dropped and the mid tick click position is ignored for 2 ticks.
- Change: A dual is judged player by player, with its own landing check, ground and air counters and mode flags for each player. The click is still shared, so a dual press is delivered on a whole tick. Dual with a flying player and a ground player uses the ground horizon.
- Change: The orb buffer no longer shuts off in a dual where one player is a ship or a wave and the other is not. When the orb scan finds a safe tick that has to wait it presses on the middle of the safe run, a second press on the same orb within 3 ticks is ignored, the orb list is built when the level warms up and the orb search time grows with the frame time (up to 8 ms below 15 fps).
- Change: The second click save also works in ufo, swing and spider when their smart option is on.
- Change: Sub tick refinement has its own time budget, only runs when the plain search found a narrow window and is skipped in duals.
- Build: Unit tests for the tick clock, the tick estimator, the sub step rule, the fraction rounding, the window edge search, tick picking, the duplicate guard, the mid tick fraction check and the adaptive teleport detector.
- Build: Version is 6.1.3.

# 6.1.2

- Change: The particle table reserves its capacity once so it does not rehash during gameplay.
- Build: Version is 6.1.2.

# 6.1.1

- Change: Present cost is measured in the director draw hook as the time of the frame that is not scene drawing.
- Change: Reused frames draw the full screen quad with blending disabled and restore it at the end of the pass; the GL state cache is only used inside a pass and is invalidated on stale, background, abort and release.
- Change: The player check of reused frames no longer computes the patch radius.
- Build: Version is 6.1.1.

# 6.1.0

- Change: Reused frames skip redundant OpenGL state setup (program, buffer, texture, blend, vertex attributes) inside a presentation pass.
- Change: Auto ratio now accounts for presentation cost, cost jitter and the rate of forced full frames.
- New: Lightweight diagnostics for full frames, reused frames, logic and draw cost, and reasons for forced full frames.
- Build: Version is 6.1.0.

# 6.0.7

- Change: Shadow Mode is now a real layout and not a filter. Before, every batch of sprites was drawn with a black shader that was swapped in and out on every draw call and the screen was cleared on every frame, so the decorations still existed on top of the layout and cost frames.
- Change: When Shadow Mode turns on, the level is rebuilt once. The black shader is set once on the object, ground and block sprites and stays there, the decorations are hidden, and a white backdrop layer is added behind the level. Nothing is swapped per draw call anymore and the white clear and the screen size queries on every frame are gone.
- Change: Turning Shadow Mode off puts back the original shaders, blend modes, background, middleground and decorations in one step.
- Fix: The wave trail is visible in Shadow Mode. It used an additive blend that disappears on a white background, so it is now drawn with a normal blend while Shadow Mode is on and gets its own blend back when you turn it off.
- Change: The visibility check of decorations and solid blocks runs every 8 frames around the camera instead of every frame, and the sprite sweep only happens once when the mode turns on or the level restarts.
- Change: The help and the setting description of Shadow Mode explain that it is a real layout.
- Change: Smoother assist on phones. The prediction budget per click is capped by frame time on Android and iOS and shrinks by what the assist already spent this frame, so heavy searches no longer cause screen stutter. Slow phones get a click delay instead of a frame drop. (6.0.7 lag)
- Fix: Dual mode portals, gravity portals and orbs are now tracked per player in the prediction, so both icons can use the same object.
- Change: The prediction clears its work sets only when they hold something and skips empty collision logs.
- Build: Help timing, delays, stages, spam assist and path assist are exactly the same as 6.0.6.
- Build: Version is 6.0.7.

# 6.0.6

- New: Bismuth on phones can reuse up to 23 of every 24 frames instead of drawing them. The draw ratio goes from 12x up to 24x and phones now start at 8x instead of 4x. The first launch of this version re-applies the phone defaults once.
- Change: Auto ratio on phones aims higher and climbs faster. It now moves toward the wanted ratio in big steps instead of one step at a time, and it divides harder because it only counts 35% of the game logic time as room.
- Change: The reused frames of Bismuth tolerate more movement. The icon may move up to 48 units and the camera up to 30% of the screen between drawn frames before a full frame is forced, and the settle time after a mode change goes from 20 to 6 frames. Before, phones fell back to full frames far too often.
- Change: Bismuth no longer pauses the reused frames when they cost almost as much as a full frame. The limit goes from 80% to 95% of a full frame and it needs 240 slow frames in a row instead of 90 before it pauses.
- Change: The reused frame is drawn with less work for the GPU driver. The shader values that did not change are not sent again, the screen size and the scissor box are read from a cache instead of asking the driver on every frame, and the blur and scaling pass keeps its state between frames.
- Change: Trim effects on phones now lowers the dynamic resolution down to 35% instead of 45% and keeps 45% of the particles instead of 60%. Thin particles keeps 40% instead of 50% and hard culling freezes particles from 120 units outside the screen instead of 150.
- Change: Unlock fps on Android sets the swap interval once and refreshes it every 60 frames instead of on every frame in extreme mode, which saves a driver call per frame at very high rates.
- Change: The help of the fps tab says draw ratio goes from 2x to 24x and explains the phone improvements.
- Build: The mod is built without stack protector checks, which saves a little work in every function.
- Build: Help timing, delays, stages, spam assist and path assist are exactly the same as 6.0.5.
- Build: Version is 6.0.6.

# 6.0.5

- Fix: Shadow Mode shows every obstacle. Some blocks and hazards stayed white because their layer blends by adding color, and black added to white changes nothing. Every layer and sprite of the level is now drawn with a fixed blend, so those obstacles come out black.
- Fix: Shadow Mode also forces slopes and breakable blocks to be visible, finds the level layers deeper in the node tree and draws loose object sprites with the black shader.
- New: Bismuth is tuned for phones. On Android and iOS the first launch of this version turns on duplicates removal, no glow, auto ratio, thin particles, freeze far particles, trim effects and hard culling, and the draw ratio starts at 4. Sharp player stays off. Reset brings these defaults back.
- Change: Trim effects now works. On phones it enables dynamic resolution while Bismuth is on, so the render resolution drops only while the game is slow and comes back when it is fast, and it thins the particles.
- Change: Hard culling now works. It pauses the particles outside the screen and up to 150 units around it.
- Change: Auto ratio help is corrected. On phones it measures a full frame against a reused frame.
- Build: Version is 6.0.5.

# 6.0.4

- Fix: Shadow Mode keeps every decoration hidden. The layout is re-applied each frame only around the camera, so the game can no longer show big black decorations again and cover the whole screen.
- Fix: Shadow Mode forces every solid block and hazard to be visible, including saws and spikes that the level hides or that were missing at the start.
- Fix: Shadow Mode lag. Which nodes are drawn with the black shader is now remembered instead of walking the node tree on every draw, the level is no longer swept object by object when the mode is turned on, and the white background no longer reads extra GL state each frame.
- Build: Version is 6.0.4.

# 6.0.3

- Fix: Shadow Mode no longer shows a black screen. Decoration objects are no longer drawn, because big black decorations covered the whole screen.
- Change: Shadow Mode now shows only the layout: every object with a hitbox, portals, pads and orbs in pure black over a pure white background, with no decoration.
- Fix: The white background of Shadow Mode is painted straight into the frame, so it stays steady with Bismuth and draw divide.
- Build: Version is 6.0.3.

# 6.0.2

- Fix: The cropped bubble around the icon is gone. Draw Divide on Android and iOS no longer redraws a box around the player, and a full frame is drawn sooner when the icon moves, so nothing looks cut out in any vehicle. Sharp player is off by default.
- Fix: Bismuth no longer shows a bubble when the player goes into a ship, ufo, ball, wave, robot, spider or swing part, or changes size. On Android and iOS those frames are drawn fully and the screen settles for a few frames before dividing again.
- Fix: Draw Divide on Android and iOS no longer makes heavy levels like Society worse. It measures if the reused frames are really cheaper than a full frame. When they are not, it pauses itself for a few seconds and tries again later.
- Fix: Draw Divide on Android and iOS no longer draws every frame to a texture while the game is fast. With only when slow on, the extra buffer is only used while the game is really slow.
- Fix: Remove duplicates works in many more levels. Objects in groups are now removed too when no trigger uses their groups, and levels with spawn, random or sequence triggers keep the old safe behavior. Duplicates with a different color are no longer removed.
- Fix: Remove duplicates keeps the duplicates hidden when the game shows objects again while you move through the level.
- Change: Uncap loop is on by default in Bismuth, so turning Bismuth on unlocks the frame rate to the maximum without turning on unlock fps.
- Change: Unlock fps and its limits work while Bismuth is on. Choosing a limit in the gear menu uses that limit instead of the maximum, with no need to turn Bismuth off.
- Change: The unlock fps limit now goes up to 2000 and the extreme mode uses 2000 fps instead of 1000.
- New: Shadow Mode in the simple mode page. It draws the level as solid black silhouettes on a pure white background. It is off by default and shows a warning when you turn it on: beating levels with it on is not allowed.
- New: Shadow Mode does not change any object, color or trigger. Level objects and the ground are drawn with a black shader and the background is covered in white, so turning it off brings everything back at once without restarting the level. Particles are hidden while it is on.
- Change: The help of the fps tab is rewritten with a title for each part, a blank line between them and colors. It now explains Bismuth and every one of its options, Shadow Mode and Boost.
- Change: More space between the tiles of the simple mode and bismuth pages.
- Change: The draw ratio of Bismuth goes up to 12x.
- Fix: Spanish names. Wave is always called wave and every vehicle keeps its english name. The ship is called nave. Spider is no longer called araña and the wave trail is no longer called onda or dardo.
- New: FPS locker. In the gear of the boost page there is now a box where you type any frame limit from 10 to 99999 (up to 5 digits). It applies when you stop typing. The presets and extreme mode stay.
- New: Bismuth gets four options with their own button and their explanation in the ? help: No glow, Auto ratio, Thin particles and Freeze far particles.
- Change: The loop of the game is no longer capped at 2000 turns per second while the fps are unlocked, so draw divide can pass 1000 fps on PC. The limit of unlock fps goes up to 99999.
- Change: Draw divide does less work on the turns it skips: the settings are read once every 64 turns and the scheduler hook does no extra work inside a skipped turn.
- Fix: Remove duplicates kept pointers to objects of the previous level and could write on freed memory when a new level reused the same address. The list is now cleared when a level starts and when it is left.
- Fix: The scaling pass of the fps module and the blur pass no longer leave vertex data on the stack bound after drawing.
- Change: Auto ratio now works on Android and iOS. It measures a full frame against a reused frame and picks the draw ratio from that. On PC it aims for drawing to take about half as long as the game logic, so it divides harder than before and reaches more fps.
- Fix: Remove duplicates forgets its list when the level layer is destroyed, not only when a level starts or is left, so it can never touch an object that was already freed.
- Fix: Unlock fps on Android no longer restores a wrong frame interval after cool mode was active.
- New: Shadow Mode writes one line in the log after 3 seconds of a level saying if the ground went through the black shader on that device.
- Change: Help timing, delays, stages, spam assist and path assist are exactly the same as 6.0.0.
- Build: Version is 6.0.2.

# 6.0.0

- New: Bismuth (beta) in the FPS tab, next to simple mode. It is off by default and every option can be turned on or off on its own.
- New: Draw Divide, based on draw-divide by qimiko (MIT license, see THIRD_PARTY_NOTICES.md). On Windows and macOS the game loop runs the logic and the input on every turn and only draws every 2 to 8 turns, with no drawing and no buffer swap in between. On Android and iOS the frames in between show the last drawn frame moved with the camera, so every presented frame is valid.
- New: Bismuth options for only dividing when the game is slow, uncapping the game loop, trimming effects, hard culling of what is outside the screen and a sharp player area on the frames that are not fully drawn.
- New: Remove duplicates (beta). When a level starts, identical solid blocks, hazards and decorations stacked in the same position, rotation, scale and layer are reduced to a single one, glows included. Only the top one stays. Triggers, orbs, portals and objects in groups are never touched.
- New: Draw ratio buttons and a reset button in the Bismuth page.
- Fix: The tiny stutters and screen jumps while the assist helps are gone. The time the assist spends is now taken out of the next frame step on every frame it appears, and given back slowly, so the click is the one that gets a tiny delay and the screen stays smooth.
- Fix: On Android and iOS the progress bar and the percentage no longer move with the camera on the frames that are not fully drawn. They are copied in place, so the top of the screen stays still.
- Fix: On Android and iOS a frame is fully drawn again when the camera zooms or rotates, so a trigger can no longer make the picture jump on the frames in between.
- Fix: Dynamic resolution keeps the buffers of the last sizes it used instead of creating a new one on every step, so changing the resolution no longer freezes the game for a moment.
- Change: With only when slow on, Draw Divide measures how long a full frame and a reused frame take and picks the ratio by itself, between 2x and the one you chose, so heavy parts divide more and light parts divide less.
- Change: The panel shows AfterDav 6.0.
- Change: Help timing, delays, stages, spam assist and path assist are exactly the same as 5.5.8.
- Build: Version is 6.0.0.

# 5.5.8

- Fix: The screen now moves at the same pace whether the assist is helping or not. The frame time correction from 5.5.7 only touches rare big spikes now, so normal clicks and saves never change the speed of the screen.
- Fix: Input buffer and orb buffer work correctly when the speed changes suddenly, like a speed portal.
- Fix: The hitch when the speed changes is gone. The tick offset uses the live player speed and the extra search at a speed change is shorter.
- Change: Help timing, delays, stages, spam assist and path assist are exactly the same as 5.5.7.
- Build: Version is 5.5.8.

# 5.5.7

- Fix: Dynamic resolution now reacts when the game is only slightly under its frame rate limit instead of waiting for a big drop, so it really lowers the resolution and gives fps.
- Fix: Dynamic resolution no longer jumps back to full resolution when it reaches its floor.
- Change: Dynamic resolution drops faster and recovers at the same careful pace.
- Performance: On Android and iOS a resolution of 60% or lower draws into a lighter 16 bit buffer by itself, and mixed render mode uses a single pass at 50% or lower.
- Performance: Lite mode now also optimizes heavy levels from the start. It draws fewer particle systems, freezes the ones far outside the screen, thins their density, refreshes particles and the progress bar less often and defers effects while a level loads or restarts.
- Fix: The stutter and the screen jump when the assist saves a click or the orb buffer waits for an orb are gone. The time spent searching is taken out of the next frame step, so there is a tiny click delay instead of a hitch.
- Performance: The assist no longer builds log text when logs are disabled.
- Change: Help timing, delays, stages, spam assist and path assist are exactly the same as 5.5.6.
- Build: Version is 5.5.7.

# 5.5.6

- Fix: Dynamic resolution no longer zooms the screen when it lowers the resolution, on any device.
- Change: Dynamic resolution now resizes the render target itself instead of drawing into a part of a bigger one, so the picture is always shown at the right scale like the fixed resolution setting.
- Change: The same resolution steps, floor and timing are used, only the way the lower resolution is drawn changed.
- Build: Version is 5.5.6.

# 5.5.5

- New: Unlock FPS is out of beta and now also works on Windows and Mac, besides Android and iOS.
- Change: Unlock FPS turns vsync off on PC and Mac and restores your previous values when you turn it off.
- Performance: Lite, Boost, Simple and FPS modules read their settings once every 30 frames instead of every 30 calls, so they use much less time per frame.
- Performance: Unlock FPS and performance protection settings are cached, and click sounds only load the pack you selected.
- Change: Path assist is far more precise at low and normal CPS. It plans around your CPS limit, looks further ahead when the limit is low and reacts earlier.
- Change: Path assist may tap slightly faster than your CPS only when it is about to crash.
- New: Four new click sound packs: Deep Pulse, Crisp Pulse, Soft Pulse and Wood Pulse.
- Change: The "new click" sound is now called Pulse and sits with the other packs instead of having its own highlighted button.
- Build: Version is 5.5.5.

# 5.5.4

- Change: Extreme and Strong configs no longer hide the background, ground, middleground or wave trail.
- Fix: Configs window buttons no longer show a stray white spike.
- Change: Extreme uses 380 ticks.
- Credits: Added Myzix_ig - Helper, gives good ideas.
- Build: Version is 5.5.4.

# 5.5.3

- New: Configs button in the stage tab, next to Custom.
- New: Five included configs: Extreme, Strong, Balanced, Soft and Minimal. Each one sets the stage, orb buffer, ticks per mode, spam assist, path assist, FPS options and related settings.
- New: Save up to 10 configs of your own with your current settings, and delete them when you want.
- New: The Configs window uses the glass style with open, close and page animations. Potato mode turns them off.
- Build: Version is 5.5.3.

# 5.5.2

- Fix: The orb buffer value can no longer be changed while a built in stage is selected. It now uses the value of the stage and looks the same as the other locked values.
- Change: To set your own orb buffer value, use a custom stage. Turning the orb buffer on or off still works in every stage.
- Build: Version is 5.5.2.

# 5.5.1

- Change: The Versions window was redesigned: a timeline list, a highlighted installed version and a softer download button on it.
- New: The Versions window now has open and close animations, rows that slide in on each page and an animated loading indicator. Potato mode turns them off.
- Performance: Extra compiler and linker optimizations for every module. Input buffer, orb buffer, path assist and spam assist code, timing and help were not changed.
- Size: Images were compressed again without any loss, so the project is lighter.
- Build: Version is 5.5.1.

# 5.4.5

- Change: Support contact is now DavStudio on Discord.
- Build: Version is 5.4.5.

# 5.4.4

- Change: The input buffer engine is now exactly the one from 4.6.2: search, click interception, queue and delivery. The previous engine was removed completely, to fix the bug when spamming with the buffer on.
- Change: The delay limit is back to 380 ticks (it was 480). The orb buffer limit is 380 again.
- Removed: Deferred save and its settings, the wave spam window and the own prediction for queued wave taps.
- Removed: The stage look ahead, ship delay and work per click settings. They use the 4.6.2 values again.
- Change: Spam assist sends its clicks directly again, like in 4.6.2.
- Change: Credits now only show Dav and Ale.
- Build: Version is 5.4.4.

# 5.4.3

- Performance: When the game is already running slow, the prediction time limit goes down on its own, for every mode. Before it kept asking for up to 12 ms per frame while waiting in wave, which made a slow PC lag even more.
- Performance: A wave prediction no longer gets 40 ms of its own while a click is waiting for its safe tick. It uses the normal limit, and the limit shrinks when the frame is slow.
- Performance: Potato mode also limits the time of the waiting check.
- Fix: A wave tap made while another tap is still waiting no longer erases the first one. The first tap is delivered, then the new one is predicted on its own. Before, one of the two taps never reached the game.
- Build: Version is 5.4.3.

# 5.4.2

- Fix: In wave, when no tick is fully safe, the buffered click is now pressed on the tick that survives the longest. Before, it waited until the wave was about to die and pressed then, so it always crashed.
- Build: Version is 5.4.2.

# 5.4.1

- Change: The deferred save log now says why a wave click was delivered: no safe tick found, the wave was about to die, you clicked again, or you died while waiting. It also counts the ticks it had no time to check.
- Build: Version is 5.4.1.

# 5.4.0

- Fix: A wave tap that you make early now waits for its safe tick up to the full Input Buffer. Before, the wait ended about 6 ticks after you let go, even when you were not spamming, so the click went out raw and crashed.
- Fix: A wave click that waited for its safe tick keeps the hold you really made. Before, the release was cut to 8 ticks, so the wave only moved a pixel before letting go.
- Fix: With deferred save on, the wave click is no longer squeezed to 10 ms when the buffer is above 120 ticks. If the first prediction still runs out of time, the click is held for the deferred save instead of being sent raw.
- Change: The short spam wait (deferred save while spamming) only applies while you are really spamming.
- Build: Version is 5.4.0.

# 5.3.9

- Fix: While you spam in wave, a click or release can wait at most about three quarters of the time between your own clicks, so it is always delivered before your next click.
- Build: Version is 5.3.9.

# 5.3.8

- Fix: The Input Buffer helps in wave while you spam, for presses and releases, in narrow places too. It no longer sends spam clicks through unchecked.
- Change: While you spam in wave, a click or release can wait at most the spam window (at least 12 ticks), so it never holds the wave for long.
- Build: Version is 5.3.8.

# 5.3.7

- Fix: Wave clicks and releases are no longer held for a long time while you spam, which made the wave fly up and crash.
- Fix: Wave spam goes back to the short spam save, and it now looks further ahead and can wait a little longer when a click would crash.
- Fix: A wave click that arrives while another click is waiting looks for a safe moment within a short window, and is left alone if there is none.
- Build: Version is 5.3.7.

# 5.3.6

- Fix: In wave, a click or release that arrives while another click is waiting now gets its own prediction, so the Input Buffer works in narrow wave spam.
- Build: Version is 5.3.6.

# 5.3.5

- Fix: Wave spam clicks and releases are checked by the Input Buffer like every other wave input.
- Build: Version is 5.3.5.

# 5.3.4

- Fix: The Input Buffer keeps fixing early clicks while you spam. Fast clicks are no longer passed through raw.
- Fix: Spam Assist clicks go through the Input Buffer.
- Build: Version is 5.3.4.

# 5.3.3

- Fix: The Input Buffer works in wave again, for presses and releases. 5.3.2 limited it too much.
- Note: While you spam in wave, the short "deferred save while spamming (ticks)" limit still applies.
- Build: Version is 5.3.3.

# 5.3.2

- Fix: In wave, a click now goes through instantly unless clicking right away would crash almost at once. This includes the first clicks of a spam.
- Fix: In wave, releases are always instant.
- Change: Turning "deferred save" off now sends every wave click directly.
- Build: Version is 5.3.2.

# 5.3.1

- Fix: Spamming in the wave no longer holds your clicks for the whole stage delay, which made the wave fly up and crash.
- Fix: Releases go through instantly while you spam in the wave.
- Fix: A click you already released no longer waits for the full delay.
- New: "deferred save" setting to turn the held click search on or off.
- New: "deferred save (max ticks)" setting. 0 uses the ticks of your stage.
- New: "deferred save while spamming (ticks)" setting. The buffer helps your spam by waiting only this long when an early click would crash.
- Build: Version is 5.3.1.

# 5.3.0

- Fix: Spamming in the wave works again. The Input Buffer in wave used to need 18 fast inputs, each closer than 8 ticks, before it stepped aside. A real spam never reaches that, so every tap started its own held search and the held presses never moved the wave. The wave now uses the same rule as every other mode: three fast inputs, each closer than the spam gap (16 ticks), and the buffer hands the click straight to the game.
- Fix: A press that was being held while you spam is delivered the moment the spam is recognised, instead of being dropped.
- Change: The maximum of custom stages and the buffer goes back to 480 ticks (2000 ms).
- Note: Only the Input Buffer in wave changed. Spam Assist, Path Assist and the other modes are unchanged.
- Build: Version is 5.3.0.

# 5.1.9

- Fix: Fast spamming no longer gets stuck in the stage buffer. When you spam at 10 clicks per second or more, your clicks go through as you press them, in every mode, even with Spam Assist and Path Assist off and with low or high stage delays.
- Fix: A click that was waiting for a safe tick is delivered when you start spamming, instead of being dropped.
- Fix: Spam Assist in wave now holds its level. It no longer drifts upward while it keeps the wave straight.
- Note: Tick Assist, Path Assist and the stage delays are unchanged for normal clicks.
- Build: Version is 5.1.9.

# 5.1.8

- Fix: When a long stage delay cannot be searched at click time, cube, ball, ufo, robot, spider and swing now keep checking tick by tick up to the limit, like wave and ship.
- Fix: High stage delays no longer make each ground or ufo simulation up to 1248 ticks long, which made the click be left alone.
- Note: The delay is a maximum. The click is sent on the first safe tick.
- Build: Version is 5.1.8.

# 5.1.7

- Fix: Input Buffer in wave now checks for a safe moment on every tick while it waits, for presses and releases, instead of trying to predict the whole delay at click time.
- Fix: High stage delays in wave no longer make each simulation so long that the click is left alone.
- Fix: If waiting is about to hit a saw or spike, the buffered input is sent right away.
- Note: The buffer can use more CPU while it is waiting.
- Build: Version is 5.1.7.

# 5.1.6

- Performance: Spike and saw checks in the prediction skip far objects early (less CPU in heavy sections).
- Performance: Path Assist runs fewer simulations in dangerous moments.
- Fix: Path Assist can compare routes in tight spike and saw passages in wave, ship, ufo and swing.
- Change: Custom stages and orb buffer go up to 1200 ticks (5000 ms), with warnings.
- New: "stage help" settings: ground look ahead, wave look ahead, ship max delay and max work per click.
- Size: Sounds are now lossless FLAC and images are recompressed (smaller download).
- Build: Unused code is removed from the Android binary. Version is 5.1.6.

# 5.1.5

- Fix: Saws use their full round hitbox in the prediction, even when it is bigger than their object box.
- Fix: Input Buffer in wave no longer holds a click for a long time when no safe delay exists.
- Fix: A quick tap made while the buffer is still waiting for a safe tick is no longer lost.
- Change: In wave, a click only counts as safe if there is at least 12 ticks to react before turning.
- Build: Version is 5.1.5.

# 5.1.4

- Fix: Input Buffer now detects saws and spikes by itself, so saws are no longer invisible to the prediction.
- Fix: Input Buffer in wave can delay a deadly click up to 96 ticks and uses the safest delay when none is perfect.
- Note: Heavy saw sections can lag more while the buffer searches.
- Build: Version is 5.1.4.

# 5.1.3

- Fix: Input Buffer in wave can delay a click that would die up to 48 ticks, even when the stage delay is lower.
- Fix: Input Buffer in wave only accepts a delay that really gets past the next saw or spike.
- Build: Version is 5.1.3.

# 5.1.2

- Fix: Input Buffer and Path Assist now use the full icon hitbox against spikes and saws in wave, ship, ufo and swing.
- Change: Path Assist returns to the 5.0.9 planner, because 5.1.0 and 5.1.1 clicked less and were less precise.
- Build: Version is 5.1.2.

# 5.1.1

- Fix: Path Assist now plans routes with many turns or taps in ship, ufo, swing and wave.
- Fix: Path Assist in ufo no longer treats landing on a block as a safe route.
- Fix: Input Buffer in wave searches several turns ahead, so it works in spike and saw sections.
- Performance: Path Assist reuses a safe route and rechecks it every few ticks, which lowers lag while it clicks.
- Improved: Path Assist starts at 8 cps and ufo and swing are on by default for new installs.
- Build: Version is 5.1.1.

# 5.1.0

- Fix: Path Assist in ufo and swing now plans when to tap, including waiting and follow up taps.
- Fix: Path Assist in ship and wave tests pulsing patterns and checks more often, so it is more precise in tight parts.
- Fix: Holding from the start of a level or a respawn with Path Assist on no longer starts a spam.
- Fix: Input Buffer uses the real size of scaled saws and checks spikes in cube, ball, robot and spider.
- Fix: Input Buffer retries with more time in levels full of spikes and saws instead of dropping the help.
- Build: Version is 5.1.0.

# 5.0.9

- Fix: Click Assist now sees spikes, saws and every other red hitbox in wave, ship, ufo and swing at any size. Hazards close to the icon were being ignored while the icon overlapped them, so only blue hitboxes were helped.
- Fix: Stages up to max (380 ticks) no longer die on early clicks in wave and ship. When the search runs out of time before reaching the safe tick, the click is held and checked every tick instead of being let through.
- Performance: Big delay windows in wave and ship use a smaller first search, so the frame no longer stalls and the screen no longer jumps forward after a click. The help window is the same.
- Performance: Path Assist halves its planning time on a frame that already ran long, so it does not pile lag on top of lag.
- Build: Version is 5.0.9.

# 5.0.8

- Fix: Click Assist keeps a small safety gap from spikes and saws in wave, ship, ufo and swing, so it no longer plans paths that graze them.
- Fix: Click Assist in wave stays on during fast spam through dense spike and saw sections.
- Performance: The planner is warmed up right after a level starts, which removes the lag on the first click.
- Build: Version is 5.0.8.

# 5.0.7

- Fix: Input Buffer now treats spikes, saws and other red hitboxes as deadly when it plans, including round ones.
- Improved: Path Assist pages 2 and 3 now show a card for every option with its state and a short explanation.
- Improved: Each Path Assist page has clearer descriptions in the bottom box.
- Fix: The panel no longer shows the game through its cards, so text is readable.
- Build: Version is 5.0.7.

# 5.0.6

- Fix: Input Buffer in wave now accepts early clicks that need a long delay when they survive longer than clicking right away.
- Improved: Wave search looks further past long delays.
- Build: Version is 5.0.6.

# 5.0.5

- Fix: Path Assist now starts when you enter a supported mode through a portal while you were already clicking.
- Performance: Preload warms up the planner at level start to reduce the stutter on the first click.
- New: Third options page with portal start, preload, max precision, never give up, react early, portal clicks, portal wait, retry after and turn pause.
- Build: Version is 5.0.5.

# 5.0.4

- Panel: The Path Assist tab is now translated to Spanish.
- Fix: Overlapping text in the Path Assist tab.
- Help: The ? button now explains every Path Assist option.
- Build: Version is 5.0.4.

# 5.0.3

- Panel: Every Path Assist option is now in its tab. Tap the info box to switch between the two pages.
- Build: Version is 5.0.3.

# 5.0.2

- Precision: Ship looks further ahead and predicts its momentum, to stop it shooting upward when the assist takes over.
- Precision: Tight corridors need a smaller gain before turning.
- New: Path Assist takes orbs into account.
- New: Settings for wave and ship sight, extra wall space, stay level range and orbs.
- Panel: Removed the remaining highlight of the Path Assist tab.
- Build: Version is 5.0.2.

# 5.0.1

- Performance: Path Assist planning time is now a limit per frame instead of per tick, which was the main cause of lag while it was active.
- New: Light Mode plans half as often when there is no danger.
- Precision: Path Assist now keeps real space from walls and spikes. Wall Space (close, normal, far) sets how much.
- Fix: Mode portals no longer count the road ahead as safe. Path Assist keeps planning through them and reads speed portals.
- New: Stay Level reduces drifting far up or down on open road.
- Panel: Removed the highlighted look of the Path Assist tab.
- Settings: Clearer names and descriptions for Path Assist options.
- Build: Version is 5.0.1.

# 5.0.0

- New: Path Assist tab in the panel, right below Versions. It has its own highlighted look so it stands out from the other tabs.
- New: Path Assist reads the road ahead with the same ghost physics the buffers use and steers through curves and narrow corridors while you spam. It never moves you through objects.
- New: Works in Wave, Ship, UFO and Swing Copter. Each mode has its own on/off switch and its own max CPS, from 5 to 150.
- New: Human Tremble. Adds small random delays before a turn and tiny shakes while the road is clear, so the movement looks less robotic. It only acts when there is room and never close to a wall.
- New: Tremble Amount (0 to 100%) and Reaction Jitter (0 to 8 ticks) tune how strong the human look is.
- New: Look Ahead (1 to 10) sets how far Path Assist plans. Wall Distance (close, normal, far) sets how early it turns. Extra Safe looks 25% further ahead. Quick Start takes over after 2 clicks.
- Improved: Ship and Swing Copter can now click much faster. The old limits (about 60 CPS in Ship and 40 CPS in UFO and Swing) are now the default max CPS and can be raised up to 150 per mode, so full Ship and Wave levels can be passed by spamming alone.
- New: Path Trigger CPS (2 to 50, default 12). Path Assist starts as soon as you spam at that speed or faster, set it to 12, 13, 14, 20 or any value. It is in the Path Assist tab and in the Geode settings. Spam Assist keeps its own trigger.
- New: Keybind to turn Path Assist on or off from anywhere (F8 by default). It is in the Geode settings and in the keys page of the preferences.
- Improved: Smart planner. In tight spots Path Assist now also tries two step moves (turn and turn back, or wait and turn), so it finds a way through more narrow corridors and slopes. It can be turned off in the Geode settings.
- Improved: Wave looks about 50% further ahead than before at the same Look Ahead value.
- Improved: When planning runs out of time on a slow device it now looks a little less far ahead instead of giving up. It goes back to full range when the device keeps up. New Planning Time setting (1 to 8 ms, default 3).
- Improved: If planning fails for a long time it hands control back for 1 second instead of 3.
- Improved: Path Assist takes over with the same trigger as Spam Assist and hands control back when you stop spamming. It does not work in platformer levels.
- Improved: If a simulation runs out of its 2 ms budget the current input is kept, and if planning keeps failing it hands control back and Spam Assist works as usual for a few seconds.
- Panel: Version name changed to AfterDav 5.0. The tab list is slightly tighter to fit the new tab. A path assist toggle is also in the preferences list.
- Settings: New Geode settings in the path assist section: human tremble, tremble amount, reaction jitter, wall distance, extra safe, path quick start and max CPS for wave, ship, UFO and swing.
- Build: Version is 5.0.0.

# 4.6.2

- Performance: The longest search allowed with very high buffer values is back to 45 ms (it was lowered to 25 ms in 4.6.1). Long searches can find more saves again, with possible hitches.
- Build: Version bumped to 4.6.2.

# 4.6.1

- FPS: With Particle Limit on, particle systems that are not drawn because of the limit now also update less often.
- Fix: When the orb buffer ran out of time before finding any usable click, it restarted from the first delay on every tick. It now continues where it stopped, using half the time budget.
- Performance: The longest search allowed with very high buffer values went from 45 ms to 25 ms, to reduce hitches. On slow devices very long searches may find fewer saves.
- Fix: The tick counter is now reset when a level starts.
- PC: At high FPS limits the search time was cut to about 3 ms. It is now based on at least a 60 FPS frame, so the Input Buffer and Orb Buffer time out less often.
- Performance: While the orb buffer is still looking for a usable click, its searches are now limited within a single frame.
- FPS: With particle density or offscreen freeze on and more than 2048 particle systems, the cleanup now runs once per frame at most and no longer resets systems that are still in use.
- PC: With performance protection on, a high FPS limit no longer counts normal 60 FPS frames as lag and lowers the search time.
- Build: Version bumped to 4.6.1.

# 4.6.0

- Fix: With the orb buffer, a click made while already touching an orb is now processed in the same frame instead of waiting for the next tick.
- Fix: With Click Between Frames, partial steps are no longer counted as full ticks, so waiting clicks are not delivered too early.
- Performance: The level is no longer scanned object by object on every ufo or swing click to find the orbs ahead. The orb list is built once and reused.
- Performance: The extra prediction after a speed change now has a total time limit, which removes a source of stutters.
- Change: Orbs and pads play one click effect per touch.
- Build: Version bumped to 4.6.0.

# 4.5.7

- Fix: Android crash when opening the game ("Geode crashed" right at launch). The Android builds were compiled against the newest Geode bindings, which no longer matched the Geode 6.1.0 installed on phones, so the game crashed while the mod was loading, before the menu. Android32 and Android64 are now built against the bindings of Geode 6.1.0.
- Build: Version bumped to 4.5.7.

# 4.5.6

- Fix: Orb buffer anti double click. After the buffer pressed an orb, a second click while the icon was still on that same orb was buffered again and fired a second press (double click), which broke fast orb sections like Nullscapes. The orb already used is now remembered for a short time and a click on it goes on as a normal click, so it can still look for the next orb.
- Fix: Less lag when touching orbs, mostly dash orbs that sometimes did not answer. The search that runs on every tick the icon touches an orb had up to 4x the normal time budget, which dropped frames. The extra budget is now smaller, and dash orbs use the normal budget. The search itself, the delays it checks and how far it looks ahead are the same, so the help is not changed.
- Build: Version bumped to 4.5.6.

# 4.5.4

- Fix: The first click of a level (Amethyst for example) no longer fails. The buffer players used to be created on the first click, which took so long that the search had no time left and the click went out raw. They are now created on the first tick of the level, before you click, and the search clock starts after they exist.
- Fix: With the orb buffer, if the search runs out of time on the tick you touch an orb, the click now waits one more tick instead of pressing on the hitbox corner, which caused deaths on frame perfect orbs, mostly with physics bypass at high tps.
- Fix: Dash orbs no longer cause a huge lag spike, a teleport and a death. While the icon is dashing, the orb buffer does not search, does not re-press and does not arm any more. Before, it kept searching on every tick of the dash and pressed again in the middle of it.
- Fix: Speed portals are now handled once each in the prediction, like in the real game. Before, a portal the icon was still overlapping was applied again on every tick, which overwrote the speed of the next portal when two speed changes are close or at the same spot, like before the first click of Amethyst. Portals the icon is already inside when the prediction starts are treated as already used.
- Fix: After a speed change the assist now also retries the prediction shifted up to 2 ticks either way when the speed changed in the last moments, even if the prediction did not see the portal itself. This covers a speed change that happens at the same tick as the click.
- Build: Version bumped to 4.5.4.

# 4.5.3

- Fix: The input buffer, spam buffer and orb buffer now work with fps bypass, physics bypass and speedhack. The tick length is now learned after 2 steady steps instead of 6, so a speed or fps change no longer leaves the assist working with the old timing.
- Fix: The click position inside the tick is now rescaled to the current tick length. Before, it kept the distance measured at the old tick length, which made the icon die by about one pixel on the hitbox, mostly on frame perfects, only when fps bypass, physics bypass or speedhack was on.
- Fix: Spam assist now clicks at the cps you set also when the tick length changes. It used a fixed 240 ticks per second, so with physics bypass or speedhack it spammed too slow or too fast and the cube or other icons could skip the clicks.
- Fix: Orb buffer windows, practice mode included, now follow the real tick length. With speedhack the window was too long, so a click near an orb in practice mode could trigger the orb by accident.
- Build: Version bumped to 4.5.3.

# 4.5.2

- Fix: With the orb buffer on, the white circle of an orb no longer opens 5 or 6 times in a row when you get close. The orb and pad animations now play at most twice per touch (the touch circle and the activation), like with the buffer off.
- Build: Version bumped to 4.5.2.

# 4.5.1

- Fix: The second click of a fast double tap now gets its own prediction. Before, a click that arrived while the first one was still waiting just copied the first click's delay, so the second one got no help (for example the second click in Silent Clubstep). The prediction now replays the waiting click and looks for the best delay for the new one.
- Fix: With the orb buffer on, orbs and pads no longer play their click animation many times for one click. Each one plays it once per click, which also removes the extra drawing work that caused lag. Works for every orb and pad.
- Build: Version bumped to 4.5.1.

# 4.5.0

- Fix: The assist now works when the speed changes right before a jump. The click position inside the tick was measured at the old speed after a speed portal, so it was off by up to half a tick. It is now rescaled to the current speed.
- Fix: If the prediction crosses a speed portal and finds no save, it retries with the prediction shifted half and one tick either way, so a frame perfect jump after a speed change is still saved. The log says "speed change: saved with a ... tick offset" when this helps.
- Build: Version bumped to 4.5.0.

# 4.4.9

- Fix: The assist no longer switches itself off in the wave. Every press and every release counts as an input, so two quick taps in an open wave already looked like spam and the assist was skipped. The wave now needs a much longer streak of very fast inputs before the assist steps aside.
- Change: With explain on, the log now says when the assist was skipped because of a spam streak.
- Build: Version bumped to 4.4.9.

# 4.4.8

- Fix: Sometimes the orb played its animation but did nothing. When you had already let go of the button, the buffered click was released 2 ticks after pressing, much shorter than the hold the prediction used, so the orb effect got cut. The release now comes after the same hold time the prediction used.
- Fix: If the button was still down when the buffered click was sent, it is released first so the orb always gets a fresh press.
- Build: Version bumped to 4.4.8.

# 4.4.7

- Performance: Fixed the lag spikes when clicking an orb. While waiting at the orb, the buffer used to search every delay again on every tick. It now remembers the delay it is waiting for and only re-checks that one, so it does far less work per tick. The orb behavior is exactly the same.
- Build: Version bumped to 4.4.7.

# 4.4.6

- Change: The orb buffer help now grows a lot with the value. At 380 it checks up to 120 delays (was 30), looks further ahead and gets up to 4x more search time on every tick. Lower values stay light and cheap, and the help follows the slider tick by tick.
- Build: Version bumped to 4.4.6.

# 4.4.5

- Fix: Cube, ball and other icons no longer ignore your click near an orb. 4.4.4 could keep a click waiting for an orb that was far away. The extra "orb ahead" check now only applies to ufo and swing, and only for orbs close ahead.
- Fix: When the icon touches the orb, the buffer now looks for the first tick where the click uses the orb and survives, instead of pressing on the very first touch (the hitbox corner).
- Build: Version bumped to 4.4.5.

# 4.4.4

- Fix: The orb buffer now works in ufo, ball, swing and the other modes. Before, it simulated your icon without any click, so the icon fell or died before reaching the orb and the buffer never armed. It now also looks at the real orbs ahead of the icon inside your buffer window.
- Fix: Fast clicking (spam) no longer skips the orb buffer.
- Fix: A click that was waiting in the queue no longer blocks the orb buffer.
- Build: Version bumped to 4.4.4.

# 4.4.3

- Fix: Clicking inside the orb hitbox now goes through the orb buffer.
- Fix: A click close to an orb no longer stays waiting for one specific orb that the icon will not touch again. It is pressed on the next orb touched.
- Fix: Releasing while a click is waiting no longer leaves the button stuck held.
- Build: Version bumped to 4.4.3.

# 4.4.2

- Fix: An early orb click now works at any distance inside your buffer value, not only near the maximum.
- Change: The click is kept waiting and is pressed when your icon really touches the orb, instead of after a number of ticks calculated in advance.
- Change: While touching the orb it waits for a tick where you survive before pressing.
- Build: Version bumped to 4.4.2.

# 4.4.1

- Fix: A new click right after a delayed orb click is now searched again instead of just copying the previous delay.
- Fix: Early orb clicks keep waiting up to 120 ticks while the player can still reach the orb, at any buffer value.
- Change: When possible the orb click lands one tick later than the first safe tick, for more margin.
- Change: The orb search has more time before giving up.
- Build: Version bumped to 4.4.1.

# 4.4.0

- New: Official release of the orb buffer (no more bug warning popup).
- Fix: At high values the orb buffer ran out of search time before reaching a safe tick. Each tick now gets its own time, with a total cap to limit lag.
- Change: Early orb clicks now wait tick by tick until they find one that hits the orb without dying.
- Change: Strength grows with the value: soft from 1 to 50 ticks, up to 48 extra ticks of waiting and 12 orbs checked at 380.
- Change: The orb buffer bar now uses the same color as every other bar, with no highlight.
- Build: Version bumped to 4.4.0.

# 4.3.9

- Fix: The dark card with the colored border no longer gets stuck at another size or position behind the panel. It now follows the panel on every frame, on phones and PC.
- Fix: Changing the panel scale while the panel is still animating now applies the new size correctly.
- Fix: The panel now adapts when the window or screen safe area changes (long phones, wide monitors, resized windows).
- Build: Version bumped to 4.3.9.

# 4.3.8

- Fix: Android now loads on any game version reported by the device (mod.json `gd.android` is `*`). Geode 6 is still required, so GD 2.2081 / Geode 5 users keep using `after.dav-2.2081.geode`. This fixes the "game version not supported" message that some GD 2.2091 Android users saw.
- Change: The PC interface is now much bigger. It fills almost the whole window (95%) and is centered, so it looks like a desktop app instead of a phone card. Text and buttons scale with it.
- Fix: Panel scale now keeps growing above 60%. 100% is about 83% of the window and 120% (the maximum) fills it, so the panel can be as big as the screen.
- Fix: The dark card behind the PC panel now resizes together with the panel instead of staying at the old size.
- Change: The blurred background refreshes 30 times per second (it was 6-8), so it no longer looks laggy.
- Build: Version bumped to 4.3.8.

# 4.3.7

- Fix: The PC interface is now a floating card on the left, with margins, rounded corners and a soft shadow, instead of a full height slab. The panel is scaled evenly to fit, so buttons and text are never stretched.
- Fix: The background blur was drawn zoomed in on the right half of the screen. It now covers the whole screen at the right size.
- Fix: The mouse wheel now scrolls the help popup (the question mark) and any other popup with a scroll list. The panel no longer takes the wheel while a popup is open.
- Change: The PC card uses up to 56% of the screen width so the text is easier to read.
- Change: The help text now lists the 14 Boost modules.
- Build: Version bumped to 4.3.7.


