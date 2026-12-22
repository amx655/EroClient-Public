# EroClient 11.6.0-alpha.10 — Ero Motion 2.0

## 🇷🇺 Ero Motion 2.0

В **Настройки → EroClient → Оформление → Интерфейс** появились четыре режима движения и регулировка скорости от 50 до 200%.

- **Off** отключает переходы. **Minimal** сокращает их длительность.
- **Standard** включён по умолчанию при 100%. **Expressive** добавляет небольшое пружинящее движение и последовательное появление кнопок.
- Обновлены переходы главного меню, игровой панели, вкладок, категорий, уведомлений и реакция кнопок на наведение и нажатие.
- В диалогах и выпадающих списках плавно меняется фон. Закрытие остаётся мгновенным. Сохранённые Off, Balanced и Enhanced соответствуют Off, Standard и Expressive.

**Для тестирования на Windows x64.** Сохраните резервную копию настроек и распакуйте клиент в отдельную папку. Видеорекордер отключён. Проверки на Windows, включая ввод, разные разрешения и влияние на FPS, ещё не проводились.

## 🇬🇧 Ero Motion 2.0

Open **Settings → EroClient → Appearance → Interface** to select Off, Minimal, Standard or Expressive and adjust speed from 50% to 200%.

- Standard at 100% is the default. Expressive adds subtle overshoot and staggered menu buttons. Minimal shortens transitions. Off keeps changes instant.
- Updated menu actions, the in-game bar, tabs, category highlights, notifications and button feedback. Dialogs and dropdowns fade their surfaces and dismiss immediately.
- Saved Off, Balanced and Enhanced preferences map to Off, Standard and Expressive.

**Windows x64 test candidate.** Back up settings and extract into a separate folder. Video recording is disabled.

### Verification / Проверки

- **PASS** · Clean Windows x64 Release cross-build with OpenGL and Vulkan, Motion unit tests, settings memory, updater tests and ZIP integrity.
- **NOT RUN** · Native Windows rendering, input, restart persistence, theme and resolution coverage, frame-time measurements.

**Windows ZIP SHA-256**

`2ba0e202fafa40584d8aeb5e6f899678d622e60a049e38063fea6d5ccb7928de`

[Security / Безопасность](https://github.com/amx655/EroClient-Public/blob/release/11.6.0-alpha.10/SECURITY.md)
