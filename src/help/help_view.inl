enum class HelpArt { Chip, Button, Stepper, Mode, Tile, Bar, Switch, Info, Swatches };

struct HelpItem {
    CCRect rect;
    HelpArt art;
    std::string name;
    std::string text;
    bool on = false;
    std::string value;
};

struct HelpPage {
    std::string title;
    std::vector<HelpItem> items;
};

std::vector<HelpPage> helpPages(int tab) {
    bool const es = uiSpanish();
    std::vector<HelpPage> pages;
    auto T = [es](char const* en, char const* sp) { return std::string(es ? sp : en); };
    auto page = [&](char const* en, char const* sp) { pages.push_back({ T(en, sp), {} }); };
    auto add = [&](CCRect const& rect, HelpArt art, std::string const& name, std::string const& text, bool on = false, std::string const& value = "") {
        pages.back().items.push_back({ rect, art, name, text, on, value });
    };
    auto cell = [](int column, int row, int span = 1) {
        return CCRect(spamColX(column), 290.f - static_cast<float>(row) * 50.f, SPAM_COL_W * span + SPAM_COL_GAP * (span - 1), 38.f);
    };

    if (tab == 0) {
        page("live log", "registro en vivo");
        add(logPaneRect(), HelpArt::Info, T("activity log", "registro de actividad"), T("Shows what AfterDav does: stage changes, saved clicks, predictions and update checks.", "Muestra lo que hace AfterDav: cambios de etapa, clics guardados, predicciones y actualizaciones."));
        add(CCRect(COPY_X, COPY_Y, COPY_WIDTH, COPY_HEIGHT), HelpArt::Button, T("copy", "copiar"), T("Puts the whole log on your clipboard.", "Pasa todo el registro al portapapeles."));
        add(logExpandRect(), HelpArt::Button, T("expand", "ampliar"), T("Opens a bigger log view that you can scroll.", "Abre una vista más grande del registro que puedes desplazar."));
        add(safeModeRect(), HelpArt::Button, "safe mode", T("Levels you pass do not count as completed while it is on.", "Con esto activo, los niveles que pases no cuentan como completados."));
        for (int index = 0; index < CHIP_COUNT; ++index) {
            add(chipRect(index), HelpArt::Chip, chipName(index), T("Shows whether this extra is on.", "Indica si este extra está activo."), index == 0);
        }
        if (!isMobileHost()) {
            add(CCRect(TERMINAL_X, TERMINAL_Y, TERMINAL_WIDTH, TERMINAL_HEIGHT), HelpArt::Button, "terminal", T("Opens the log in its own window (PC only).", "Abre el registro en su propia ventana (solo PC)."));
        }
    }
    else if (tab == 1) {
        page("stages", "etapas");
        for (int index = 0; index < STAGE_TABLE_SIZE; ++index) {
            bool const last = index == STAGE_TABLE_SIZE - 1;
            add(stageCellRect(index), HelpArt::Chip, stageName(index), last
                ? T("Last stage: turns the assist off and sends your clicks untouched.", "Última etapa: apaga la asistencia y manda tus clics sin tocar.")
                : T("A stage is how many ticks a click may be held back to fix it. Further right fixes earlier clicks but costs more performance.", "Una etapa es cuántos ticks se puede retener un clic para corregirlo. Más a la derecha corrige clics más adelantados, pero gasta más rendimiento."), index == 3);
        }
        add(customAddRect(), HelpArt::Button, "+ custom", T("Copies the selected stage so you can edit its delay. Up to 4.", "Copia la etapa elegida para que edites su retraso. Hasta 4."));
        add(configsRect(), HelpArt::Button, "configs", T("Ready made configs, your own ones and the community ones.", "Configs incluidas, las tuyas y las de la comunidad."));
        add(customRemoveRect(), HelpArt::Button, T("remove", "quitar"), T("Deletes the selected custom stage.", "Borra la etapa personalizada elegida."));
        page("delay, orb and hazard", "retraso, orb y peligros");
        char const* const glyphs[4] = { "-5", "-1", "+1", "+5" };
        for (int row = 0; row < 3; ++row) {
            std::string const who = row == 0 ? T("all modes", "todos los modos") : (row == 1 ? std::string("wave") : std::string("orb"));
            for (int which = 0; which < 4; ++which) {
                add(tickButtonRect(row, which), HelpArt::Button, glyphs[which], who + T(": lowers or raises the ticks by that amount.", ": baja o sube esa cantidad de ticks."));
            }
            add(tickValueRect(row), HelpArt::Button, "16t", who + T(": tap the number and type the ticks.", ": toca el número y escribe los ticks."));
            add(tickSliderRect(row), HelpArt::Bar, who, who + T(": drag the bar to set the delay.", ": arrastra la barra para fijar el retraso."), false, "0.35");
        }
        add(yesNoRect(STAGE_TIMING_ORB_Y, 0), HelpArt::Switch, T("YES", "SÍ"), T("Turns the orb buffer on. It keeps its own delay.", "Activa el orb buffer. Tiene su propio retraso."), true);
        add(yesNoRect(STAGE_TIMING_ORB_Y, 1), HelpArt::Switch, "NO", T("Turns the orb buffer off.", "Apaga el orb buffer."));
        add(yesNoRect(STAGE_TIMING_DHT_Y, 0), HelpArt::Switch, T("YES", "SÍ"), T("Turns on hazard tracking: moving hazards are predicted.", "Activa hazard: se predicen los peligros en movimiento."), true);
        add(yesNoRect(STAGE_TIMING_DHT_Y, 1), HelpArt::Switch, "NO", T("Turns hazard tracking off.", "Apaga hazard."));
        for (int stage = 0; stage < DHT_STAGE_COUNT; ++stage) {
            add(dhtStageRect(stage), HelpArt::Chip, DHT_STAGES[stage].name, stage == DHT_STAGE_COUNT - 1
                ? T("Hazard stage without prediction.", "Etapa de hazard sin predicción.")
                : T("Hazard stage: further right looks further ahead.", "Etapa de hazard: más a la derecha mira más lejos."), stage == 3);
        }
    }
    else if (tab == 3) {
        page("ticks per mode", "ticks por modo");
        char const* const modes[8] = { "cube", "ship", "ball", "ufo", "wave", "robot", "spider", "swing" };
        for (int index = 0; index < 8; ++index) {
            add(modeTickCellRect(index), HelpArt::Mode, modes[index], T("This mode can use its own delay. Top row -5 / +5, bottom row - / +. Tap the tile to go back to auto, which follows the stage.", "Este modo puede usar su propio retraso. Arriba -5 / +5, abajo - / +. Toca el recuadro para volver a auto, que sigue la etapa."), index == 4, index == 4 ? "8t" : "auto");
        }
    }
    else if (tab == 4) {
        page("main controls", "controles principales");
        char const* const chips[SPAM_CHIP_COUNT] = { "spam assist", "quick start", "go straight", "match speed" };
        std::string const chipHelp[SPAM_CHIP_COUNT] = {
            T("Hold your spam and the mod clicks for you at an even rate. Stop and you get the button back.", "Mantén tu spam y el mod clickea por ti a un ritmo parejo. Al parar recuperas el botón."),
            T("Takes over after 2 clicks instead of 3.", "Toma el control tras 2 clics en vez de 3."),
            T("Ship, wave, ufo and swing keep their height.", "Nave, wave, ufo y swing mantienen su altura."),
            T("Copies your own spam speed.", "Copia tu propia velocidad de spam."),
        };
        for (int index = 0; index < SPAM_CHIP_COUNT; ++index) {
            add(spamChipRect(index), HelpArt::Chip, chips[index], chipHelp[index], index == 0);
        }
        char const* const steps[SPAM_STEP_COUNT] = { "trigger cps", "hold per click", "wave angle", "wave path" };
        char const* const values[SPAM_STEP_COUNT] = { "8 cps", "50%", "45 deg", "-" };
        std::string const stepHelp[SPAM_STEP_COUNT] = {
            T("How fast you must spam to start it (3 to 50).", "Qué tan rápido debes spamear para que empiece (3 a 50)."),
            T("How long each click stays pressed.", "Cuánto dura pulsado cada clic."),
            T("Angle used for the wave.", "Ángulo usado para el wave."),
            T("Chooses the path the wave follows.", "Elige la ruta que sigue el wave."),
        };
        for (int index = 0; index < SPAM_STEP_COUNT; ++index) {
            add(spamStepCellRect(index), HelpArt::Stepper, steps[index], stepHelp[index], false, values[index]);
        }
        page("per mode", "por modo");
        char const* const modes[8] = { "cube", "ship", "ball", "ufo", "wave", "robot", "spider", "swing" };
        for (int index = 0; index < 8; ++index) {
            add(spamTileRect(index), HelpArt::Tile, modes[index], T("Tap the tile to turn spam help on or off in this mode. -10, -, +, +10 set its cps.", "Toca el recuadro para activar o apagar la ayuda en este modo. -10, -, +, +10 fijan sus cps."), index == 4, "12 cps");
        }
    }
    else if (tab == 5) {
        auto switches = [&](int active) {
            char const* const names[FPS_PAGE_COUNT][2] = { { "resolution", "resolución" }, { "simple mode", "modo simple" }, { "boost", "boost" }, { "extra", "extra" }, { "bismuth", "bismuth" } };
            add(fpsSwitchRect(active), HelpArt::Chip, T(names[active][0], names[active][1]), T("This button at the bottom of the FPS tab opens this page.", "Este botón de abajo en la pestaña FPS abre esta página."), true);
        };
        page("resolution", "resolución");
        add(fpsChipRect(0), HelpArt::Chip, T("blurry", "borroso"), T("Smooths the stretched image.", "Suaviza la imagen estirada."), true);
        add(fpsChipRect(1), HelpArt::Chip, T("pixelated", "pixelado"), T("Keeps hard square pixels.", "Deja píxeles cuadrados duros."));
        add(fpsChipRect(2), HelpArt::Chip, T("mixed", "mixto"), T("Blends both looks.", "Combina ambos estilos."));
        add(fpsChipRect(3), HelpArt::Chip, "msaa 4x", T("Smooths jagged edges (Windows only).", "Suaviza bordes dentados (solo Windows)."));
        add(CCRect(SPAM_INNER_X, FPS_RES_Y, SPAM_INNER_W, FPS_RES_H), HelpArt::Stepper, T("resolution", "resolución"), T("From 100% down to 20%. Fewer pixels means more fps. The panel stays sharp.", "De 100% a 20%. Menos píxeles significa más fps. El panel se ve nítido."), false, "70%");
        for (int index = 0; index < FPS_PRESET_COUNT; ++index) {
            add(fpsPresetRect(index), HelpArt::Button, fmt::format("{}%", FPS_PRESETS[index]), T("Jumps straight to this resolution.", "Pone directamente esta resolución."));
        }
        switches(0);
        page("simple mode", "modo simple");
        add(simpleMasterRect(), HelpArt::Chip, T("simple mode: on", "modo simple: on"), T("Turns the whole page on or off. While it is off nothing changes.", "Activa o apaga toda la página. Apagado no cambia nada."), true);
        add(simpleBulkRect(0), HelpArt::Button, T("all but wave", "todo menos wave"), T("Picks every option except the wave trail.", "Elige todas las opciones menos el trail del wave."));
        add(simpleBulkRect(1), HelpArt::Button, T("none", "ninguno"), T("Clears every option.", "Desmarca todas las opciones."));
        char const* const simpleNames[10][2] = { { "player particles", "partículas jugador" }, { "effect particles", "partículas efectos" }, { "level particles", "partículas nivel" }, { "icon trail", "trail icono" }, { "fade trail", "trail fade" }, { "hide wave trail", "ocultar wave" }, { "no rings", "sin anillos" }, { "no impacts", "sin impactos" }, { "no spawn fx", "sin spawn fx" }, { "better culling", "mejor culling" } };
        for (int index = 0; index < 10; ++index) {
            add(simpleOptRect(index), HelpArt::Chip, T(simpleNames[index][0], simpleNames[index][1]), index == 9
                ? T("Skips drawing effects that are off screen.", "No dibuja los efectos fuera de pantalla.")
                : (index == 5 ? T("Hides the wave trail. It stays visible unless you pick this.", "Oculta el trail del wave. Se ve salvo que elijas esto.") : T("Removes this effect while you play to gain fps.", "Quita este efecto mientras juegas para ganar fps.")), index == 9);
        }
        add(simpleShadowRect(), HelpArt::Chip, "shadow mode", T("Black layout over white, without decoration. Passing levels with it on is not allowed.", "Layout negro sobre blanco, sin decoración. No está permitido pasar niveles con esto activo."));
        switches(1);
        page("boost", "boost");
        auto boost = [&](int index, char const* en, char const* sp, char const* helpEn, char const* helpEs, bool on = false) {
            add(boostTileRect(index), HelpArt::Chip, T(en, sp), T(helpEn, helpEs), on);
        };
        boost(0, "frame extrapolation", "extrapolación de frames", "Skips some frames and shows the last one moved with the camera.", "Omite algunos frames y muestra el último movido con la cámara.", true);
        boost(1, "ratio", "ratio", "How many frames share one real frame.", "Cuántos frames comparten un frame real.");
        boost(2, "auto", "auto", "Uses extrapolation only when the game is slow.", "Usa la extrapolación solo cuando el juego va lento.");
        boost(3, "dynamic resolution", "resolución dinámica", "Lowers the resolution under load and raises it back.", "Baja la resolución bajo carga y la vuelve a subir.");
        boost(4, "floor", "mínimo", "Lowest resolution it may reach.", "La resolución más baja que puede alcanzar.");
        boost(5, "now", "ahora", "Indicator: the resolution in use right now.", "Indicador: la resolución en uso ahora.");
        boost(6, "particle budget", "límite de partículas", "Draws only a few particle systems per frame.", "Dibuja solo unos pocos sistemas de partículas por frame.");
        boost(7, "limit", "tope", "How many particle systems are drawn.", "Cuántos sistemas de partículas se dibujan.");
        boost(8, "drawn / skipped", "dibujadas / omitidas", "Indicator: particle systems drawn and skipped.", "Indicador: sistemas dibujados y omitidos.");
        boost(9, "auto lite", "auto lite", "Hides effects while the game is slow and brings them back. The wave trail is never touched.", "Oculta efectos mientras va lento y los devuelve. Nunca toca el trail del wave.");
        boost(10, "lite status", "estado lite", "Indicator: whether auto lite is hiding effects now.", "Indicador: si auto lite está ocultando efectos ahora.");
        boost(11, "unlock fps", "desbloquear fps", "Removes the frame limit of the game.", "Quita el límite de fps del juego.");
        boost(BOOST_GEAR, "gear", "ajustes", "Opens the limits: presets, no limit, extreme and a box to type from 10 to 99999.", "Abre los límites: presets, sin límite, agresivo y una casilla para escribir de 10 a 99999.");
        switches(2);
        page("bismuth", "bismuth");
        auto tile = [&](int index, char const* en, char const* sp, char const* helpEn, char const* helpEs) {
            add(bismuthTileRect(index), HelpArt::Chip, T(en, sp), T(helpEn, helpEs), index == 0);
        };
        tile(0, "bismuth: on", "bismuth: on", "Heavy level fps module. Off by default; every option works on its own.", "Módulo de fps para niveles pesados. Viene apagado; cada opción va por separado.");
        tile(1, "reset", "restablecer", "Puts every bismuth option back to default.", "Devuelve cada opción de bismuth a su valor inicial.");
        tile(2, "draw divide", "draw divide", "Logic and input run every turn, only 1 of N frames is drawn. - / + pick N.", "La lógica y los clics corren siempre; solo se dibuja 1 de cada N frames. - / + eligen N.");
        tile(3, "only when slow", "solo si hay lag", "Divides only while the game is under its target fps.", "Divide solo mientras el juego va bajo sus fps objetivo.");
        tile(4, "unlock fps", "desbloquear fps", "Removes the frame limit while bismuth is on. It can heat the device.", "Quita el límite con bismuth activo. Puede calentar el equipo.");
        tile(5, "trim effects", "recorte de efectos", "Thins particles and updates trails and progress bar less often.", "Reduce partículas y actualiza trails y barra menos seguido.");
        tile(6, "hard culling", "culling agresivo", "Pauses particles outside and near the screen.", "Pausa partículas fuera y cerca de la pantalla.");
        tile(7, "sharp player", "jugador nítido", "Draws the player area in full on the frames in between.", "Dibuja completa el área del jugador en los frames intermedios.");
        tile(8, "remove duplicates", "quitar duplicados", "Reduces identical stacked objects. Obstacles, triggers, orbs and portals are safe.", "Reduce objetos idénticos apilados. No afecta obstáculos, triggers, orbes ni portales.");
        tile(11, "no glow", "sin glow", "Turns off object glow when a level starts.", "Apaga el brillo de los objetos al empezar el nivel.");
        tile(12, "auto ratio", "ratio auto", "Picks the draw divide ratio by itself.", "Elige solo el ratio de draw divide.");
        tile(13, "thin particles", "partículas finas", "Cuts particle emission to half.", "Reduce a la mitad la emisión de partículas.");
        tile(14, "freeze far particles", "congelar lejanas", "Pauses particles far outside the screen.", "Pausa las partículas muy lejos de la pantalla.");
        tile(BISMUTH_AGGR_TILE, "aggressive mode", "modo agresivo", "Hides redundant decoration without collision and stops processing it.", "Oculta decoración redundante sin colisión y detiene su proceso.");
        tile(BISMUTH_GEAR_TILE, "gear", "ajustes", "Strength, ignore groups, hide animated, nearby across groups, stop processing, free textures, steady ratio, recheck and fast reset.", "Fuerza, ignorar grupos, ocultar animada, cercanos entre grupos, congelar proceso, liberar texturas, ratio estable, revisar y reinicio rápido.");
        tile(BISMUTH_VSYNC_TILE, "aggr. vsync", "vsync agr.", "Every screen refresh shows a new frame. It replaces unlock fps while on.", "Cada refresco de pantalla muestra un frame nuevo. Reemplaza a desbloquear fps.");
        tile(BISMUTH_LIGHT_TILE, "light", "light", "Stops idle animations of keys, coins, pickups and portals. Hitboxes do not change.", "Detiene animaciones de llaves, monedas, piezas y portales. Las hitboxes no cambian.");
        page("aggressive mode settings", "ajustes del modo agresivo");
        auto option = [&](int column, int row, int span, char const* en, char const* sp, char const* helpEn, char const* helpEs) {
            add(cell(column, row, span), HelpArt::Chip, T(en, sp), T(helpEn, helpEs));
        };
        option(0, 0, 2, "- strength +", "- fuerza +", "How much redundant decoration is hidden.", "Cuánta decoración redundante se oculta.");
        option(2, 0, 2, "ignore groups", "ignorar grupos", "Also handles decoration that has groups.", "También trata decoración con grupos.");
        option(0, 1, 2, "hide animated", "ocultar animada", "Includes animated decoration.", "Incluye decoración animada.");
        option(2, 1, 2, "nearby across groups", "cercanos entre grupos", "Compares nearby objects of different groups.", "Compara objetos cercanos de grupos distintos.");
        option(0, 2, 2, "stop processing", "congelar proceso", "Stops processing the hidden objects.", "Deja de procesar los objetos ocultos.");
        option(2, 2, 2, "free textures", "liberar texturas", "Frees unused textures when you leave a level.", "Libera texturas sin uso al salir del nivel.");
        option(0, 3, 2, "steady ratio", "ratio estable", "Auto ratio moves one step at a time.", "El ratio auto se mueve de a un paso.");
        option(2, 3, 2, "recheck", "revisar", "Checks hidden objects every 1, 2 or 4 frames.", "Revisa los objetos ocultos cada 1, 2 o 4 frames.");
        option(0, 4, 2, "fast reset", "reinicio rápido", "On restart only re-hides what is near the player.", "Al reiniciar solo oculta lo cercano al jugador.");
        char const* const extras[30][2] = {
            { "particle density", "densidad de partículas" }, { "offscreen freeze", "congelar lejanas" }, { "texture cleaner", "limpiar texturas" }, { "dynamic resolution", "resolución dinámica" }, { "particle budget", "límite de partículas" },
            { "16 bit textures", "texturas 16 bits" }, { "cool mode", "modo frío" }, { "light buffer", "buffer ligero" }, { "no particles", "sin partículas" }, { "no trails", "sin estelas" },
            { "no background", "sin fondo" }, { "no glow", "sin brillo" }, { "no ground", "sin suelo" }, { "no middleground", "sin fondo medio" }, { "no death effect", "sin efecto de muerte" },
            { "no screen shake", "sin temblor" }, { "no menu particles", "menús sin partículas" }, { "no shine", "sin destellos" }, { "no orb rings", "sin anillos de orbes" }, { "no spider dash", "sin rastro de spider" },
            { "no wave trail", "sin estela de wave" }, { "no progress bar", "sin barra de progreso" }, { "no player circles", "sin círculos del jugador" }, { "no scale circle", "sin círculo de escala" }, { "no bump effect", "sin rebote de pads" },
            { "no spawn effect", "sin efecto de aparición" }, { "no complete effect", "sin efecto de victoria" }, { "no dart streak", "sin estela de salida wave" }, { "no fade streak", "sin estela de desvanecer" }, { "no spider run", "sin carrera de spider" },
        };
        for (int index = 0; index < 30; ++index) {
            if (index % 10 == 0) {
                pages.push_back({ fmt::format("extra {}/3", index / 10 + 1), {} });
                switches(3);
            }
            std::string const what = T(extras[index][0], extras[index][1]);
            add(cell((index % 2) * 2, (index % 10) / 2, 2), HelpArt::Chip, what, index < 8
                ? what + T(": tap to turn it on or off. The bar beside it adjusts its value when it has one.", ": toca para activar o apagar. La barra de al lado ajusta su valor cuando lo tiene.")
                : T("Turns off this visual element to gain fps: ", "Quita este elemento visual para ganar fps: ") + what + ".");
        }
    }
    else if (tab == 2) {
        page("style", "apariencia");
        char const* const names[SETTINGS_CELL_COUNT][2] = { { "glow", "brillo" }, { "panel", "panel" }, { "font", "texto" }, { "style", "estilo" } };
        std::string const help[SETTINGS_CELL_COUNT] = { T("Glow of the panel.", "Brillo del panel."), T("Size of the panel.", "Tamaño del panel."), T("Size of the text.", "Tamaño del texto."), T("Classic, glass or potato.", "Clásico, cristal o patata.") };
        for (int index = 0; index < SETTINGS_CELL_COUNT; ++index) {
            add(settingsCellRect(index), HelpArt::Stepper, T(names[index][0], names[index][1]), help[index], false, index == 3 ? T("glass", "cristal") : std::string("100%"));
        }
        CCRect const first = swatchRect(0);
        CCRect const last = swatchRect(THEME_COUNT - 1);
        add(CCRect(first.getMinX(), last.getMinY(), SWATCH_PITCH * (THEMES_PER_ROW - 1) + SWATCH_HIT, first.getMaxY() - last.getMinY()), HelpArt::Swatches, T("themes", "temas"), T("Tap a color to change the whole panel. Red is the default.", "Toca un color para cambiar todo el panel. El rojo es el de fábrica."));
        char const* const buttons[4][2] = { { "import", "importar" }, { "export", "exportar" }, { "tutorial", "tutorial" }, { "diagnostics", "diagnóstico" } };
        std::string const buttonHelp[4] = { T("Loads a setup you copied.", "Carga una configuración copiada."), T("Copies your setup as text.", "Copia tu configuración como texto."), T("Replays the guided tour.", "Repite el recorrido guiado."), T("Copies version, device, settings and last log lines for a bug report.", "Copia versión, dispositivo, ajustes y el registro para reportar un fallo.") };
        for (int index = 0; index < 4; ++index) {
            add(configButtonRect(index), HelpArt::Button, T(buttons[index][0], buttons[index][1]), buttonHelp[index]);
        }
        add(cell(0, 0), HelpArt::Button, T("sounds", "sonidos"), T("Picks the sound of your click.", "Elige el sonido de tu clic."));
        add(cell(3, 0), HelpArt::Button, T("credits", "créditos"), T("Shows who made the mod.", "Muestra quién hizo el mod."));
        page("conf window", "ventana conf");
        char const* const tabs[PREFS_PAGE_COUNT][2] = { { "look", "aspecto" }, { "colors", "colores" }, { "keys", "teclas" }, { "stages", "etapas" }, { "system", "sistema" }, { "mod", "mod" } };
        for (int index = 0; index < PREFS_PAGE_COUNT; ++index) {
            add(cell(index % 3, index / 3), HelpArt::Chip, T(tabs[index][0], tabs[index][1]), T("The conf button, under the side menu, opens full customization. This is one of its pages.", "El botón conf, bajo el menú lateral, abre la personalización completa. Esta es una de sus páginas."), index == 0);
        }
    }
    else if (tab == 6) {
        page("versions", "versiones");
        add(cell(1, 1, 2), HelpArt::Button, T("versions", "versiones"), T("This tab opens the list of versions so you can update or go back to an older one.", "Esta pestaña abre la lista de versiones para actualizar o volver a una anterior."));
    }
    else {
        using Entry = std::array<char const*, 4>;
        Entry const chips[3][4] = {
            { { "path assist", "ayuda de ruta", "Steers while you spam in wave, ship, ufo and swing.", "Dirige mientras spameas en wave, nave, ufo y swing." }, { "human shake", "mov. humano", "Moves like a person.", "Se mueve como una persona." }, { "look further", "ver más lejos", "Plans further ahead.", "Anticipa más." }, { "fast start", "inicio rápido", "Starts with 2 clicks.", "Empieza con 2 clics." } },
            { { "portals", "portales", "Keeps helping after portals.", "Sigue ayudando tras un portal." }, { "stay level", "mantener nivel", "Avoids drifting up or down.", "Evita subir o bajar de más." }, { "light mode", "modo ligero", "Plans less, more fps.", "Planea menos, más fps." }, { "see orbs", "ver orbes", "Dodges deadly orbs.", "Esquiva orbes mortales." } },
            { { "portal start", "inicio en portal", "Helps right at the portal if you were clicking.", "Ayuda al entrar si venías clickeando." }, { "preload", "precargar", "Less stutter.", "Menos tirones." }, { "max precision", "máx. precisión", "Never skips planning.", "Nunca salta cálculos." }, { "never give up", "no rendirse", "Keeps trying.", "Sigue intentando." } },
        };
        Entry const steps[3][5] = {
            { { "starts at", "se activa a", "Cps that activates it.", "Cps que lo encienden." }, { "sees ahead", "anticipación", "How early it reacts.", "Con cuánto adelanto reacciona." }, { "shake amount", "temblor", "How much it shakes.", "Cuánto tiembla." }, { "shake delay", "ritmo temblor", "When it shakes.", "Cuándo tiembla." }, { "wall space", "distancia pared", "Distance kept from walls.", "Distancia a las paredes." } },
            { { "wave sight", "alcance wave", "How far it looks in wave.", "Cuánto mira en wave." }, { "ship sight", "alcance nave", "How far it looks in ship.", "Cuánto mira en nave." }, { "extra gap", "espacio extra", "More room from spikes.", "Más lejos de los pinchos." }, { "level range", "margen nivel", "Allowed drift.", "Desvío permitido." }, { "work per frame", "cálculo/frame", "More is precise, less gives fps.", "Más es preciso, menos da fps." } },
            { { "react early", "girar antes", "Turns earlier.", "Gira con antelación." }, { "portal clicks", "clics portal", "Clicks armed at a portal.", "Clics preparados en portal." }, { "portal wait", "espera portal", "Wait before helping.", "Espera antes de ayudar." }, { "retry after", "reintento", "When it tries again.", "Cuándo vuelve a intentar." }, { "turn pause", "pausa giro", "Pause between turns.", "Pausa al girar." } },
        };
        for (int sheet = 0; sheet < 3; ++sheet) {
            pages.push_back({ fmt::format("{} {}/3", T("page", "página"), sheet + 1), {} });
            for (int index = 0; index < PATH_CHIP_COUNT; ++index) {
                auto const& entry = chips[sheet][index];
                add(pathChipRect(index), HelpArt::Chip, T(entry[0], entry[1]), T(entry[2], entry[3]), index == 0);
            }
            for (int index = 0; index < PATH_STEP_COUNT; ++index) {
                auto const& entry = steps[sheet][index];
                add(pathStepCellRect(index), HelpArt::Stepper, T(entry[0], entry[1]), T(entry[2], entry[3]), false, "- / +");
            }
        }
        page("modes", "modos");
        char const* const modes[PATH_MODE_COUNT] = { "wave", "ship", "ufo", "swing" };
        for (int index = 0; index < PATH_MODE_COUNT; ++index) {
            add(pathTileRect(index), HelpArt::Tile, modes[index], T("Turns path assist on or off for this mode and sets its max cps.", "Activa o apaga la ayuda de ruta en este modo y fija sus cps máximos."), index == 0, "max cps");
        }
    }
    return pages;
}

class HelpView : public CCNode {
public:
    enum class Result { Stay, Close, Tour };

    static HelpView* create(int tab, int page, int const* order) {
        auto* view = new HelpView();
        if (view->init()) {
            view->autorelease();
            view->m_order = order;
            view->setContentSize(CCSize(DECK_WIDTH, DECK_HEIGHT));
            view->show(tab, page);
            return view;
        }
        delete view;
        return nullptr;
    }

    Result tap(CCPoint const& point) {
        if (closeRect().containsPoint(point)) {
            return Result::Close;
        }
        if (tourRect().containsPoint(point)) {
            return Result::Tour;
        }
        for (int slot = 0; slot < TAB_COUNT; ++slot) {
            if (tabSlotRect(slot).containsPoint(point)) {
                playUiSound("afterdav-ui-tap.wav");
                show(m_order[slot], 0);
                return Result::Stay;
            }
        }
        for (int index = 0; index < static_cast<int>(m_pages.size()); ++index) {
            if (chipArea(index).containsPoint(point)) {
                playUiSound("afterdav-ui-tap.wav");
                m_page = index;
                m_item = 0;
                build(1.f);
                return Result::Stay;
            }
        }
        if (arrowRect(false).containsPoint(point) || arrowRect(true).containsPoint(point)) {
            playUiSound("afterdav-ui-tap.wav");
            move(arrowRect(true).containsPoint(point) ? 1 : -1);
            return Result::Stay;
        }
        for (int index = static_cast<int>(m_hits.size()) - 1; index >= 0; --index) {
            if (m_hits[index].containsPoint(point)) {
                playUiSound("afterdav-ui-tap.wav");
                m_item = index;
                build(0.f);
                break;
            }
        }
        return Result::Stay;
    }

private:
    std::vector<HelpPage> m_pages;
    std::vector<CCRect> m_hits;
    int const* m_order = nullptr;
    int m_tab = 0;
    int m_page = 0;
    int m_item = 0;

    static CCRect closeRect() { return CCRect(DISMISS_X, DISMISS_Y, DISMISS_WIDTH, DISMISS_HEIGHT); }
    static CCRect tourRect() { return CCRect(TAB_ITEM_X, FOOT_Y, TAB_ITEM_W, FOOT_H); }
    static CCRect figureRect() { return CCRect(CONTENT_X, 112.f, CONTENT_WIDTH, 226.f); }
    static CCRect detailRect() { return CCRect(CONTENT_X, CARD_BOTTOM, CONTENT_WIDTH, 100.f - CARD_BOTTOM); }
    static CCRect arrowRect(bool next) { return CCRect(CONTENT_RIGHT - (next ? 58.f : 112.f), CARD_BOTTOM + 12.f, 46.f, 34.f); }

    CCRect chipArea(int index) const {
        int const count = std::max(static_cast<int>(m_pages.size()), 1);
        int const perRow = std::min(count, 5);
        int const rows = (count + perRow - 1) / perRow;
        float const width = (CONTENT_WIDTH - 6.f * (perRow - 1)) / perRow;
        float const height = rows > 1 ? 22.f : 30.f;
        return CCRect(CONTENT_X + (index % perRow) * (width + 6.f), (rows > 1 ? 386.f : 372.f) - (index / perRow) * (height + 4.f), width, height);
    }

    void show(int tab, int page) {
        m_tab = tab;
        m_pages = helpPages(tab);
        m_page = std::clamp(page, 0, static_cast<int>(m_pages.size()) - 1);
        m_item = 0;
        build(1.f);
    }

    void move(int direction) {
        int const pages = static_cast<int>(m_pages.size());
        m_item += direction;
        if (m_item < 0) {
            m_page = (m_page + pages - 1) % pages;
            m_item = static_cast<int>(m_pages[m_page].items.size()) - 1;
            build(-1.f);
        }
        else if (m_item >= static_cast<int>(m_pages[m_page].items.size())) {
            m_page = (m_page + 1) % pages;
            m_item = 0;
            build(1.f);
        }
        else {
            build(0.f);
        }
    }

    static void text(CCNode* parent, std::string const& value, CCPoint const& at, float scale, ccColor3B color, float width, bool left = false, bool display = false) {
        if (auto* label = makeLabel(value, display, scale, color)) {
            fitLabelToWidth(label, width);
            label->setAnchorPoint(CCPoint(left ? 0.f : 0.5f, 0.5f));
            label->setPosition(at);
            parent->addChild(label, 3);
        }
    }

    static void box(CCDrawNode* node, CCRect const& rect, bool on, float radius = 8.f) {
        drawCurvedRect(node, rect, radius, on ? color4(accentColor(), 70) : panelTint(10), on ? color4(accentColor(), 210) : panelTint(38), 1.f);
    }

    static void art(CCNode* parent, CCDrawNode* node, HelpItem const& item, CCRect const& rect, float scale) {
        float const x = rect.getMidX();
        float const y = rect.getMidY();
        float const w = rect.size.width;
        float const h = rect.size.height;
        float const size = std::clamp(0.56f * scale, 0.36f, 0.56f);
        auto chipBox = [&](CCRect const& area, std::string const& value) {
            box(node, area, false, 5.f);
            text(parent, value, CCPoint(area.getMidX(), area.getMidY()), size * 0.85f, accentColor(), area.size.width - 4.f);
        };
        switch (item.art) {
            case HelpArt::Chip:
            case HelpArt::Button:
                box(node, rect, item.on || item.art == HelpArt::Button);
                text(parent, item.name, CCPoint(x, y), size, item.on ? onSurfaceStrong() : softTextColor(), w - 6.f);
                break;
            case HelpArt::Switch:
                drawCurvedRect(node, rect, 6.f, item.on ? color4(accentColor(), 245) : panelTint(10), item.on ? color4(accentColor(), 255) : panelTint(45), 1.f);
                text(parent, item.name, CCPoint(x, y), size * 0.8f, yesNoInk(item.on), w - 4.f);
                break;
            case HelpArt::Stepper:
                box(node, rect, false);
                chipBox(CCRect(rect.getMinX() + 3.f, rect.getMinY() + 3.f, std::min(30.f, w * 0.2f), h - 6.f), "-");
                chipBox(CCRect(rect.getMaxX() - 3.f - std::min(30.f, w * 0.2f), rect.getMinY() + 3.f, std::min(30.f, w * 0.2f), h - 6.f), "+");
                text(parent, item.name, CCPoint(x, y + h * 0.2f), size * 0.8f, faintTextColor(), w * 0.56f);
                text(parent, item.value, CCPoint(x, y - h * 0.2f), size, onSurfaceStrong(), w * 0.56f);
                break;
            case HelpArt::Mode:
            case HelpArt::Tile: {
                box(node, rect, item.on);
                text(parent, item.name, CCPoint(x, rect.getMaxY() - h * 0.17f), size * 1.1f, onSurfaceStrong(), w - 8.f);
                text(parent, item.value, CCPoint(x, rect.getMaxY() - h * 0.38f), size, item.on ? accentColor() : softTextColor(), w - 8.f);
                bool const mode = item.art == HelpArt::Mode;
                int const columns = mode ? 2 : 4;
                char const* const glyphs[2][4] = { { "-10", "-", "+", "+10" }, { "-5", "+5", "-", "+" } };
                float const each = (w - 10.f - 3.f * (columns - 1)) / columns;
                for (int index = 0; index < 4; ++index) {
                    float const row = mode && index < 2 ? h * 0.30f : h * 0.07f;
                    chipBox(CCRect(rect.getMinX() + 5.f + (index % columns) * (each + 3.f), rect.getMinY() + row, each, h * (mode ? 0.19f : 0.3f)), glyphs[mode][index]);
                }
                break;
            }
            case HelpArt::Bar: {
                drawCurvedRect(node, CCRect(rect.getMinX() + 10.f, y - 4.f, w - 20.f, 8.f), 4.f, panelTint(30), panelTint(50), 1.f);
                float const knob = rect.getMinX() + 10.f + (w - 20.f) * static_cast<float>(std::atof(item.value.c_str()));
                drawCurvedRect(node, CCRect(rect.getMinX() + 10.f, y - 4.f, knob - rect.getMinX() - 10.f, 8.f), 4.f, color4(accentColor(), 255), color4(accentColor(), 0), 0.f);
                node->drawDot(CCPoint(knob, y), 8.f * scale, color4(onSurfaceStrong(), 255));
                break;
            }
            case HelpArt::Info:
                box(node, rect, false, 12.f);
                for (int line = 0; line < 5; ++line) {
                    float const lineY = rect.getMaxY() - h * (0.14f + 0.18f * line);
                    node->drawDot(CCPoint(rect.getMinX() + 14.f, lineY), 3.f, color4(accentColor(), 220));
                    drawCurvedRect(node, CCRect(rect.getMinX() + 26.f, lineY - 3.f, w * (0.7f - 0.09f * (line % 3)), 6.f), 3.f, panelTint(40), panelTint(0), 0.f);
                }
                break;
            case HelpArt::Swatches: {
                float const pitch = (w - SWATCH_HIT * scale) / (THEMES_PER_ROW - 1);
                for (int index = 0; index < THEME_COUNT; ++index) {
                    int const hex = afterdav::THEMES[index].primary;
                    ccColor3B const tint{ static_cast<GLubyte>(hex >> 16), static_cast<GLubyte>((hex >> 8) & 255), static_cast<GLubyte>(hex & 255) };
                    node->drawDot(CCPoint(rect.getMinX() + SWATCH_HIT * 0.5f * scale + (index % THEMES_PER_ROW) * pitch, y + (index < THEMES_PER_ROW ? h : -h) * 0.24f), 10.f * scale, color4(tint, 255));
                }
                break;
            }
        }
    }

    static std::vector<std::string> wrap(std::string const& value, float scale, float width) {
        std::vector<std::string> lines;
        std::string line;
        size_t start = 0;
        while (start < value.size()) {
            size_t end = value.find(' ', start);
            if (end == std::string::npos) {
                end = value.size();
            }
            std::string const word = value.substr(start, end - start);
            std::string const candidate = line.empty() ? word : line + " " + word;
            auto* probe = makeLabel(candidate, false, scale, ccColor3B{ 255, 255, 255 });
            if (!line.empty() && probe && probe->getContentSize().width * probe->getScale() > width) {
                lines.push_back(line);
                line = word;
            }
            else {
                line = candidate;
            }
            start = end + 1;
        }
        if (!line.empty()) {
            lines.push_back(line);
        }
        return lines;
    }

    void build(float direction) {
        this->removeAllChildrenWithCleanup(true);
        m_hits.clear();
        bool const es = uiSpanish();
        auto const& page = m_pages[m_page];
        m_item = std::clamp(m_item, 0, static_cast<int>(page.items.size()) - 1);

        auto* back = makeDrawNode();
        drawCurvedRectFlat(back, CCRect(0.f, DECK_BOTTOM, DECK_WIDTH, DECK_VIEW_HEIGHT), DECK_RADIUS, color4(getUISurfaceColor(), getUIGlass() ? 244 : 255), color4(accentColor(), 140), 1.5f);
        this->addChild(back, 0);
        auto* shell = makeDrawNode();
        this->addChild(shell, 1);
        drawCurvedRect(shell, CCRect(MARGIN, CARD_BOTTOM, SIDEBAR_CARD_W, SIDEBAR_CARD_TOP - CARD_BOTTOM), CARD_RADIUS, panelTint(8), panelTint(22), 1.f);

        std::string section;
        for (int slot = 0; slot < TAB_COUNT; ++slot) {
            int const tab = m_order[slot];
            CCRect const rect = tabSlotRect(slot);
            bool const active = tab == m_tab;
            if (active) {
                section = loc(tabName(tab));
                drawCurvedRect(shell, rect, 12.f, color4(accentColor(), 52), color4(accentColor(), 0), 0.f);
                drawCurvedRect(shell, CCRect(rect.origin.x, rect.origin.y, 5.f, rect.size.height), 0.f, color4(accentColor(), 255), color4(accentColor(), 0), 0.f);
            }
            text(this, tabName(tab), CCPoint(rect.getMidX(), rect.getMidY()), TAB_LABEL_SCALE, active ? accentColor() : faintTextColor(), rect.size.width - 12.f, false, true);
        }
        makeDeckButton(this, tourRect(), es ? "recorrido guiado" : "guided tour", false, false, 0.46f, true);
        makeDeckButton(this, closeRect(), "x", false, true, 0.62f);
        text(this, (es ? "ayuda · " : "help - ") + section, CCPoint(CONTENT_X, HEADER_Y), 0.9f, onSurfaceStrong(), CONTENT_WIDTH - 60.f, true, true);
        text(this, es ? "toca un control de la imagen para saber qué hace" : "tap a control in the picture to learn what it does", CCPoint(CONTENT_X, 349.f), 0.46f, faintTextColor(), CONTENT_WIDTH, true);

        for (int index = 0; index < static_cast<int>(m_pages.size()); ++index) {
            CCRect const rect = chipArea(index);
            box(shell, rect, index == m_page);
            text(this, m_pages[index].title, CCPoint(rect.getMidX(), rect.getMidY()), 0.48f, index == m_page ? onSurfaceStrong() : softTextColor(), rect.size.width - 8.f);
        }

        auto* body = CCNode::create();
        this->addChild(body, 2);
        auto* figure = makeDrawNode();
        body->addChild(figure, 0);
        CCRect const area = figureRect();
        drawCurvedRect(figure, area, CARD_RADIUS, panelTint(6), color4(accentColor(), 70), 1.f);

        float left = 1e5f, right = -1e5f, bottom = 1e5f, top = -1e5f;
        for (auto const& item : page.items) {
            left = std::min(left, item.rect.getMinX());
            right = std::max(right, item.rect.getMaxX());
            bottom = std::min(bottom, item.rect.getMinY());
            top = std::max(top, item.rect.getMaxY());
        }
        float const scale = std::min({ 1.25f, (area.size.width - 24.f) / std::max(right - left, 1.f), (area.size.height - 24.f) / std::max(top - bottom, 1.f) });
        for (auto const& item : page.items) {
            CCRect const rect(
                area.getMidX() + (item.rect.getMinX() - (left + right) * 0.5f) * scale,
                area.getMidY() + (item.rect.getMinY() - (bottom + top) * 0.5f) * scale,
                item.rect.size.width * scale,
                item.rect.size.height * scale
            );
            m_hits.push_back(rect);
            art(body, figure, item, rect, scale);
        }

        auto const& chosen = page.items[m_item];
        CCRect const hit = m_hits[m_item];
        auto* ring = makeDrawNode();
        drawCurvedRectFlat(ring, CCRect(-hit.size.width * 0.5f - 4.f, -hit.size.height * 0.5f - 4.f, hit.size.width + 8.f, hit.size.height + 8.f), 10.f, color4(accentColor(), 0), color4(helpFill(), 255), 2.5f);
        ring->setPosition(CCPoint(hit.getMidX(), hit.getMidY()));
        if (!potatoMode()) {
            ring->runAction(CCRepeatForever::create(CCSequence::create(CCScaleTo::create(0.6f, 1.05f), CCScaleTo::create(0.6f, 1.f), nullptr)));
        }
        body->addChild(ring, 5);

        CCRect const card = detailRect();
        auto* detail = makeDrawNode();
        body->addChild(detail, 1);
        drawCurvedRect(detail, card, CARD_RADIUS, color4(accentColor(), 24), color4(accentColor(), 150), 1.f);
        CCPoint const badge(card.getMinX() + 34.f, card.getMaxY() - 30.f);
        detail->drawDot(badge, 17.f, color4(helpFill(), 255));
        text(body, fmt::format("{}", m_item + 1), badge, 0.6f, helpInk(), 28.f, false, true);
        text(body, chosen.name, CCPoint(card.getMinX() + 62.f, badge.y), 0.74f, onSurfaceStrong(), card.size.width - 90.f, true, true);
        float lineY = card.getMaxY() - 62.f;
        for (auto const& line : wrap(chosen.text, 0.6f, card.size.width - 48.f)) {
            text(body, line, CCPoint(card.getMinX() + 24.f, lineY), 0.6f, softTextColor(), card.size.width - 48.f, true);
            lineY -= 21.f;
        }
        makeDeckButton(body, arrowRect(false), "<", false, false, 0.62f, true);
        makeDeckButton(body, arrowRect(true), ">", true, false, 0.62f);
        text(body, fmt::format("{} / {}", m_item + 1, page.items.size()), CCPoint(arrowRect(false).getMinX() - 40.f, arrowRect(false).getMidY()), 0.52f, faintTextColor(), 70.f);

        if (direction != 0.f) {
            slideIn(body, 36.f * direction, 0.f);
        }
    }
};
