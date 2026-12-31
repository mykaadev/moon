# Save Games

A save game keeps the progress of a player after the game closes. You put the values in a struct and give the save a name. The engine writes a file for it.

## Save and load

### 1. Write a struct

```cpp
struct FProgress final
{
    MPROPERTY()
    int32 Level = 1;

    MPROPERTY()
    int32 BestScore = 0;

    MPROPERTY()
    TArray<FString> UnlockedShips;
};
```

Put the struct in a header. The engine saves each variable with `MPROPERTY`. [Properties](Reflection.md) lists the types that you can use. You do not register the struct.

### 2. Load it when the game starts

```cpp
#include "Application/SaveGame/Objects/MSaveGames.h"

FProgress Progress;
const TResult<bool> Loaded = Application.GetSaveGames().Load("Progress", Progress);
if (Loaded.IsError())
{
    LLogLibrary::Warning(LogGame, "The progress cannot load: {}", Loaded.GetError().Message);
}
```

`"Progress"` is the name of the slot. `Load` has three results:

| Result | Meaning |
| --- | --- |
| `true` | The struct holds the saved values |
| `false` | There is no save with this name. The struct did not change |
| An error | The save is damaged, or it is of a different type |

### 3. Save it when something changes

```cpp
Progress.BestScore = Score;
const TResult<void> Saved = Application.GetSaveGames().Save("Progress", Progress);
```

A save replaces the one before it. If the game stops in the middle of a save, the old save stays good.

To save when the player leaves the game, use `OnAway`. Refer to [When the game goes away](Architecture.md#when-the-game-goes-away).

## Common tasks

### Offer more than one slot

Use a different name for each slot. A name can contain letters, digits, `-` and `_`.

```cpp
const FString Slot = FString::Format("Slot{}", Index);
const bool bUsed = Application.GetSaveGames().Exists(Slot);
```

`Delete` removes a slot.

### Save from a behavior

A behavior finds the saves with `GetWorld().FindSubsystem<MSaveGames>()`. To load them one time and share the values between behaviors, put the save in a subsystem that lives as long as the program. The subsystem loads when it starts, and each behavior can find it:

```cpp
#include "World/Objects/MSession.h"
#include "World/Subsystems/SSubsystem.h"

class SRecordsSubsystem final : public SSubsystem
{
public: // Functions
    void Initialize(MSession& Session) override
    {
        Saves = &Session.GetSubsystem<MSaveGames>();
        (void)Saves->Load("Records", Save);
    }

    void AddScore(int32 Score)
    {
        if (Score > Save.BestScore)
        {
            Save.BestScore = Score;
            (void)Saves->Save("Records", Save);
        }
    }

private: // Variables
    MSaveGames* Saves = nullptr;
    FProgress Save;
};
```

Add it in `OnStart` of your game:

```cpp
MSession& Session = Application.GetSession();
if (Session.FindSubsystem<SRecordsSubsystem>() == nullptr)
{
    Session.AddSubsystem<SRecordsSubsystem>(ETickGroup::PostPhysics);
}
```

The test is necessary because the editor calls `OnStart` each time that you play. A behavior then calls `GetWorld().FindSubsystem<SRecordsSubsystem>()->AddScore(Score)`. [World](World.md) explains subsystems.

### Save the state of the level

The engine does not save entities for you. Copy the values that you need into your struct, such as the location of the player. After you load, put them back on the entities.

To keep a reference to an entity of the scene, save an `FEntityRef`. Its id is the same each time that the scene loads.

### Keep a value out of the save

Remove its `MPROPERTY`, or add `Transient`.

### Change the struct in a later version

| You | Old saves |
| --- | --- |
| Add a property | Load. The new property keeps its default |
| Remove a property | Load, without the old value |
| Rename a property | Load, if you add `Redirect("OldName")` |
| Change the type of a property | Can give an error |
| Rename the struct | Give an error |

## Reference

### Where the files are

Each slot is one file in `%APPDATA%\<Project>\SaveGames\`, such as `Progress.sav`.

The editor uses the same folder as the game. `<Project>` is the name of the `.project` file, so two games with the same project name share their saves. A released game keeps the options of the player in the same place, in `Settings.ini`. See [Settings and Console](SettingsAndConsole.md#which-value-wins).

A save is text, so you can read it:

```toml
[SaveGame]
Type = "FProgress"
Format = 1

[Values]
BestScore = 120
```

### Functions of MSaveGames

| Function | Result |
| --- | --- |
| `Save(Slot, Object)` | Writes the struct |
| `Load(Slot, Object)` | Reads the struct |
| `Exists(Slot)` | True if the slot holds a save |
| `Delete(Slot)` | Removes the save |
| `GetDirectory()` | The folder of the saves |

## Limits

- The file holds only the values that are different from the defaults. If you change a default in your code, an old save gets the new default.
- Load into a new struct. A value that is not in the file keeps what the struct holds before the load.
- If `Load` gives an error, the struct can hold some of the saved values. Do not use it.
- Automated runs, such as a benchmark or a run with `-ExitAfterFrames`, keep their saves in memory. They do not change the files of the player.
- A player can read and change the file.

## Source

`MSaveGames` is in `Engine/Source/Engine/Application`, in `SaveGame`.
