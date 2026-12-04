# Save Games

A save game keeps a player's progress between runs: a best score, unlocked levels, options chosen in the game's own menus. The engine keeps saves in named **slots**. Each slot holds one reflected struct, so whatever is marked `MPROPERTY` in it is saved and loaded with no extra code.

```
Application.GetSaveGames()
├─ Records.sav     FMoonMinerSave   BestScore = 4200
└─ Progress.sav    FMyProgress      Level = 3 · bTutorialDone = true
```

## An example: Moon Miner's best score

The struct is plain data:

```cpp
// What Moon Miner keeps between runs of the game
struct MSTRUCT() FMoonMinerSave final
{
    /** The best score ever banked */
    MPROPERTY()
    int32 BestScore = 0;
};
```

A session subsystem reads the slot when the game starts and writes it when a run beats the best:

```cpp
MMoonMinerRecords::MMoonMinerRecords(MSaveGames& InSaves)
    : Saves(InSaves)
{
    if (const TResult<bool> Loaded = Saves.Load("Records", Save); Loaded.IsError())
    {
        FLog::Warning(LogMoonMiner, "The records start empty: {}", Loaded.GetError().Message);
    }
}

void MMoonMinerRecords::AddScore(int32 Score)
{
    if (Score <= Save.BestScore)
    {
        return;
    }
    Save.BestScore = Score;
    if (const TResult<void> Saved = Saves.Save("Records", Save); Saved.IsError())
    {
        FLog::Warning(LogMoonMiner, "The best score is not saved: {}", Saved.GetError().Message);
    }
}
```

It lives in the session rather than in a world, so in the editor the best score lasts from one Play to the next.

## The calls

| Call | Does |
| --- | --- |
| `Save(Slot, Struct)` | writes the struct to the slot, replacing what it held |
| `Load(Slot, Struct)` | reads the slot into the struct; `false`, with the struct untouched, when the slot is empty |
| `Exists(Slot)` | true when the slot holds a save |
| `Delete(Slot)` | empties the slot |
| `GetDirectory()` | the folder of the slots; empty when they live in memory |

A slot name uses letters, digits, `-` and `_`. Every call returns a `TResult`, so a full disk or a broken file is a message in the log, never a crash.

## Where saves live

Each slot is one file, `<user data>/<Project>/SaveGames/<Slot>.sav`:

| Platform | Folder |
| --- | --- |
| Linux | `~/.local/share/MoonMiner/SaveGames/` |
| Windows | `%APPDATA%\MoonMiner\SaveGames\` |

The game and its editor share the folder. A file is TOML, with a header that names the struct, then the values that differ from the struct's defaults:

```toml
[SaveGame]
Type = "FMoonMinerSave"
Format = 1

[Values]
BestScore = 4200
```

- A save is written to a temporary file first, then moved over the old one, so a crash never leaves half a save.
- Loading checks the header's `Type`: a slot that holds another struct fails with a message instead of filling the wrong fields.
- A field added to the struct later keeps the value it had when an old save loads; a value whose field is gone is ignored. `Redirect("OldName")` on a renamed field still reads the old name.

**Automated runs** (`-ExitAfterFrames`, `-Benchmark`, the tests) keep the slots in memory instead, so every run starts from the same state and never touches the player's saves.

## What to put in a save

Save what the player earned or chose: scores, progress, unlocks. Leave out what the game can work out again, and what belongs to the developer, such as cheats and debug options: those are [settings](SettingsAndConsole.md).

A save struct may hold any [property kind](Reflection.md#what-a-property-may-hold), nested structs included. `Transient` fields are never saved. A component's field marked `SaveGame` is written to save games only, never to scenes.

## Next

[Reflection](Reflection.md) lists what a save struct may hold. [Guide 6](../Guides/06-YourFirstBehavior.md) adds a subsystem like the records above.
