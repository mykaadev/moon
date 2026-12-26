# Saving a game

<!-- route {"id": "savegame", "family": "game"} -->

*From a struct to a file, and back in a later version.*

You save a plain struct. The engine knows its properties by name, so it can write them as text, and a later version of the game can still read them.

## [main() of the game](02-Startup.md#main-of-the-game)

<!-- stop {"id": "main-game"} -->

## [RunGameProgram](02-Startup.md#rungameprogram)

<!-- stop {"id": "run-game"} -->

## [The description of a run](02-Startup.md#the-description-of-a-run)

<!-- stop {"id": "desc"} -->

## [StartProject](02-Startup.md#startproject)

<!-- stop {"id": "project"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [UpdateFrame](07-TheEditor.md#updateframe)

<!-- stop {"id": "update"} -->

## Into a slot

<!-- stop {"id": "savegame-save", "file": "Engine/Source/Engine/Application/Private/Application/SaveGame/Objects/MSaveGames.cpp", "from": "TResult<void> MSaveGames::SaveStruct(", "to": null, "mark": ["CheckSlotName", "Header.Type", "LPropertyTextLibrary::Write(", "MemorySlots.Add"], "checked": "50c07b58e5b9"} -->

Save takes a name and any struct with properties. The file starts with a small header that holds the name of the type, and then come the values. The function that writes them is the one that writes scenes. It walks a table of properties that the build made, so your struct needs no code of its own. The name of the slot becomes the name of the file, so only letters, digits, `-` and `_` are allowed.

A run that a script drives or that ends by itself, such as a test, has no folder for saves. Its slots live in memory, so it never touches the saves of a player.

[`Engine/Source/Engine/Application/Private/Application/SaveGame/Objects/MSaveGames.cpp`](../../Source/Engine/Application/Private/Application/SaveGame/Objects/MSaveGames.cpp)

## [Properties as text](14-Saving.md#properties-as-text)

<!-- stop {"id": "write-props"} -->

## Never half a file

<!-- stop {"id": "savegame-file", "file": "Engine/Source/Engine/Core/Private/Core/FileSystem/Libraries/LFileSystemLibrary.cpp", "from": "TResult<void> LFileSystemLibrary::WriteTextFile(", "to": null, "mark": ["Temporary =", "rename(Temporary, Target"], "checked": "751a1d9c6c3e"} -->

The program can stop at any moment, also in the middle of a write. So the text goes into a new file with a name of its own, in the same folder. Only when all of it is written does this file take the place of the old one, in one operation. If a write fails, the old save is still whole.

Save returns when the write is done, so save at a quiet moment and not in each frame.

[`Engine/Source/Engine/Core/Private/Core/FileSystem/Libraries/LFileSystemLibrary.cpp`](../../Source/Engine/Core/Private/Core/FileSystem/Libraries/LFileSystemLibrary.cpp)

## Out of a slot

<!-- stop {"id": "savegame-load", "file": "Engine/Source/Engine/Application/Private/Application/SaveGame/Objects/MSaveGames.cpp", "from": "TResult<bool> MSaveGames::LoadStruct(", "to": null, "mark": ["return false;", "Header.Type != Struct.Name", "ReadTable(\"Values\""], "checked": "eb04d41dac63"} -->

An empty slot is not an error: Load returns false, and your struct keeps its defaults. This is what a new player gets. A file that is damaged, or that holds a different type, is an error with the name of the slot.

If a value in the file does not fit its property, the load stops there, and the struct can hold some of the values. Load into a new struct, and use it only after the result is good.

[`Engine/Source/Engine/Application/Private/Application/SaveGame/Objects/MSaveGames.cpp`](../../Source/Engine/Application/Private/Application/SaveGame/Objects/MSaveGames.cpp)

## Reading by name

<!-- stop {"id": "savegame-read", "file": "Engine/Source/Engine/Core/Private/Core/Reflection/Libraries/LPropertyTextLibrary.cpp", "from": "static TResult<void> ReadProperties(", "to": 24, "mark": ["Table[Property.Name]", "Property.Redirect", "continue;"], "checked": "55f29ea726c7"} -->

The reader asks the file for each property that the struct has now. If the file does not have it, the property keeps its value. A key in the file that no property asks for is ignored. So you can add and remove properties, and old saves still load.

A value that was equal to its default is not in the file either. If a later version of the game has a different default, an old save thus gets the new one.

[`Engine/Source/Engine/Core/Private/Core/Reflection/Libraries/LPropertyTextLibrary.cpp`](../../Source/Engine/Core/Private/Core/Reflection/Libraries/LPropertyTextLibrary.cpp)

## A property with a new name

<!-- stop {"id": "savegame-rename", "file": "Engine/Source/Engine/Core/Tests/PropertyTextTests.cpp", "from": "TEST_CASE(\"Property text reads tables, old names", "to": 18, "mark": ["Count = 7", "Value.Amount == 7", "Value.Label == \"Kept\""], "checked": "30c67424f934"} -->

This test reads a text from before a rename. The property was called Count and is now Amount, and has the mark Redirect("Count"). The reader looks for the old name when the new one is not there, and the value arrives.

The struct that you save has no such mark for its own name. If you rename it, its old saves no longer load.

[`Engine/Source/Engine/Core/Tests/PropertyTextTests.cpp`](../../Source/Engine/Core/Tests/PropertyTextTests.cpp)

## A save of your own

<!-- stop {"id": "savegame-own", "file": "Engine/Source/Engine/Application/Tests/SaveGameTestTypes.h", "from": "struct MSTRUCT() FTestSavedItem final", "to": "TArray<FTestSavedItem> Items;", "mark": ["MPROPERTY()", "TArray<FTestSavedItem>"], "checked": "748c3f2a5e73"} -->

Write a struct in a header, and put MPROPERTY before each variable that you want to keep. Give each a default, which is what a new game starts with. A property can be a number, a text, a different struct, or a list of these. You do not register the struct.

The engine does not save entities. Copy what you need from them, such as a location, and put it back after you load. [Save Games](../Technical/SaveGames.md#save-the-state-of-the-level) tells more about this.

[`Engine/Source/Engine/Application/Tests/SaveGameTestTypes.h`](../../Source/Engine/Application/Tests/SaveGameTestTypes.h)

## Save and load it

<!-- stop {"id": "savegame-own-use", "file": "Engine/Source/Engine/Application/Tests/SaveGameTests.cpp", "from": "static void CheckRoundTrip(", "to": 23, "mark": ["Saves.Save(", "Saves.Load(", "Loaded.IsOk()"], "checked": "7bbce2e251db"} -->

Fill the struct, and give it to Save with the name of a slot. Load gives it back. A behavior gets the saves with `GetWorld().FindSubsystem<MSaveGames>()`, and the game with `Application.GetSaveGames()`. Look at both results: a disk can be full, and a player can edit the file.

[Save Games](../Technical/SaveGames.md#save-and-load) shows each step, and a subsystem that shares one save between many behaviors.

[`Engine/Source/Engine/Application/Tests/SaveGameTests.cpp`](../../Source/Engine/Application/Tests/SaveGameTests.cpp)
