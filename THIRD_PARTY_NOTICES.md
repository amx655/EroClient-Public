# Distribution notices · EroClient 11.6.0-alpha.9

EroClient is an altered distribution. Keep [license.txt](license.txt) verbatim, including its copyright, zlib-style terms and font notices. [LICENSE](LICENSE) is an identical copy. Neither file changes the individual terms of dependencies or artwork. The TClient license blob matched the retained file at review time (Git blob 92e151aff6528bd8c642132f3055394209296782).

## Provenance

| Origin | Shipped work and changes |
| --- | --- |
| [Teeworlds](https://github.com/teeworlds/teeworlds), DDRace, [DDNet](https://github.com/ddnet/ddnet) | Engine, game, protocols, maps, rendering, audio, input, UI and tools. Magnus Auvinen, Shereef Marzouk, Dennis Felsing and contributors. Preserve source headers. |
| [TClient](https://github.com/TaterClient/TClient) | Upstream client fork, controls, settings, scripting, visuals and resources. Thanks to the TClient contributors, tela and Solly for the upstream branding credits. |
| EroClient modifications | Ero Flow menu surfaces, browser and scoreboard layouts, Input+ integration, AntiPing profile controls, chat and session extensions, audio selection and import extend upstream implementations. |
| Project-specific work | Ero Settings Memory, Diagnostics+ presentation, run review, Ero Audio Studio tooling, Sakura Lo-Fi and the Seamless Update helper. These additions do not transfer ownership of upstream components or samples. |

## Content

Inherited DDNet data generally follows [CC BY-SA 3.0](https://creativecommons.org/licenses/by-sa/3.0/) with exceptions in the original notice. Preserve attribution and share adaptations under the applicable terms. The menu presentation, backgrounds and audio sets differ from upstream. Retain [maps](data/maps/license.txt), [skins](data/skins/license.txt), [entities](data/assets/entities/license.txt), [translations](data/languages/license.txt), [TClient translations](data/tclient/languages/license.txt) and [icons](other/icons/license.txt) notices. The Apache 2.0 text is included for applicable material. No blanket relicensing of textures, logos or user imports is asserted.

- DDNet fonts include DejaVu Sans (Bitstream Vera and Arev terms), Font Awesome Free, Glow Sans, Noto Emoji and Source Han Sans. See license.txt for the individual notices and SIL OFL 1.1.
- The OFL fonts in data/tclient/fonts retain embedded notices. Cabin © 2018 The Cabin Project Authors, Inter © 2016 The Inter Project Authors, Montserrat © 2011 The Montserrat Project Authors, Nunito © 2014 The Nunito Project Authors, Rubik © 2015 The Rubik Project Authors. Minecraft Regular © Pwnage_Block 2011, [FontStruct 432966](https://fontstruct.com/fontstructions/show/432966), CC BY-SA 3.0.
- GNU FreeFont FreeSans Bold is redistributed unmodified from the [20120503 release](https://ftp.gnu.org/gnu/freefont/), GPL v3 or later with the embedded font exception. The matching [complete source archive](licenses/freefont-src-20120503.tar.gz), [authors](licenses/FreeFont-AUTHORS.txt) and [GPL](licenses/GPL-3) accompany the binary. The document exception alone would not cover distribution of the font file.
- The original sound bank is inherited. Edited samples in the five extra packs retain [Freesound credits and modification details](licenses/SOUND-CREDITS.txt), including jerry.berumen under CC BY 4.0 and CC0 contributors. The local menu track has a separate [CC0 notice](Sakura-LICENSE.txt). The project owner confirmed redistribution rights for the seven ero_ui_0 through ero_ui_6 cues, Ero Flow logo and four ero_bg backgrounds. This statement concerns distribution, not exclusive authorship or third-party marks.

## Windows x64 dependencies

The accompanying [licenses](licenses/) directory must travel with the ZIP. See [ddnet-libs at the gitlink](https://github.com/ddnet/ddnet-libs/tree/c0e6703fbcdbe03df2f26875427ec3951ce4ec21), Cargo.lock and bundled.sha256 for provenance. Component versions below are from the pinned headers or binary metadata when available.

| Components | Terms and included files |
| --- | --- |
| SDL2 2.32.10, zlib 1.2.11, libpng 1.6.43 | SDL2.txt, zlib.txt, libpng.txt |
| curl 8.8.0, SQLite 3.46.0 | curl.txt and [SQLite public domain dedication](https://sqlite.org/copyright.html) |
| FreeType 2.13.2 | FreeType.txt (FTL). Portions of this software are copyright © 2023 The FreeType Project (www.freetype.org). All rights reserved. |
| Ogg, Opus 1.3.1, opusfile, WavPack 5.9.0 | Xiph.Org and David Bryant notices in Ogg.txt, Opus-codec.txt, Opusfile.txt, Opus.txt and WavPack.txt |
| Vulkan runtime 1.3.216.0, GLEW | Vulkan.txt, Apache-2.0 and GLEW.txt |
| GCC runtimes, libssp, winpthreads | GPL-3, GCC-exception.txt where applicable, winpthreads.txt. See runtime provenance below. |
| Rust bridge and standard library | licenses/rust, Rust-library.html and Cargo.lock. Includes build-time crate notices. |
| Go helper | Go.txt. Standard library only. |
| ChaiScript, json-parser, TinyExpr, MD5 | ChaiScript.txt, json-parser.txt and retained source notices in src/engine/external. TinyExpr by Lewis Van Winkle with SollyBunny changes. MD5 by L. Peter Deutsch, Aladdin Enterprises. Older TClient drawing code used [SPT by SollyBunny](https://github.com/SollyBunny/stroked-polyline-tesselation). This revision replaces it with an independent variable-width strip and arc implementation under the project zlib-style terms. |

The Windows package uses the project Steam API stub. It does not include Valve's runtime. Google Sans 1.023 and the legacy documentation font Druk Wide Cyr have been excluded from this revision. Older branches and history still contain material outside this inventory.

## Windows x64 distribution scope

- GCC stack protection stays enabled. The release links libssp.a from Debian gcc-mingw-w64-x86-64-posix 14.2.0-19+27+b1, with GCC 14.2.0, GPLv3 plus GCC Runtime Library Exception 3.1. See licenses/GCC-exception.txt and licenses/GPL-3. The exception applies to eligible compilation, not a blanket relicensing. Do not ship the separate ddnet-libs libssp-0.dll introduced in 59d64dbb36ade02607ad20a7f3a45605ab1de80d or stale build-directory copies.
- Windows x64 libcurl.dll matches ddnet-libs revision 3425d7b59111fc4757c0dcb3e090572aa4ac8a15. The [build recipe](https://github.com/ddnet/ddnet-scripts/blob/69109aaa12225c577117892213e2d2b23b08a39f/ddnet-lib-update.sh) uses Windows Schannel. Non-system imports are zlib1.dll and libwinpthread-1.dll. Their notices are included. Import inspection alone does not establish a complete static dependency inventory.
- The DDNet banner and communityicons/none.png placeholder are inherited data covered by the upstream CC BY-SA 3.0 notice. No community-specific logo pack is bundled. The TClient banner slot reuses the DDNet banner. Neither trademark ownership nor endorsement is implied. The upstream website is excluded. Retain the creator credits above.
