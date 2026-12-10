# Licenses

Moon is under the MIT license (`LICENSE` at the top of the repository). Everything that goes into it, whether code, a library, a font, an icon, a sound or a sprite, must have a license that lets anyone use Moon, and the games made with it, for free or for money, closed or open. This page has the rules, how the engine follows them, and what to check before something new comes in.

## Licenses that may come in

| License | Allowed | What it asks |
| --- | --- | --- |
| MIT, MIT-0, ISC, zlib, BSD 2-clause and 3-clause, Boost | yes | keep the copyright and license text with every copy (zlib and MIT-0 ask less, but Moon ships the text anyway) |
| Apache 2.0, with or without the LLVM exception | yes | keep the license text and the project's `NOTICE` file, if it has one, with every copy; mark files you changed |
| Public domain, Unlicense, CC0 | yes | nothing; Moon still records where the code came from |
| SIL Open Font License 1.1 (fonts) | yes | keep the license with the font; do not sell the font on its own; a changed font gets a new name |
| CC BY 4.0 (art and sound only) | yes, with care | credit the author where players can see it |
| GPL, LGPL, AGPL, MPL, EPL, SSPL, any copyleft | **no** | they would bind Moon or the games made with it to their terms |
| CC BY-NC, CC BY-ND, "non-commercial", "free for personal use" | **no** | games made with Moon may be sold |
| Source-available or proprietary: Unreal Engine (its EULA), Unity, paid Fab or Asset Store packages | **no** | their code may not be copied or ported, whatever the size |
| No license at all | **no** | code without a license belongs to its author: all rights reserved |

A library offered under several licenses is fine when one of them is allowed. Moon picks the allowed one and says so in the file's name, as with SDL's `hidapi` (GPL 3, BSD, or its original license; Moon takes BSD).

## What the engine ships

- **License texts.** `Engine/ThirdParty/Licenses/` holds the license text of every library that goes into a program: SDL3 and the parts it bundles (`hidapi`, the `libm` math functions, `yuv2rgb`, and the stb_image and miniz that its PNG loading and saving use), Dear ImGui, toml++, EnTT, stb (stb_truetype, stb_vorbis, stb_image and stb_image_write, under one license), Box2D, Box3D with the verstable hash table and the qsort inside it, and for Vulkan its headers (Apache 2.0 or MIT; Moon takes MIT), volk and Vulkan Memory Allocator, cgltf with the JSON parser jsmn inside it, MikkTSpace (zlib), bc7enc (MIT or public domain; Moon takes MIT) and meshoptimizer (MIT), which only the authoring tools link. The Slang shader compiler runs only while building, so no program contains it. The fonts and icons keep theirs next to them, in `Engine/Source/Engine/UI/Resources/Fonts/`. Libraries used only by tests, such as doctest, keep theirs in `Licenses/Tests/`, since no shipped program contains them.
- **`ThirdPartyNotices.txt`.** Every program and game the build makes (the Launcher, `<Project>`, `<Project>Editor`, `<Project>CLI`) gets this file next to it. The build writes it from the texts above ([Build System](BuildSystem.md#building)), so a new license file is shipped without further work. A package of a game must carry it too.
- **Content.** Each project's `Content/README.md` says where its files come from. Moon Miner's sprites and sounds are original, made for the game; its font is JetBrains Mono, with its license next to it.

## Before a library comes in

1. Read its license file, and the license of every folder it bundles (folders named `third_party`, `external`, `vendor`, `contrib`, or a `LICENSE` deeper in the tree). SDL bundles five such parts.
2. Check what it pulls in when it builds: a library can be MIT while its dependency is not. For example, fastgltf uses simdjson (Apache 2.0); GameNetworkingSockets needs protobuf (BSD 3-clause) and a crypto library; msdfgen's optional extension uses FreeType, so Moon uses only its core.
3. Copy each license text into `Engine/ThirdParty/Licenses/` as `<Library>-LICENSE.txt`, and a `NOTICE` file as `<Library>-NOTICE.txt`. [Build System](BuildSystem.md#third-party-libraries) shows where this fits.
4. Add the library to the table of libraries in [Build System](BuildSystem.md#third-party-libraries).

## Writing our own from a model

Moon often writes its own small version of a library rather than adding it: a library that is a single file or a few thousand lines serves as a model, and Moon writes a simpler version in its own style, as fast as the model. The rules for that:

- **Learn, do not copy.** Read how the model works, then close it and write Moon's version in Moon's style. No code is copied, and no file is translated line by line, even under a permissive license. If a part ends up close to the original, treat it as copied: keep the model's license text and credit it, or write that part again.
- **Only open models.** Read the code of permissively licensed projects only (the allowed rows above). From anything else (Unreal Engine, Unity, copyleft projects, paid plugins) take only what is public: documentation, talks, papers, and how the product behaves.
- **Algorithms are free; code is not.** An algorithm from a paper or a talk (easing equations, mesh clustering, a culling method) can be written by anyone. A particular implementation of it belongs to its author.

## Names

Product names such as Nanite, Lumen, Slate, UMG, Blueprints or DOTween are trademarks of their owners. Moon's design pages may name them to compare. Moon's own features take plain names of their own: "virtualized cluster geometry", "UI layer", "tween library".
