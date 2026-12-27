# Packed Files

A game that you share has its content in **packed files**: one file that holds many, compressed and, if you like, encrypted. A **chunk** is a part of the game with a packed file of its own, such as a level that players get later. To set it up in the editor, see [Packing a Game](../Toolkit/PackingAGame.md).

## What a shared game has

`--share` puts this into the folder of the game:

| Path | What it is |
|---|---|
| `Packs/Base.pack` | Everything that is in no chunk |
| `Packs/<chunk>.pack` | One for each chunk |
| `<game>.exe` | The program, with the key when something is encrypted |
| `<project>.project` | The name of the game and the scene that it starts in |

A game mounts every packed file that is there. So you add a chunk to a game when you copy its file into `Packs`. The game finds it at its next start.

## Ask for a chunk in code

```cpp
#include "World/Chunks/Libraries/LChunksLibrary.h"

if (LChunksLibrary::Has("Forest"))
{
    // Open a scene of the forest
}
```

In the editor nothing is packed, so `Has` is always true there.

Your code reads files as before. `LFileSystemLibrary` looks into the packed files first, so every asset, setting and text comes from there.

## What goes into a chunk

A `Chunk` asset names assets and folders. The rest follows from what uses what:

1. What the chunk names goes into it.
2. What only this chunk uses goes along with it.
3. What several chunks use, or the base game too, stays in `Base`.
4. What the project file or your C++ code names, by its id or by its name, stays in `Base` as well.

`Base` is always there, so no chunk ever misses something of another one. The build warns you when something in one part uses an asset that a chunk names, as the game can be there without the chunk.

## Encryption

Packed files are encrypted with AES-256-GCM. It hides the content and the names of the files, and it finds every byte that was changed.

The key is in `Saved/PackKey.txt` of your project. The engine makes it when you first need it. `Saved` is not in source control, so the key does not get there by accident.

- **Keep a copy of the key.** A chunk that you make next year must have the same key as the game that your players have.
- **The key is inside the program.** A game must open its own files. Encryption keeps curious people out. It does not stop someone who takes the program apart. Every game has this limit, whatever its engine.

Files that are not encrypted have a hash for each block, so the game finds damaged ones too.

## The command

Zip Project runs this command by itself:

```
MyGameCLI "game.pack <folder of the shared game>"
```

It prints the size of each chunk, before and after.

## How it works

1. **Blocks.** The files are cut into blocks of 64 KB. Small files, such as the entities of a scene, share a block. So a scene loads with few reads.
2. **Compression.** Each block is compressed on its own, in the block format of LZ4. A block that hardly gets smaller stays as it is.
3. **Table.** The end of the file has a table with the path, the size and the block of each file. In an encrypted file, the table is encrypted too.
4. **Reading.** The operating system maps the file into memory. A read takes only the blocks of that file, on the thread that asks. The last blocks stay in memory, for the small files beside the one that was read.

## Limits

- One file can have at most 2 GB.
- A game finds new chunks only when it starts.
- Encryption uses the ciphers of Windows, so encrypted games run on Windows only.

## Source

| Type | Responsibility |
|---|---|
| `MPackedFile` | Reads from a packed file |
| `LPackWriterLibrary` | Makes one |
| `LPackedFilesLibrary` | The packed files that are mounted |
| `LCompressionLibrary`, `MCipher` | Compress and encrypt a block |
| `LChunksLibrary` | Mounts the packed files of a game, and tells which chunks are there |
| `LChunkPlanLibrary` | Says which asset goes into which chunk |
| `LGamePacksLibrary` | The command `game.pack` |

The code is in `Engine/Source/Engine/Core`, `Engine/Source/Engine/World` and `Engine/Source/Editor/Authoring`.
