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

# EroClient Changelog

## 11.6.0-alpha.1 · Public release preparation

- Ero Flow menus, compact browser and scoreboard, settings memory, session review and recovery, interactive chat and Gores 2.2.
- Audio Studio includes edited, credited Freesound material. Earlier synthesis instructions below describe the original prototype. Sakura Lo-Fi is local and optional.
- Seamless Update uses a hidden native helper. Only stable upgrades signed by the pinned owner key qualify. GitHub prereleases are manual-only.
- Windows distribution uses the Steam stub. Removed Google Sans 1.023 and replaced FreeSans Bold with the GNU 20120503 release and matching source.
- Publication pending owner signing, third-party clearance and Windows testing. See [release notes](docs/RELEASE-11.6.md) and [notices](THIRD_PARTY_NOTICES.md).

Project-specific history reconstructed from Git commits and the user-confirmed 11.1 baseline. Historical feature milestones are not invented semantic-version tags. Upstream history remains in Git and docs/changelog.

## Ero Audio Studio (11.6.0-alpha.1)

- Audio+ now offers Sakura, Flow, Competitive, Midnight and Crystal. Classic remains the default. Use the event name for import, the adjacent pack for mixing, and Listen for successive variations. Eight named slots reference local files.
- Place mono Ogg Opus files in the save directory's ero-audio folder. Use a simple ASCII basename and .opus extension, at most 64 KiB and 10–1000 ms. Missing or invalid samples fall back to Classic. Changes are prepared on a worker and published after loading.
- 37 existing game sets × 3 variants × 5 packs. No extra hook launch or teleport triggers. Tele-gun shares weapon spawn. Chat, music and map audio keep their own paths.
- Reproduce with python3 scripts/ero_audio.py (NumPy, SciPy, FFmpeg with libopus). Use --check for decode, level, duration and boundary checks. All 555 passed locally. Native playback, listening comfort and KoG validation pending.

## Session review (11.6.0-alpha.1)

- Session+ offers run comparisons, optional finish summaries, manual Quick Return and map vote details. Race times require local server finish messages. Freeze duration is snapshot-based.
- Async checkpoints every 15 seconds when enabled. Recovery moves the last online session out of history once. An unfinished run remains interrupted. Legacy history is readable. Recent activity since the last successful write may be lost.
- Map matching uses names, retained visits and the latest 64 attempts. Difficulty requires explicit vote stars. No new queries, automatic voting, movement or position restoration. Local Fair Play review only, no independent KoG approval or native Windows playtest.

## Settings memory (11.6.0-alpha.1)

Performance+ and theme settings share expandable pages. Pins and confirmed resets operate directly on supported settings. The normal configuration save remembers navigation, open groups and scroll positions. The Russian diagnostics message now matches the 30 s window.

## Performance+ refinement (11.6.0-alpha.1)

Performance+ now uses compact controls, expandable technical details and contextual tips. Network history plots peak packet age and distinguishes stale RTT from missing data.

## Visual Evolution — Performance+ (11.6.0-alpha.1)

Performance+ now groups HUD monitoring, diagnostics, optimization, input and networking in five responsive tabs. Find Performance+ sounds in Audio+ and Ero Gores in Input. The component profiler and HUD spike threshold expand on demand.

## 11.6.0-alpha.1 — Chat Translation

Ero Chat+ adds optional LibreTranslate with explicit session consent. Ctrl+T translates a public message. Optional automatic incoming translation shows the original and the detected language when available. Outgoing drafts require preview and Ctrl+Enter. Errors leave the original unsent. Removed the unofficial Google endpoint. Updated RU/EN hints and Guide.

## 11.5.0 — Input & Network Evolution

Network Monitor 2.0 adds passive RTT with sample age, ping variation, packet age history and active prediction margin to Performance+. Latency Benchmark stores a 30-second result per AntiPing profile. Europe, Russia, Asia and Custom slots require confirmation before applying. Added Diagnostics+ and Smart Advisor context, RU/EN help and Guide. Renamed two shadowing locals. Internal build only.

## 11.5.0-alpha.5 — AntiPing Refinement

AntiPing profiles now include Classic (default), Responsive and Adaptive. Smart Smoothing bounds remote position errors and damps unfinished corrections. Hook endpoints use the same rendered player position as weapons in both new profiles. Jitter Control 2.0 and Auto Margin 2.1 ignore isolated spikes for margin increases. Updated RU/EN hints and Guide.

## 11.5.0-alpha.4 — AntiPing Evolution

Smooth Input returns to 5 ms. Performance+ → AntiPing adds optional remote-player correction smoothing, jitter control, recovery and an independent Auto Margin 2.0 switch. Manual mode is the default and restores the saved baseline. Classic is the default. Guarded legacy smoothing denominators. RU/EN help and Guide updated.

## 11.5.0-alpha.3 — Input Finalization

Fast stays at 20 ms. Smooth now uses 15 ms. Adaptive limits changes and considers packet age and recent jitter when available. Input+ includes an offline direct-bind tester and UI dispatch timing. Fixed manual aim preview scaling and stale hook aim. Updated RU/EN help and Guide.

## 11.5.0-alpha.2 — Input Refinement

Input+ profiles now select prediction offsets independently of held-key debounce (off by default). Fresh presses after release pass immediately. Fractional prediction, smoothing and freeze rendering share exact tick-pair checks. Snap Tap, Subtick and Custom settings persist independently.

## 11.5.0-alpha.1 — Input Evolution

Performance+ → Input+ adds Classic (default), Fast, Smooth, Adaptive and Custom debounce profiles for manual controls, shared Fast Input offset and Others Prediction settings, optional Subtick Aiming 2.0 and Snap Tap (off by default). Main and dummy histories are independent. Added optional RU/EN Smart Tooltips and updated Guide. No physics or protocol changes.

## 11.4.0-beta.2 — Ero Gores Mode

Optional Ero Gores Mode under Performance+ → HUD switches between hammer and gun on the first wheel step. Repeated steps need a 90 ms pause. Direct and custom binds remain unchanged.

## 11.4.0-beta.1 — Creative Evolution

Ero Collections adds names, backups and the Profiles+ visual group to the three existing Market preset slots. Preview a portable .eropack before confirming import, then apply separately. Market and Studio expose cancellation for active installs. Download removal checks use and checksum before deleting a confirmed file. Updated RU/EN and Guide.

## 11.4.0-alpha.1 — Market & Library

Market and Studio share installed TeeData assets and compatible local PNG files. Library adds offline name/author search, source and category filters, sorting, favourites and refresh. Downloads adds a progress bar, history actions, cache usage, cleanup and a configurable limit. Existing resource paths and settings are retained. Updated Ero Guide and RU/EN labels.

## 11.3.0-beta.2 — Diagnostics & Usability

BlackBox reviews 30 seconds and retains up to 120 seconds in RAM. Gameplay events take priority over window and loading transitions. Performance+ shows current FPS, frame time, available ping, event evidence, confidence and suggestions in English and Russian. A receive pause does not establish packet loss. No active probes or automatic changes.

## 11.3.0-beta.1 — Internal testing

Diagnostics+ separates observations, possible causes and next steps. Compact event history and confidence labels, RU/EN guidance and conditional graphics advice. No automatic changes.

## Unreleased — 11.2
- После test.2 сессия делится на части по 100 000 посещений. Последняя часть продолжает сохраняться. Формат v1 сохранён.
- Проверки поиска и лимита сессий можно выполнить локально. Полная матрица CI запускается отдельно.
- test.2 перенёс друзей в браузер и добавил поиск по открытым составам, семь звуков интерфейса, восстановление истории и исправления 3:4 и колеса эмоций.

- Foundation integration: KoG visual settings, profiles, audio controls, HUD Studio, diagnostics and Guide (f44eea5b).
- Friends 2.0 source integration with DDNet contacts, server matches and local meetings (00494e36). Release placement pending.
- ETDS 1.0 repository guidance (18df4817).
- Private GitHub migration preserving project history and README attribution (d68c94a1).
- Project management documentation proposed.
- Runtime verification and release gates pending. Not a stable release.

## 11.1 — User-confirmed playable baseline
- Performance+ opt-in HUD and rolling frame statistics (c25246b1).
- Team+ roster HUD, bounded notices and explicit template bindings (2fe7551d).
- Session+ local session history and confirmed finishes (b685cc6b).
- Connect+ browser integration and bounded reconnect retries (0d3fef81).

## Earlier milestones (newest first)
- Backgrounds 2.1: original scenes, gallery, favorites and fullscreen preview (12438811).
- Settings 3.1 / Backgrounds 2.0: PNG imports and procedural scenes (a937d1c8).
- Themes 2.0: palette library, transitions and custom themes (579c1225).
- Settings 3.0 checkpoint (4b3ea65a).
- Chat+: adaptive anchored layout and compact settings (fe4367ec, b6fa85c9).
- EroClient 11 home menu redesign (009be355).
- Browser modernization (6b9f0030).
- Studio 2.3 environment lab (455ee33b).
- Studio embedded asset library and preview stage (2995fbdb).
- Studio combined skin/weapon fitting (8a760ac8).
- Initial isolated Studio preview (825d4d2c).
- Market preview and texture controls upgrade (dbee2a77).
- Market validated installation and offline library (952759fe).
- Initial TeeData library, previews, installation and presets (e990af30).
- Initial EroClient interface checkpoint (d506a8ff).

Historical dates, archive checksums and test outcomes are not inferred from commit titles. Future entries should include verified version, commit, test status, limitations and artifact identity.

### 11.6.0-alpha.1 · Visual Evolution Phase 1

Ero Flow home screen, themed actions, recent server and full-screen backgrounds. Studio and Tutorial shortcuts are in offline Layout settings. Editor and local server remain available via Play.

### Visual Evolution · Phase 1 refinement

Play, Demos and Settings on home. Ero Flow is the default. Four static reconstructions, solid color, existing PNG slots and optional petals.

### Visual Evolution · Phase 2

Theme-aware server navigation, compact recent server, search and exclusion above sortable rows. The collapsible sidebar keeps communities, filters, info and Ero Friends. One footer holds status, address, refresh and connect. In-game browser has an explicit return button.

### Visual Evolution · Browser refinement

Neutral table and underlined tabs. Search, community selection and refresh stay above the list. The overflow menu holds exclusions, history, reset and Connect+. Advanced filters expand under the four common controls.

### Visual Evolution · Phase 3

EroClient settings only. Neutral panels, Ero Flow sidebar and responsive theme previews. Four built-in background thumbnails, favorites and imported images with explicit full-screen preview. Shared controls for display and interface settings.

### Server browser · compact panels

Address on the left, totals in the center, refresh and connect on the right. Compact player details and friend controls. Right-click a player in Friends for actions. Global lookup still uses published rosters.
