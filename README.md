<p align="center"><img src="data/ero_flow.png" width="90" alt="Ero Flow"></p>
<h1 align="center">EroClient</h1>
<p align="center">Windows x64 · OpenGL / Vulkan · 11.6.0-alpha.21</p>
<p align="center"><a href="README.ru.md">Русский</a> · <a href="CHANGELOG.md">Changes</a> · <a href="SECURITY.md">Security</a> · <a href="THIRD_PARTY_NOTICES.md">Credits</a></p>

EroClient is an independent, modified [TClient](https://github.com/TaterClient/TClient) and [DDNet](https://github.com/ddnet/ddnet) client for players who spend time on [King of Gores](https://kog.tw/). It builds on [Teeworlds](https://github.com/teeworlds/teeworlds). It has no official KoG endorsement. Check the server rules before enabling optional input modes.

## In the client

- **Performance+** shows frame times and available network samples. After a hitch, open Diagnostics+ to review recent events. Prediction offset does not measure input latency.
- **Session+** compares runs and freeze time when the server supplies the required events. Quick Return offers a reconnect without promising position recovery.
- **Ero Chat+** supports a cursor binding for message actions. Optional translation sends eligible text to a configured external service with consent.
- **Audio+ and Visual+** provide sound packs, local menu music, themes and scoreboard options. Profiles+ can import compatible settings from another installation.

## Try the alpha

Use a 64-bit Windows 10 or 11 PC and a graphics driver supporting OpenGL or Vulkan. Native coverage is incomplete. There are no verified minimum CPU, RAM or FPS figures.

1. Look for a signed Windows archive under [Releases](https://github.com/amx655/EroClient-Public/releases). If none is listed, no public build is available. A draft is for maintainers.
2. Follow the [verification instructions](SECURITY.md). Back up settings, binds and custom files. Extract the **entire** ZIP into a new writable folder, separate from other clients.
3. Launch `EroClient.exe`. Keep the previous installation. Separate application folders may still share user data.

The main menu checks GitHub for newer signed alpha, beta and final releases. The helper verifies the owner signature before offering an update and checks the downloaded ZIP against the signed SHA-256 before installation. No Steam integration is bundled.

## Build and support

Clone recursively or run `git submodule update --init --recursive`. See [build instructions](docs/BUILDING.md) and the [native updater build](scripts/ero_updater/README.md). The client target is `game-client`. The Windows distribution names the resulting DDNet.exe EroClient.exe.

Report reproducible problems in [Issues](https://github.com/amx655/EroClient-Public/issues) with the build ID, Windows version, renderer and steps. Remove player identifiers and credentials. Use the [private procedure](SECURITY.md) for security reports.

Thank you to Magnus Auvinen, Shereef Marzouk, Dennis Felsing, the Teeworlds, DDRace, DDNet and TClient contributors, translators and asset authors. See the [original terms](LICENSE) and [component notices](THIRD_PARTY_NOTICES.md).
### Ero Presence

BestClient — inspiration for Ero Presence. EroClient uses its own implementation and visual identity.

Only the concept inspired this feature. The code and artwork are original. Presence is inactive pending [service deployment](scripts/ero_presence/README.md).
