# Packing a Game

When you [zip a game](../Guides/11-SharingAGame.md), moon puts its content into packed files. They are smaller, and nobody changes a picture or a scene by accident. You can also encrypt them, and give parts of the game a file of their own.

## Encrypt a game

1. Select **Edit > Settings > General**.
2. Turn on **Encrypt**.
3. Zip the game again.

![The settings Pack Files and Encrypt under General](Images/Packing-Settings.png)

Players can no longer look into the files of the game. It starts as before, as the program has the key.

> [!IMPORTANT]
> Keep a copy of `Saved/PackKey.txt` in the folder of your project. Parts that you add to the game later need the same key.

## Split a game into chunks

A **chunk** is a part of the game with a file of its own, such as a level that you sell later or voices in another language.

1. In the **Content Browser**, right-click the empty ground and select **New > Chunk**. Give it a short name, such as `Forest`.
2. Double-click it.
3. Under **Assets**, add the scenes of this part. Or add a folder under **Folders**.
4. Turn on **Encrypted** when only this part should be encrypted.

The table beside it has all your chunks. **New Chunk** makes the next one.

![The chunk Effects in its tab: it takes the folder Scenes/Effects](Images/Packing-Chunk.png)

What only this part uses goes along: its trees, its sounds, its music. What other parts of the game use too stays in the base game.

## See what goes where

Type `chunk.list` in the command bar. The **Output Log** shows each chunk and how many assets it has.

Add the name of a chunk, such as `chunk.list Effects`, to see each asset in it and why it is there:

![The answer of chunk.list Effects: five scenes that the chunk names, and an effect that one of them uses](Images/Packing-List.png)

## Send a chunk to players

After you zip the game, its folder is in `Binaries/Share` of your project. Each chunk is a file in its `Packs` folder:

| File | What it is |
| --- | --- |
| `Base.pack` | The game. It always has to be there |
| `Forest.pack` | The chunk `Forest` |

Leave `Forest.pack` out of the zip, and send it later. A player puts it into `Packs`, and the game has the forest at its next start.

Your game asks whether a part is there before it opens a scene of it. See [Packed Files](../Technical/PackedFiles.md#ask-for-a-chunk-in-code).

## When something is wrong

| You see | Do this |
| --- | --- |
| A chunk takes nothing that is in the game | Add a scene or a folder to it. A scene must also be ticked under **Scenes in the Zip** |
| Two chunks take the same asset | Remove it from one of them |
| An asset is in the base game, not in the chunk | Something else uses it too. `chunk.list Base` says what |
| A file is encrypted with another key | The game and the chunk were packed with different keys. Put the old `PackKey.txt` back, and zip again |

## More

[Packed Files](../Technical/PackedFiles.md) shows how code asks for chunks, and what is in a packed file.
