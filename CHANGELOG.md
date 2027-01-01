# EroClient 11.6.0-alpha.40 — Ero FinishCard

## Русский
- Finish Sync принимает ник и ссылку KoG. При ошибке доступны повторный импорт и диагностика этапа, HTTP и CURL без записи секретов.
- На PNG указаны категория KoG, звёзды и стоимость карты по каталогу отдельно от награды за прохождение. Сохраняются метаданные и цвета тела и лап из профиля. Буфер Windows поддерживает PNG и DIB.
- Ero Finish показывает результат по сигналу сервера. Длительность доступна в настройках сессии.
- Отдельная вкладка FinishCard под «Профили». Английские PNG 1200×400, цвета категорий, текст без изображения Tee, сетка с прокруткой и новые результаты сверху. Старые карточки обновляются в фоне без повторного импорта. Нажмите карточку для увеличения. ПКМ открывает копирование, избранное, папку и удаление. Режим сохранения выбирается в списке. Автокопирование удалено. Импорт KoG запускается по ссылке на профиль и требует подтверждения. Одна запись на результат карты, без подстановки неподтверждённых очков и сложности.
- Таймер заморозки использует тот же отсчёт, что и полоска. Цифры скрываются внутри фриза, при бессрочной заморозке и после оттаивания.
- В разделе «Визуал → Карта» можно независимо скруглять внешние углы тайлов карты и блоков Entities. Опасные тайлы Entities сохраняют форму.
- В разделе «Визуал → Эффекты» доступны Dissolve, Sakura, Frost и Pixel с предпросмотром. По умолчанию остаётся классический эффект смерти.
- «Мой GameSkin» поддерживает оттенок, прозрачность, яркость и насыщенность отдельных спрайтов, сравнение и сброс. Старые наборы и исходные PNG сохраняются.
- Обновлены анимации запуска и переходы между меню и игрой. Подключение и управление не ждут завершения анимации.

## English
- Finish Sync accepts a nickname or KoG profile link. Retry directly after errors with stage, HTTP and CURL diagnostics without logging secrets.
- KoG cards show category, stars and catalog price separately from earned points. Profile body and feet colors and card metadata persist across restarts. Windows clipboard supports PNG and DIB.
- Ero Finish displays server-confirmed results. Adjust the duration in session settings.
- FinishCard now sits below Profiles. English 1200×400 PNGs, category accents, native text without Tee artwork and a scrollable grid with newest results first. Existing cards refresh in the background without reimporting. Click to preview. Right-click to copy, favorite, open the folder or delete. Pick a save mode from the dropdown. Automatic copying has been removed. Preview KoG profile results before importing. One entry per map result, without inferred rewards or difficulty.
- Freeze digits now use the bar’s countdown and disappear inside freeze, during indefinite freeze and after thawing.
- Under World visuals → Map, adjust outer corners of map tiles and solid Entities independently. Hazard symbols retain their shape.
- Preview Dissolve, Sakura, Frost and Pixel under World visuals → Effects. Classic death effects remain the default.
- My GameSkin now supports per-sprite hue, opacity, brightness, saturation, comparison and reset. Existing recipes and source PNGs are preserved.
- Refined startup and menu-to-game transitions run without holding up connections or input.

# EroClient 11.6.0-alpha.39 — Ero Gameplay Indicators

## Русский
В настройках EroClient → Визуал → Игроки
- Выберите полоску, цифры или отключите таймер. Цифры показывают оставшееся время в секундах, ∞ обозначает бессрочную заморозку.
- Настройте стиль, размер, цвет, прозрачность и видимость таймера. При скоплении игроков подписи раздвигаются. Доступна плавная смена цвета при разморозке.
- Отрегулируйте прозрачность своего и чужих крюков по отдельности. У существующих эффектов заморозки появились оттенки для своего Tee, команды и остальных игроков.
- Изменения касаются отображения. Игровая механика, ввод и сетевой протокол сохранены.

## English
In EroClient → Visual → Players
- Choose the original bar, a countdown in seconds or no indicator. Indefinite freeze is shown as ∞ in digits mode.
- Adjust style, size, color, opacity and visibility. Crowded labels move apart. An optional color transition highlights thawing.
- Set separate opacity for your hook and other players’ hooks. Existing freeze effects now support individual hues for yourself, teammates and other players.
- Display only. Gameplay, input and network protocol are unchanged.

# EroClient 11.6.0-alpha.38 — Cleanup & Stability

## Русский
- Упрощены параметры камеры, фонов, звука, табло, шрифтов HUD и переподключения. Панель мониторинга учитывает отдельные индикаторы FPS и пинга.
- Убраны Presence, история встреч, шаблоны команды и расширенный разбор попыток. Основная статистика сессии и друзья сохранены.
- Прогресс карты больше не оценивается по расстоянию. Без подтверждения отображается неизвестное значение.

## English
- Simplified camera, background, audio, scoreboard, HUD font and reconnect controls. Monitoring respects standalone FPS and ping indicators.
- Removed Presence, encounter history, team templates and detailed run reviews. Core session statistics and friends remain available.
- Map progress no longer relies on distance estimates. Unconfirmed progress is shown as unknown.

# EroClient 11.6.0-alpha.37 — Long Session & Graphics Compatibility

## Русский
- При отключении освобождаются текстуры и слои карты. После закрытия Market освобождается память предпросмотра.
- На OpenGL 2.1 и 3.0 исправлена цветокоррекция карты и Entities. Размытие декоративного фона больше не переносится на соседние слои.
- Скрытые части ников и пустые названия кланов больше не требуют обновления текста каждый кадр.
- Снижено число повторных эффектов удара молота и зацепа крюка при коррекции позиции. Исправлен преждевременный показ прыжка дамми. Сглажены встречные коррекции других игроков.

## English
- Disconnecting releases map textures and layers. Closing Market frees preview storage.
- Fixed map and Entities color adjustments on OpenGL 2.1 and 3.0. Background blur no longer spills onto adjacent layers.
- Hidden nameplate elements and empty clans no longer trigger text updates every frame.
- Reduced duplicate hammer and hook effects after position corrections. Fixed premature dummy jump effects and smoothed reversals in remote player corrections.

# EroClient 11.6.0-alpha.36 — Performance, Network & Gores Quality

## Русский
- **Gores Mode.** Исправлены потеря клика при возврате к пистолету и сброс выбранного оружия при отпускании другого бинда. Выбор оружия больше не перезаписывает направление крюка в Input+.
- **Защита прохождения.** В настройках Gores можно включить подтверждение выхода и смены команды при активном таймере забега. По умолчанию выключено.
- **Камера и прицел.** При заморозке смещение камеры плавно уменьшается. Исправлено отображение крюка при смене цели. Fast Input и отправляемый ввод используют единый расчёт координат.
- **Сеть.** Ускорена распаковка крупных обновлений снимков. Устаревшие части снимков отбрасываются раньше. Частота отправки ввода не менялась.
- **Рендеринг.** Объединены совместимые команды отрисовки, ограничена загрузка скинов за кадр. На программном Mesa снизился 1% Low на обоих рендерах, а на Vulkan также снизился средний FPS. На физической видеокарте результаты не проверены.

## English
- **Gores Mode.** Fixed missed clicks while returning to the gun and direct weapon selection being cleared on release of another bind. Selection taps now preserve pending hook aim in Input+.
- **Run protection.** Enable confirmation before disconnecting or switching teams during a timed run in Gores settings. Off by default.
- **Camera and aim.** Camera lead fades on freeze. Hook rendering handles target changes. Fast Input and outgoing input use the same aim coordinate conversion.
- **Network.** Faster decoding of dense snapshot deltas and earlier rejection of stale snapshot chunks. Input send rate is unchanged.
- **Rendering.** Compatible draws are batched and skin uploads are limited per frame. Software Mesa tests showed lower 1% lows on both renderers and lower average FPS on Vulkan. Hardware GPU performance remains unverified.

# EroClient 11.6.0-alpha.35 — Asset, Audio, Typography & Animation Quality

## Русский
- **Ресурсы.** Сборка GameSkin, Particles и Tee сохраняет больше деталей. Улучшена обработка прозрачных краёв и соседних спрайтов. Исходные PNG остаются без изменений.
- **Звук.** Добавлены направленный и мягкий режимы, баланс громкости и сглаживание резких обрывов.
- **Оформление → Шрифты.** Раздельные шрифты интерфейса, чата, ников, HUD и показателей, интервалы, тени и предпросмотр.
- **Визуал → Игроки.** Плавная смена оружия и вращение при взмахах молота и ниндзя. Кадры вспышек привязаны к игровому времени. Прицел и выстрелы остаются мгновенными.
- Новые режимы выключены по умолчанию. Сохраняются настройки и рецепты Alpha.34. Тестовая версия Windows x64. Проверки на физических GPU и заполненном сервере не завершены.

## English
- **Assets.** GameSkin, Particles and Tee mixes preserve more detail and improve transparent edges and sprite isolation. Original PNGs stay intact.
- **Audio.** Directional and soft positioning, crowd balancing and smoother sample stops.
- **Visual design → Fonts.** Separate faces for UI, chat, nameplates, HUD and metrics, with spacing, shadows and live previews.
- **World visuals → Players.** Optional weapon switch animation and smoother hammer and ninja swings. Muzzle frames follow game time. Aim and firing remain immediate.
- New modes default to off. Alpha.34 settings and recipes are retained. Windows x64 test build. Physical GPU and full-server testing remain outstanding.

# EroClient 11.6.0-alpha.34 — My Tee & Freeze Effects

## Русский
- В Ero Market появился «Мой Tee». Собирайте тело, лапы, руки и глаза из установленных скинов, меняйте оттенки и проверяйте шесть эмоций. Доступны избранное, поиск, четыре именованных набора и экспорт PNG в папку skins. Сборка остаётся локальной. Другим игрокам нужен тот же скин.
- GameSkin Mix и Particles Mix исключают промежуточные mix_* и объединяют совпадающие по пикселям компоненты. Рецепты и избранное сохраняются.
- В разделе «Визуал → Игроки» появились иней, кристаллы и ледяное свечение с предпросмотром. По умолчанию оставлено стандартное отображение.

## English
- Build a local skin in Market → My Tee using installed bodies, feet, hands and eyes. Preview six expressions, tint parts, search, star favorites, name four sets and export a PNG to skins. Other players need the same skin to see it.
- GameSkin Mix and Particles Mix skip intermediate mix_* files and group pixel-identical components without rewriting recipes or favorites.
- Preview frost, crystals and ice glow under Visual → Players. Standard rendering remains the default.

# EroClient 11.6.0-alpha.33 — Soft Keys

## Русский
- В настройках звука появились четыре набора с мягкими нажатиями. A · Ceramic, B · Magnetic, C · Soft Body и D · Soft Tap. В каждом по четыре варианта для 37 игровых событий и нажатий клавиш.
- «Слушать» на карточке воспроизводит зацеп крюка без смены набора. «Применить» меняет набор целиком. В разделе «Мой звук» можно смешивать события, выбирать звучание кнопок и сохранять до восьми миксов.
- Звуки клавиш в игре выключены по умолчанию. Они используют громкость интерфейса и отключаются вместе с ним.
- Классические звуки, Competitive и импортированные файлы сохранены. В существующих миксах Sakura заменена на Ceramic, Flow на Magnetic, Midnight на Soft Body, Crystal на Soft Tap.
- Проверены декодирование Opus, совместимость формата миксов и расположение настроек. Задержка до физического аудиовыхода не измерялась.

## English
- Four sound packs are available in Sound settings. A · Ceramic, B · Magnetic, C · Soft Body and D · Soft Tap each offer four variations for 37 game events and key presses.
- Listen on a card previews the hook attachment without changing the active bank. Apply selects the whole pack. My sound lets you combine events, choose button sounds and save up to eight mixes.
- Gameplay key sounds are off by default and respect interface volume and mute.
- Classic, Competitive and imported files are preserved. In existing mixes Ceramic replaces Sakura, Magnetic replaces Flow, Soft Body replaces Midnight and Soft Tap replaces Crystal.
- Opus decoding, mix format compatibility and settings layout checked. Physical audio output latency has not been measured.

# EroClient 11.6.0-alpha.32 — Ero Market Mix UX

## Русский
- В Market откройте «Мой GameSkin» или «Мои частицы». Слева выберите элемент, в центре сравните его в установленных наборах, справа проверьте выбор и сохраните результат.
- Три размера карточек, горизонтальная лента со стрелками и прокруткой, отдельная позиция для каждой категории. Звезда сохраняет избранный спрайт.
- Поиск понимает русские и английские названия, авторов, ключевые слова категорий, распространённые синонимы, транслитерацию и ошибки раскладки. Сначала идут точные совпадения. Доступность метаданных зависит от источника.
- Все четыре слота можно переименовать. Сохранённые рецепты Alpha.31 совместимы. Миниатюры загружаются по мере необходимости. Оригинальные PNG остаются без изменений.

## English
- Open My GameSkin or My particles in Market. Choose a sprite on the left, compare installed sets in the center, then preview and save your choice on the right.
- Three card sizes, a horizontal filmstrip with arrow and wheel controls, and separate scroll positions for each category. Star individual sprites to keep them in Favorites.
- Search by name, author or category keywords in English or Russian. Exact matches come first, with support for typos, common synonyms, transliteration and keyboard layout errors. Metadata depends on the source.
- Rename any of the four slots. Alpha.31 recipes remain compatible. Thumbnails load on demand and original PNGs stay intact.

# EroClient 11.6.0-alpha.31 — Customization & Quality

## Русский
- В Market откройте «Мой GameSkin» или «Мои частицы». Соберите набор из установленных текстур, проверьте предпросмотр и сохраните в один из четырёх слотов каждого редактора. Для искр используются текстуры Extras. Исходные PNG остаются без изменений.
- В «Управлении» можно отдельно задать чувствительность мыши для Тии, дамми и наблюдателя. Ноль сохраняет прежнюю чувствительность.
- В браузере включите «По картам», чтобы раскрывать серверы одной карты вместе. Нажмите на доступную миниатюру DDNet для увеличения. Файл карты не загружается.
- Тестовая версия для Windows x64. Перед обновлением сохраните копию конфигурации.

## English
- Open My GameSkin or My particles in Market to mix installed textures. Preview your selection and save up to four sets per editor. Sparks use Extras textures. Original PNG files remain unchanged.
- Set separate mouse sensitivities for your Tee, dummy and spectator in Controls. Zero keeps the existing sensitivity.
- Enable Group by map in the server browser to expand matching servers together. Click an available DDNet thumbnail to enlarge it without downloading the map.
- Windows x64 preview build. Back up your configuration before updating.

# EroClient 11.6.0-alpha.30 — Ero Clarity

## Русский
- «Визуал → Наложение» — отдельная коррекция цвета и фильтрация стандартных тайлов, наборов Market и собственных PNG. Размытие фона Entities не затрагивает блоки и номера телепортов.
- При отключённых эффектах Clarity используется исходный путь рендера. Размытие параллакса переведено на одну выборку из уменьшенной текстуры.
- В настройках EroClient появился раздел «Визуал» с поиском и сбросом отдельных групп. По умолчанию сохраняется привычное отображение.
- Карта — яркость, контраст, насыщенность, прозрачность фоновых слоёв и фильтрация текстур. Мягкий фон работает с текстурами параллакса. Передний план остаётся непрозрачным там, где он закрывает объекты.
- Entities — прозрачность по типам тайлов, узоры и масштабирование существующей обводки.
- Игроки и эффекты — двухцветный контур своего Tee, разнесение ников, насыщенность Tee, оружия и частиц. В толпе можно уменьшать количество декоративных искр.
- Стабилизатор камеры сглаживает смещение без повторной фильтрации позиции Tee.
- Тестовая версия для Windows x64. Для эффектов шейдеров используйте OpenGL 3.3 или Vulkan. Сохраните копию конфигурации перед обновлением.

## English
- World visuals → Entities now has independent color controls and sampling for default, Market and imported PNG sets. Entity background blur leaves blocks and teleport numbers sharp.
- Disabled Clarity effects use the original rendering path. Parallax blur now samples a reduced mip level once per fragment.
- New World visuals category with searchable settings and per-group resets. All effects are optional and off by default.
- Map brightness, contrast, saturation, background layer opacity and texture filtering. Soft background filters parallax textures only. Foreground occluders keep their original opacity.
- Entities adds per-type tile opacity, block patterns and screen-scaled outlines.
- Players and effects add a dual-tone local Tee outline, stacked nameplates, separate Tee, weapon and particle saturation and optional crowd-based sparkle reduction.
- Camera stabilization now smooths the offset without filtering the Tee position again.
- Windows x64 preview. Use OpenGL 3.3 or Vulkan for shader effects. Back up your configuration before updating.

# EroClient 11.6.0-alpha.29 — Ero Camera

## Русский
- В разделе «Игра → Камера» доступны смещение по скорости, стабилизация, отключение смещения при заморозке и возврат камеры при возрождении и резких перемещениях. Для фиксации смещения назначьте клавишу и удерживайте её.
- Панель поверх игры позволяет настраивать камеру на совместимых серверах. По умолчанию эффекты выключены. Изменения касаются только отображения.
- В разделе «Оформление → Интерфейс» добавлены кольцо и ромб с выбором цвета. Размер использует существующую настройку игрового курсора. Обновлены оформление подключения и анимации игровых окон.
- Тестовая версия для Windows x64. Перед обновлением сохраните копию конфигурации. Интеграция профиля KoG в эту сборку не входит.

## English
- Game → Camera adds velocity lead, stabilization, freeze suppression and recentering on respawn or abrupt position changes. Assign and hold a key to lock the offset.
- Tune the view over live gameplay on compatible servers. Camera effects are optional, off by default and affect rendering only.
- Visual design → Interface adds tinted ring and diamond cursors using the existing in-game cursor scale. Refined connection screens and in-game window animations.
- Windows x64 test build. Back up your configuration before updating. KoG profile integration is not included.

# EroClient 11.6.0-alpha.28 — Performance & Quality

## Русский
- Скины загружаются небольшими очередями. Повторные обращения переиспользуют записи списка. Сокращено время на загрузку текстур за кадр.
- В настройках графики новое разрешение нужно подтвердить за 15 секунд. При отмене или потере фокуса возвращается прежнее разрешение.
- Меню запоминает последнюю вкладку каждой категории. Улучшены прокрутка, обработка Esc и взаимодействие чата, TAB и наблюдателя.
- Esc оставляет черновик изменений HUD. Возобновите его в настройках HUD. Изменения применяются только после сохранения. Автоскрытие сообщений Ero Chat можно отключить.

## English
- Skin loading uses bounded batches and reuses recent entries. Texture uploads have a smaller frame budget.
- Confirm resolution changes within 15 seconds. Cancel or switch away to restore the previous resolution.
- Settings remember the last tab per category. Improved scrolling, Escape handling and coordination between chat, scoreboard and spectator controls.
- Escape preserves unfinished HUD edits. Resume the draft from HUD settings and save explicitly to apply it. Ero Chat message auto-hide is optional.

# EroClient 11.6.0-alpha.27 — Market & Notifications

## Русский
- Ero Market загружает миниатюры TeeData в фоне и сохраняет их отдельно от оригиналов. При недоступности миниатюры клиент пробует оригинал. Повторить загрузку можно с карточки.
- При переходах между категориями сохраняются поисковый запрос, страница и прокрутка. Установка и ошибки отображаются на карточке.
- Короткие уведомления используют цвета активной темы, иконки и Ero Motion. Повторы объединяются. Важные подтверждения остаются интерактивными.

## English
- Ero Market loads TeeData previews in the background and caches them separately from original assets. Missing previews fall back to the original. Retry failed loads from the card.
- Category navigation preserves searches, pages and scrolling. Cards show installation and error states.
- Compact notices use theme colors, icons and Ero Motion. Repeated messages are grouped. Important confirmations remain interactive.

# EroClient 11.6.0-alpha.26 — Simplified Settings

## Русский
- В «Диагностике» собраны сетевые показатели и журнал событий BlackBox. Резервные копии и разбор ошибок доступны в «Восстановлении».
- В «Сессии» и мониторинге сначала видны основные показатели. Подробности открываются по запросу.
- Уведомления об упоминаниях, тайм-ауте и команде собраны вместе. Громкость, музыка, звуки интерфейса и звуковые наборы находятся в разделе «Звук».
- Оформление чата и виджетов настраивается в редакторе HUD во время игры. В разделе «Система» можно проверить назначения клавиш и конфликты.
- Сокращена справка. Сохранены имена параметров и переходы из старых настроек.

## English
- Diagnostics brings together network statistics and BlackBox events. Find backups and error reports in Recovery.
- Session and monitoring show essential metrics first, with details on demand.
- Mentions, timeout and team alerts share a page. Sound groups volume, music, UI audio and sound packs.
- Edit chat and widget appearance in the in-game HUD editor. Review shortcuts and conflicts under System.
- Shorter help, with existing configuration keys and legacy settings routes preserved.

# EroClient 11.6.0-alpha.25 — Player

## RU
- Обновили центральную часть вкладки «Игрок». Переключатель «Игрок / Дамми» и поля имени и клана собраны в одной бордовой панели.
- Сетка флагов подстраивается под ширину окна. Выбранный флаг выделен рамкой, при наведении появляется подсказка с названием страны.
- Ищите страну по коду, русскому или английскому названию. Ctrl+F переводит фокус в поиск. Счётчик показывает число совпадений.

## EN
- The Player tab groups the Player / Dummy switch and the name and clan fields in a compact burgundy panel.
- The flag grid adapts to the window width. A border marks the selected flag. Hover over a country flag to see its name.
- Search by code or by country name in English or Russian. Press Ctrl+F to focus search and see how many flags match.

# EroClient 11.6.0-alpha.24 — Ero Chat 2.0

## RU


- В игре откройте «Настройки → EroClient → HUD → Настроить HUD» и выберите Ero Chat. Перетаскивайте чат за середину, а границы и углы — для изменения размеров.
- Выберите «Минимализм», Bubble или «Классический». Настройте шрифт, прозрачность текста, фона и поля ввода прямо поверх игры.
- В «Дополнительно» доступны интервал, скругление, обводка, цвета, количество сообщений и время показа. Длительность затухания задаётся в десятых долях секунды.
- Оцените изменения по примерам сообщений. Сброс действует только на выбранный виджет. Сохраните результат или отмените правки.
- Исправлен повторный запуск анимации ввода каждый кадр. Сохранены восемь пейзажей Ero Backgrounds и исправления эффектов.

## EN


- In game, open Settings → EroClient → HUD → Configure HUD and select Ero Chat. Drag inside to move, or drag an edge or corner to resize.
- Choose Minimalism, Bubble or Classic. Adjust the font and the opacity of text, background and input field independently.
- Advanced controls include spacing, rounding, outline, colors, message count, hold time and fade duration in tenths of a second.
- Preview sample messages, reset just the selected widget, then save or cancel.
- Fixed the chat input animation restarting every frame. Includes the eight new Ero Backgrounds landscapes and particle fixes.

# EroClient 11.6.0-alpha.23 — Tee & Gores Gun Support

## RU

- **Tee**. Предпросмотр, эмоции, цвета и настройки скинов объединены в компактные группы. Поиск расположен над галереей. Для игрока и дамми сохранены отдельные настройки.
- **Игра**. Действия персонажа и управление подключением разделены. Отключение выделено приглушённым красным цветом.
- **Ero Gores 2.2**. В настройках ЛКМ можно включить выбор пистолета двойным или тройным кликом. Первый клик сохраняет действие молота. Последний выбирает пистолет. Стрельба — отдельным нажатием после переключения. Для возврата выберите молоток. По умолчанию функция выключена. Соблюдайте правила сервера.
- **Благодарности Ero**. Первым указан главный разработчик kuseqw со скином kitty_cammo.
- **Seamless Update**. Ручная проверка запрашивает свежий манифест без ETag. Срок автоматического кеширования сокращён до двух минут. Исправление действует после установки этой версии.

## EN

- **Tee**. A compact preview, expressions, colors and skin options sit above a searchable gallery. Player and dummy settings remain independent.
- **Game**. Character and connection actions are grouped separately. Disconnect has a muted red accent.
- **Ero Gores 2.2**. Enable double or triple click under the left-click option to select the gun. The first click keeps the hammer action. The last click selects the gun. Press again after switching to shoot manually. Select the hammer to return. Off by default. Follow server rules.
- **Ero credits**. Lead Developer kuseqw appears first with the kitty_cammo skin.
- **Seamless Update**. Manual checks request a fresh manifest without an ETag. Automatic cache lifetime is now two minutes. This fix takes effect after installing this version.

# EroClient 11.6.0-alpha.22 — Players & Server Info

## RU

- **Игроки**. Поиск по нику и клану, счётчик и фильтры друзей и заглушённых. Компактные строки показывают Tee, флаг и клан. Кнопки + и − управляют дружбой. Чат и эмоции отключаются отдельно.
- **Быстрые действия**. ПКМ по игроку открывает ответ, управление дружбой, заглушение и копирование ника. Ответ подставляет ник в черновик. Левый клик сохраняет прежние действия Ero Friends.
- **Информация**. Карточки карты, режима, игроков и пинга. Адрес можно скопировать отдельно от полной информации. Сообщение сервера переносится и прокручивается в своей панели.
- Обе вкладки используют активную тему и Ero Motion. Новых настроек нет.

## EN

- **Players**. Search by nickname or clan and filter friends or muted players. Compact rows keep the Tee, flag and clan visible. Use + or − to manage friends. Chat and emoticons have separate controls.
- **Quick actions**. Right-click to reply, manage friendship, mute or copy a nickname. Reply inserts the nickname into your draft. Left-click retains the existing Ero Friends actions.
- **Server info**. Map, mode, players and ping appear in compact cards. Copy the address separately or copy the full details. The server message wraps and scrolls in its own panel.
- Both tabs follow the active theme and Ero Motion. No new settings.

# EroClient 11.6.0-alpha.21 — Menu, Spectator & Chat

## RU

- **Редактор главного меню**. Откройте «Настройки → EroClient → Оформление → Интерфейс → Настроить главное меню». Перетаскивайте кнопки, меняйте масштаб и используйте привязку. Пересекающиеся кнопки сохранить нельзя.
- **Better Spectator**. Поиск открывается по нажатию колеса мыши. Повторное нажатие закрывает список. Клавишу можно изменить в разделе «Игра».
- **Ero Chat 2.0**. Компактный ввод, плавная каретка, прокрутка с сохранением позиции и счётчик новых сообщений. Назначьте клавишу курсора в «Общение → Чат». ПКМ по нику открывает ответ, управление дружбой и копирование ника. End возвращает к последним сообщениям. Классический чат доступен.
- **Настройки**. Справа появились три группы без дополнительных переходов.

## EN

- **Main menu editor**. Open Settings → EroClient → Appearance → Interface → Customize main menu. Drag, scale and snap buttons. Overlapping layouts cannot be saved.
- **Better Spectator**. Click the middle mouse button to open or close the player search. Rebind it under Game. Entering spectator mode no longer opens search.
- **Ero Chat 2.0**. Compact input, animated caret, anchored scrolling and an unread counter. Bind the chat cursor under Communication → Chat. Right-click a nickname to reply, manage friendship or copy the name. End jumps to the latest messages. Classic chat remains available.
- **Settings**. Three visual groups keep the original tabs one click away.

# EroClient 11.6.0-alpha.20 — Market & Accessibility

## 🇷🇺 Ero Market 3.0 и доступность

- В Market остались каталог TeeData, поиск, предпросмотр в карточке, установка, библиотека, избранное, загрузки и коллекции.
- Убраны встроенные редакторы ресурсов и главного меню. Пользовательские PNG и наборы сохраняются. При импорте старого набора его раскладка главного меню игнорируется.
- В «Оформление → Доступность» доступны фильтры цветов интерфейса, контрастность, снижение вспышек и визуального шума. В Ero Motion можно отключить переходы между меню, подключением и игрой. HUD Studio сохранён.

Тестовая версия для Windows x64. Если вы использовали внутреннюю сборку с тем же номером, установите новый ZIP вручную после резервного копирования настроек. Автообновление рассчитано на переход с Alpha.19. Нативные тесты Windows и Vulkan ещё не проведены.

## 🇬🇧 Ero Market 3.0 and accessibility

- Browse TeeData, search, preview and install assets. Library, favorites, downloads and collections remain available.
- Removed the built-in asset and home screen editors. Existing PNG files and sets are preserved. Legacy home layouts are ignored on import.
- Accessibility includes interface color filters, contrast and reduced flashes and decoration. Ero Motion controls transitions between menus, connecting and playing. HUD Studio remains available.

Windows x64 test candidate. If you used the internal build with the same version, back up settings and install the replacement ZIP manually. Automatic updates target Alpha.19. Native Windows and Vulkan tests are pending.

# EroClient 11.6.0-alpha.19 — Spectator, Mentions & HUD

## 🇷🇺 Наблюдение, упоминания и HUD

- **Spectator+** открывается при входе в наблюдение. Нажмите колесо, чтобы открыть или закрыть список. Выбирайте игрока стрелками и Enter, мышью или по точному нику. До четырёх недавно просмотренных игроков показываются первыми. Полоска отмечает текущую камеру.
- **Mention+** в HUD → Уведомления Ero. На выбор доступны отключение, знак над Tee, компактное уведомление с именем и оба способа. По умолчанию включён знак. Интервал между визуальными уведомлениями — три секунды.
- **HUD Studio**. Фиксируйте положение отдельных элементов. Направляющие подсказывают, когда элемент приближается к краю или центру. Сохраните изменения или отмените их клавишей Esc.
- **Настройки**. Рядом с поиском находятся фильтры избранных и изменённых быстрых настроек. Откройте «Закрепить настройки», нажмите звезду у нужной строки. Значок сброса возвращает значение по умолчанию после подтверждения.

Тестовая версия для Windows x64. Сохраните копию настроек перед обновлением.

## 🇬🇧 Spectator, mentions and HUD

- **Spectator+** opens when you start spectating. Middle-click to toggle it. Use arrows and Enter, click a player or type an exact nickname. Up to four recently watched players appear first. A stripe marks the current target.
- **Mention+** under HUD → Ero Notifications offers off, mark only, a compact sender notice or both. Mark only is the default. Visual alerts have a three-second cooldown.
- **HUD Studio**. Lock individual positions. Guides appear near the edges and center. Save or cancel with Esc.
- **Settings**. Filter favorite and changed quick settings next to search. Open Manage pins to star a row. The reset icon restores its default after confirmation.

Windows x64 test build. Back up your settings before updating.

# EroClient 11.6.0-alpha.18 — Spectator & HUD Studio 2.0

## 🇷🇺 Наблюдение и HUD Studio 2.0

- **Ero Spectator+**. Откройте список наблюдения и введите ник. Точное уникальное совпадение переключает камеру. Колесо прокручивает список, Enter выбирает первый видимый результат, Esc закрывает окно. Доступны свободная камера и обычный список.
- **Прохождение карты**. Включите виджет в HUD. Знак ~ обозначает оценку по контрольным точкам или собственному завершённому маршруту текущей сессии. Прочерк означает, что данных недостаточно. 100% появляется только после подтверждения финиша сервером.
- **HUD Studio 2.0**. В редакторе 16 элементов, включая чат Ero, скорость, угол, данные дамми и часы. Сохранены привязки и индивидуальный сброс. Отключение чата Ero возвращает классический режим.
- **Mention+**. В HUD → Уведомления Ero можно включить красный знак с обводкой над своим Tee и настроить цвет, размер и длительность. Пульсация следует настройке анимаций.

Тестовая версия Windows x64. Перед обновлением сохраните копию настроек.

## 🇬🇧 Spectator & HUD Studio 2.0

- **Ero Spectator+**. Type a nickname in the spectator selector. A unique exact match switches cameras. Scroll with the wheel, press Enter for the first visible result or Esc to close. Free camera and the classic selector remain available.
- **Map progress**. Enable the widget under HUD. A tilde marks estimates from checkpoints or a completed local route in this session. A dash means insufficient data. Only a server-confirmed finish shows 100%.
- **HUD Studio 2.0**. Edit 16 elements including Ero Chat, speed, angle, dummy metrics and local time. Snapping and individual reset remain available. Disabling Ero Chat restores classic chat.
- **Mention+**. Enable a red outlined mark above your Tee under HUD → Ero Notifications. Change its color, size and duration. Pulsing follows the animation setting.

Windows x64 test build. Back up your settings before updating.

# EroClient 11.6.0-alpha.17 — Minimal Settings

## 🇷🇺 Настройки EroClient

В **Настройках → EroClient** сохранены восемь разделов и поиск **Ctrl+K**. В правой колонке активная вкладка отмечена полоской. Переключатели и ползунки стали крупнее. На узких экранах палитра переходит под галерею. Для встроенных тем добавлены русские названия.

Закрепление, сброс с подтверждением и переход к дополнительным настройкам находятся в одной строке там, где доступны. Настройки Alpha.16 совместимы. Перед обновлением сохраните копию конфигурации. Тестовая версия для Windows x64.

## 🇬🇧 EroClient settings

**Settings → EroClient** keeps all eight categories and **Ctrl+K** search. The right sidebar marks the active tab with a thin line. Switches and sliders are larger. On narrow screens the palette moves below the gallery. Built-in themes have Russian display names.

Pinning, confirmed reset and advanced options share one row where available. Alpha.16 settings remain compatible. Back up your configuration before updating. Windows x64 prerelease.

# EroClient 11.6.0-alpha.16 — Ero Settings Redesign

## 🇷🇺 Ero Settings — восемь категорий

Откройте **Настройки → EroClient**. Справа остаются 16 исходных вкладок DDNet/TClient. Внутри EroClient доступно 45 подвкладок с подсказками на русском и английском языках. Для поиска по всем настройкам нажмите **Ctrl+K**.

- **Оформление и Игра.** Миниатюры, группы настроек ввода и параметры AntiPing получили общие заголовки и кнопки. Значок со стрелкой возвращает исходные значения в соответствующей группе.
- **HUD и Производительность.** Обновлены карточки виджетов и команды, мониторинг, диагностика и сравнение параметров оптимизации. Редактор HUD по-прежнему открывается в игре.
- **Общение и Звук.** Настройки перевода входящих сообщений и черновиков разделены. Обновлены элементы выбора звуков и настройки музыки.
- **Профили и Система.** Карточки профилей отмечают текущий выбор. Перед сбросом модуля можно проверить изменения и отменить действие.

На узких экранах группы располагаются друг под другом. Широкие таблицы и предупреждения занимают всю строку. Сохранены конфиги Alpha.15, темы, Ero Motion и канал обновлений. Windows x64, OpenGL / Vulkan. Проверено 480 расчётных вариантов навигации. Отображение, ввод и частоту кадров необходимо проверить на Windows.

## 🇬🇧 Ero Settings — eight categories

Open **Settings → EroClient**. The original 16 DDNet/TClient tabs stay on the right. All 45 EroClient subpages have English and Russian hints. Press **Ctrl+K** for global search.

- **Visual design and Game.** Theme previews, input groups and AntiPing share headings and controls. Arrow icons reset the corresponding settings.
- **HUD and Performance.** Refined widget and team cards, monitoring, diagnostics and the optimizer comparison. The live HUD editor remains available in game.
- **Communication and Sound.** Incoming and draft translation settings have separate sections. Updated sound selection and music controls.
- **Profiles and System.** Profile cards highlight the selection. Module resets retain their review and confirmation step.

Groups stack on narrow displays. Wide tables and notices retain full rows. Alpha.15 configuration, themes, Ero Motion and the update channel are preserved. Windows x64, OpenGL / Vulkan. 480 navigation layouts checked mathematically. Native Windows rendering, input and frame rate still need verification.

# EroClient 11.6.0-alpha.15 — Ero Settings Layout

## 🇷🇺 Настройки EroClient и DDNet/TClient

- Справа снова доступны все 16 исходных вкладок. Категории EroClient открываются слева только во вкладке **EroClient**.
- **HUD → Виджеты HUD** объединяет индикаторы, таймер, видимость и оформление выбранного виджета. Кнопка «Настроить HUD» открывает редактор поверх игры при подключении к серверу.
- Карточки HUD, уведомлений и звука располагаются в две колонки и перестраиваются в одну при нехватке места. Сброс в карточке относится к её параметрам.
- **Ctrl+K** ищет по всем вкладкам на русском и английском языках. Сохранены темы, Ero Motion, параметры виджетов и канал обновлений.

Windows x64 · OpenGL / Vulkan. Проверена расчётная геометрия навигации на десяти разрешениях. Визуальная проверка на Windows и измерения FPS ещё нужны.

## 🇬🇧 EroClient and DDNet/TClient settings

- All 16 original tabs are back on the right. The left category bar appears only inside **EroClient**.
- **HUD → HUD widgets** groups indicators, timers, visibility and the selected widget’s appearance. Use Configure HUD while connected to open the live editor.
- HUD, notification and audio groups use two columns when space permits and stack on narrow screens. Card resets affect their own settings.
- **Ctrl+K** searches across tabs in English and Russian. Themes, Ero Motion, widget preferences and the update channel are preserved.

Windows x64 · OpenGL / Vulkan. Navigation geometry was checked mathematically at ten resolutions. Native Windows visual checks and FPS measurements are pending.

# EroClient 11.6.0-alpha.14 — Ero Settings 3.0

## 🇷🇺 Настройки EroClient 3.0

- **Восемь категорий.** Оформление, Игра, HUD, Производительность, Общение, Звук, Профили и Система. Подвкладки открываются напрямую. Редкие параметры доступны через «Дополнительно».
- **Поиск по Ctrl+K.** Поле всегда вверху. Результаты показывают категорию и подвкладку. Поиск поддерживает русский и английский языки.
- **Темы и элементы управления.** Миниатюры показывают цвета панелей и акцента. Сохранены избранное, пользовательские темы и Ero Motion.
- **HUD → Настроить HUD** открывает живой редактор в игре. Ручная проверка обновлений находится в «Системе».

Windows x64 · OpenGL / Vulkan. Сохранены идентификаторы настроек Alpha.13. Геометрия навигации и галереи проверена расчётно на десяти разрешениях. Для оценки отображения отдельных форм и ввода нужна проверка на Windows.

## 🇬🇧 Ero Settings 3.0

- **Eight categories.** Visual design, Game, HUD, Performance, Communication, Sound, Profiles and System. Horizontal tabs open pages directly. Use Advanced for less common options.
- **Search with Ctrl+K.** The search field stays in the header. Results include category and tab names in the current language. English and Russian queries are supported.
- **Themes and controls.** Compact previews show panel colours and accents. Favourites, custom themes and Ero Motion remain available.
- **HUD → Configure HUD** opens the live editor in game. Manual update checks are under System.

Windows x64 · OpenGL / Vulkan. Preserves Alpha.13 settings IDs. Navigation and gallery geometry were checked mathematically at ten resolutions. Individual forms and input still need native Windows testing.

# EroClient 11.6.0-alpha.13 — Ero HUD Live Editor

## 🇷🇺 Живой редактор HUD

В игре откройте **HUD Studio → Настроить HUD**. Перетаскивайте элементы на экране или выберите один из восьми элементов на панели. Привязка к краям и центру отключается. Если панель мешает, перенесите её на другую сторону.

- Настройте видимость, размер, прозрачность, цвет и стиль. Для Team и Performance прозрачность меняет фон панели.
- **Сброс** возвращает исходные значения выбранного элемента. **Сохранить** применяет все правки. **Esc** и **Отмена** отбрасывают их.
- До сохранения можно увидеть примеры вместо отсутствующих данных. Для отображения в игре нужны включённый HUD и соответствующие данные. Редактор перехватывает игровой ввод, матч продолжается.

Windows x64, OpenGL / Vulkan. Сохранены параметры Alpha.12, темы, Ero Motion и Seamless Update 2.0. Проверки логики редактора и поиска выполнялись отдельно. Проверка на Windows и замеры FPS ещё нужны.

## 🇬🇧 Ero HUD Live Editor

While connected, open **HUD Studio → Configure HUD**. Drag an element on the game screen or pick one of eight items in the panel. Toggle snapping to edges and centre, or move the panel to the opposite side.

- Adjust visibility, size, opacity, colour and style. Team and Performance opacity controls the panel background.
- **Reset** restores defaults for the selection. **Save** applies all edits. **Esc** and **Cancel** discard them.
- The editor can show samples for missing data. Actual display requires an enabled HUD and relevant data. Gameplay input is captured while the match continues.

Windows x64, OpenGL / Vulkan. Keeps Alpha.12 settings, themes, Ero Motion and Seamless Update 2.0. Editor logic and search were checked separately. Native Windows testing and FPS measurements are still pending.

# EroClient 11.6.0-alpha.12 — HUD & Quality of Life

## 🇷🇺 HUD и удобство игры

- **HUD Studio → Виджеты HUD.** Настройте FPS, предсказание, пинг, координаты, таймер и прогноз финиша. Выберите элемент, перетащите его в предпросмотре, измените размер, цвет, прозрачность и стиль. Для таймера без фона выберите минимальный стиль. Прогноз доступен в течение шести секунд после контрольной точки при наличии личного рекорда и данных сервера.
- **HUD Studio → Элементы HUD.** Логотип главного меню, музыка и местное время на табло переключаются отдельно.
- **Ero Search.** Откройте поиск над вкладками настроек. Поиск по русским и английским названиям и ключевым словам показывает путь и запоминает четыре последних запроса в текущем сеансе.
- **HUD Studio → Уведомления Ero.** Включите баннер упоминаний, знак над своим Tee или уведомления Windows при свёрнутой игре. Тайм-аут определяется по сигналу локального транспорта. Для оповещений Windows включите также системные уведомления.

## 🇬🇧 HUD & Quality of Life

- **HUD Studio** adds six draggable widgets, selectable colors, styles, size, opacity and reset. The optional finish estimate uses a personal best and a checkpoint delta for up to six seconds. Menu logo, music and scoreboard clock have separate switches.
- **Ero Search** finds indexed settings and sections in English and Russian, highlights destinations and remembers four recent searches for the session.
- **Ero Notifications** adds an optional mention banner, local Tee marker and minimized Windows alerts. Timeout alerts require a confirmed local connection timeout.

### Windows x64 · Pre-release
OpenGL / Vulkan · Seamless Update 2.0 · Video recording disabled. Windows UI, notification delivery and frame times await native testing. Back up settings before testing. Перед тестированием сохраните копию настроек.

# EroClient 11.6.0-alpha.11 — Motion & Seamless Update Refinement

## 🇷🇺 Что изменилось

**Ero Motion 2.1.** При смене раздела настроек, категории или вкладки браузера содержимое плавно проявляется. Панель сервера реагирует на смену адреса. Обновление списка не запускает анимацию каждой строки. Сохранены четыре режима и скорость 50–200%.

**Seamless Update 2.0.** Клиент проверяет статический манифест без GitHub REST API. Перед предложением обновления проверяется подпись RSA-3072, перед установкой — SHA-256 архива. Повторные запросы после ошибок выполняются с увеличивающимся интервалом. Доступ к GitHub Raw и Releases по-прежнему необходим.

## 🇬🇧 What's new

**Ero Motion 2.1.** Settings, categories, browser tabs and server details now fade on selection changes. List refreshes do not animate individual rows. All four modes and 50–200% speed remain available.

**Seamless Update 2.0.** The updater checks a static manifest without GitHub REST API calls, verifies the signed digest before offering a release and checks the downloaded ZIP before installation. Persistent caching, conditional requests and adaptive retries reduce repeated traffic. GitHub Raw and Releases must remain reachable.

### Windows x64 · Preview

OpenGL / Vulkan. Video recording disabled. Native Windows rendering, controls, restart persistence and FPS measurements pending. Перед тестированием сохраните копию настроек. Back up settings before testing.

# EroClient · 11.6.0-alpha.10 — Ero Motion 2.0

Appearance → Interface now offers Off, Minimal, Standard and Expressive with 50–200% speed. Existing Off, Balanced and Enhanced IDs map to Off, Standard and Expressive. Shared easing drives menu actions, tab highlights, category indicators, dialog surfaces, dropdowns and notifications. Input and dismissal stay immediate. Native Windows rendering, persistence and frame times await validation.

Оформление → Интерфейс. Четыре режима движения и скорость 50–200%. Старые настройки сохраняются. Всплывающие окна закрываются сразу. Проверка на Windows и замеры времени кадра ещё не проведены.

# EroClient · 11.6.0-alpha.9 — Connectivity and Theme Refinement

Shared theme surfaces, native wave cards and live palette preview. Update metadata cache, conditional checks and optional signed fallback. Full-server waiting is gated pending approval. Presence client and pilot service are disabled pending deployment. No official KoG endorsement.

# EroClient · 11.6.0-alpha.8 — Visual Identity

Seasonal themes and palette preview, shared color transitions, offline menu petal trail and loading logo motion. Compact vote panel and solid navigation icons. Existing user palette IDs and animation preferences are retained.

# EroClient · 11.6.0-alpha.7 — Ero UI Evolution

Fixed-size button feedback and toggle transitions, compact notices with duplicate suppression, updated spectator and vote panels, kill feed, dialogs and outline navigation. Uses existing animation preferences.

# EroClient · 11.6.0-alpha.6 — Settings navigation

Based on feedback from ASPO, Ero settings expand one category at a time in place. Click its heading again to collapse. Category selection and independent scroll positions are remembered.

# EroClient · 11.6.0-alpha.5 — Update Reliability

Manual update checks, bounded retries for transient errors, GitHub rate-limit handling, RU/EN diagnostics and a local updater log. Installer and pinned key unchanged. Native Windows verification pending.

# EroClient · 11.6.0-alpha.4

Ero Credits recognizes ASPO, founding tester #001. Settings folders now show section icons.

# EroClient · 11.6.0-alpha.3

Ero settings now use folder pages with Back navigation and separate scroll positions. Gameplay groups input and AntiPing controls. Existing configuration keys and bindings are retained.

# EroClient · 11.6.0-alpha.2

Seamless Update validation from alpha.1. Version and documentation only.

Проверка обновления с alpha.1. Изменены только версия и документация.

# EroClient · 11.6.0-alpha.1

- Ero Flow menus, server browser and scoreboard.
- Performance+ diagnostics, Session+ run review and recovery, interactive chat and Audio Studio.
- Signed alpha, beta and final updates from EroClient-Public.

## Изменения

- Меню, браузер серверов и таблица игроков в стиле Ero Flow.
- Диагностика Performance+, разбор попыток и восстановление Session+, интерактивный чат и Audio Studio.
- Проверка подписи обновлений alpha, beta и финальных версий из EroClient-Public.

[Release notes / Ограничения](docs/RELEASE-11.6.md) · [Credits / Авторы](THIRD_PARTY_NOTICES.md)
