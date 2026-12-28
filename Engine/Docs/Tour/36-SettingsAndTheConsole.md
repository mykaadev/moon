# Settings and the console

<!-- route {"id": "settings", "family": "start"} -->

*From a typed line to a changed value, and to a setting of your own.*

You type `r.VSync false`, and the picture changes in the next frames. A setting is a member of a plain struct, so code reads it as fast as any other variable. Everything else, such as its name, its checks and its files, is made from the description of that struct.

## [main() of the game](02-Startup.md#main-of-the-game)

<!-- stop {"id": "main-game"} -->

## [RunGameProgram](02-Startup.md#rungameprogram)

<!-- stop {"id": "run-game"} -->

## [MApplication::Create](02-Startup.md#mapplicationcreate)

<!-- stop {"id": "create"} -->

## The files come first

<!-- stop {"id": "settings-files", "file": "Engine/Source/Engine/Application/Private/Application/Libraries/LApplicationSettingsLibrary.cpp", "from": "void LApplicationSettingsLibrary::LoadFiles(", "to": null, "mark": ["Project.ini", "GetPlatformName()", "Desc.IsAutomated()", "LoadCommandLine"], "checked": "f040445a21fb"} -->

Before any module registers a setting, the application reads the files: the one of the project, the one for this system, and your own. The command line comes after them. Each source fills one layer with names and texts, and nothing checks yet whether such a setting exists. For this reason the order never matters: a setting has its right value from the moment it registers. In a released game, the file of the player takes the place of yours. A damaged one goes aside, so that the game starts and can save new options. Automated runs read neither file, so they act the same for all.

[`Engine/Source/Engine/Application/Private/Application/Libraries/LApplicationSettingsLibrary.cpp`](../../Source/Engine/Application/Private/Application/Libraries/LApplicationSettingsLibrary.cpp)

## [StartModules](02-Startup.md#startmodules)

<!-- stop {"id": "modules-start"} -->

## A struct becomes settings

<!-- stop {"id": "settings-struct", "file": "Engine/Source/Engine/Core/Private/Core/Settings/Registries/MSettingRegistry.cpp", "from": "for (const FPropertyInfo& Property : Struct.Properties)", "to": 19, "mark": ["Property.bSetting", "Property.Tooltip.IsEmpty()", "Property.GetAddress(Values)", "GetSettingName(Property)", "bReadAtStart"], "checked": "ee5e10f36932"} -->

A module registers a struct, and the engine goes through its [described members](../Technical/Reflection.md). Each member marked `Setting` becomes one setting: the prefix of the struct and the name of the member give its name, and the tooltip gives its description. A setting without a tooltip fails a check in every build but Shipping, so none stays without an explanation. The address of the member is kept too, because a change is written right into it.

[`Engine/Source/Engine/Core/Private/Core/Settings/Registries/MSettingRegistry.cpp`](../../Source/Engine/Core/Private/Core/Settings/Registries/MSettingRegistry.cpp)

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## From a line to a value

<!-- stop {"id": "settings-line", "file": "Engine/Source/Engine/Application/Private/Application/Console/Objects/MConsole.cpp", "from": "const TArray<FString> Words = Text.Split", "to": 28, "mark": ["Settings.FindSetting(Words[0])", "PrintSetting", "ESettingLayer::Console", "FindCommand"], "checked": "c78b218638f2"} -->

In the editor, the command bar looks for a command of the editor first, and gives every other line to the console. In a game, the console gets each line. It asks if the first word is a setting. The name alone prints the value, and a name with a value changes it. The change goes into the console layer, which is above all others and ends with the run, so a value that you only tried is gone at the next start. If the word is no setting, the console looks for a console command, and then for a command that a module registered.

[`Engine/Source/Engine/Application/Private/Application/Console/Objects/MConsole.cpp`](../../Source/Engine/Application/Private/Application/Console/Objects/MConsole.cpp)

## Checks before a change

<!-- stop {"id": "settings-set", "file": "Engine/Source/Engine/Core/Private/Core/Settings/Registries/MSettingRegistry.cpp", "from": "TResult<void> MSettingRegistry::SetValue(", "to": null, "mark": ["Entry->Desc.bReadOnly", "ENGINE_BUILD_SHIPPING", "CheckValue", "Normalize", "Resolve(*Entry)"], "checked": "3ed2a5846b4b"} -->

The console, the panels and code change a value through this function, so one set of rules holds for all. A setting that is read at the start refuses, and says where to set it. A cheat refuses in a Shipping build. A text that does not fit the type or the options gives an error, and the old value stays. Only then does the text go into its layer.

[`Engine/Source/Engine/Core/Private/Core/Settings/Registries/MSettingRegistry.cpp`](../../Source/Engine/Core/Private/Core/Settings/Registries/MSettingRegistry.cpp)

## Which value wins

<!-- stop {"id": "settings-resolve", "file": "Engine/Source/Engine/Core/Private/Core/Settings/Registries/MSettingRegistry.cpp", "from": "void MSettingRegistry::Resolve(FEntry& Entry)", "to": "const FString Previous", "mark": ["Entry.DefaultText", "LayerCount - 1", "Layers[Index].Find(Key)", "Normalize"], "checked": "155aed3ee29b"} -->

A setting keeps no single value, but one text for each layer: default, project, platform, user, command line and console. This loop goes from the last layer down and takes the first text that is valid. A wrong text in a file is skipped, and the layer below it counts. Because the lower layers are still there, you can take a value away, and the one below it shows again. After this part, the function writes the winner into the member of the struct, and tells who listens if the value changed.

[`Engine/Source/Engine/Core/Private/Core/Settings/Registries/MSettingRegistry.cpp`](../../Source/Engine/Core/Private/Core/Settings/Registries/MSettingRegistry.cpp)

## Who hears of it

<!-- stop {"id": "settings-heard", "file": "Engine/Source/Engine/World/Private/World/Objects/MSession.cpp", "from": "if (MSettingRegistry* const Settings = FindSubsystem<MSettingRegistry>())", "to": null, "mark": ["AddOnStructChanged", "OnSettingsChanged(Struct)"], "checked": "c78eddc93b8f"} -->

Most code hears nothing: it reads the member the next time it runs. Code that must act on a change, such as the audio with its volume, needs a call. The session listens once for all its subsystems and calls `OnSettingsChanged` on each, with the struct that changed. The subsystem compares it with its own struct and ignores the others.

[`Engine/Source/Engine/World/Private/World/Objects/MSession.cpp`](../../Source/Engine/World/Private/World/Objects/MSession.cpp)

## What is saved

<!-- stop {"id": "settings-save", "file": "Engine/Source/Engine/Core/Private/Core/Settings/Registries/MSettingRegistry.cpp", "from": "TResult<void> MSettingRegistry::SetAndSave(", "to": null, "mark": ["ReadChangedFile(Layer)", "SetValue", "SaveFile(Layer)"], "checked": "ad57d2a0ecdd"} -->

Only a change made for a file goes to the disk, such as one from Edit > Settings. The engine reads the file again first, if somebody else changed it meanwhile, so an open editor does not remove a line that you wrote by hand. Then it writes the values of this one layer, sorted by name. The whole text is made new, so comments in the file are lost. A file with an error in it is never written over: you get an error until you correct it.

[`Engine/Source/Engine/Core/Private/Core/Settings/Registries/MSettingRegistry.cpp`](../../Source/Engine/Core/Private/Core/Settings/Registries/MSettingRegistry.cpp)

## A setting of your own

<!-- stop {"id": "settings-own", "file": "Engine/Source/Engine/Application/Public/Application/Types/FLogSettings.h", "from": "struct FLogSettings final", "to": null, "mark": ["Prefix = \"log\"", "Section = \"Logging\"", "MPROPERTY(Setting", "ELogLevel Level"], "checked": "c137c9468dc2"} -->

This is a full settings struct of the engine. To add one:

1. In a header, write a struct with a `Prefix` and a `Section`, and mark each member with `MPROPERTY(Setting, Tooltip(...))`. A member is a `bool`, an `int32`, a `float`, an `FString` or an enum.

2. Register it in `Register` of your module: `Registries.GetRegistry<MSettingRegistry>().Register<FYourSettings>();`. It needs `Core/Modules/Objects/MRegistries.h` and `Core/Settings/Registries/MSettingRegistry.h`. The call returns the struct whose members always have the current values.

3. Read a member where you need it, or get the struct with `GetSettings<FYourSettings>()`.

The console, the command line, the files and the settings window know it from then on. Add `ReadAtStart` for a value that cannot change while the program runs, and `Cheat` for one that players must not have. See [Settings and console](../Technical/SettingsAndConsole.md).

[`Engine/Source/Engine/Application/Public/Application/Types/FLogSettings.h`](../../Source/Engine/Application/Public/Application/Types/FLogSettings.h)

## A command of your own

<!-- stop {"id": "settings-own-command", "file": "Engine/Source/Engine/Application/Private/Developer/Application/Insights/Subsystems/SInsightsToolSubsystem.cpp", "from": "FConsoleCommandDesc OpenCommand;", "to": "Console->RegisterCommand(MoveTemp(OpenCommand));", "mark": ["OpenCommand.Arguments", "OpenCommand.Run = [this]", "Arguments.IsEmpty()", "RegisterCommand"], "checked": "2c50ca22141a"} -->

A setting is a value, and a command does something once. This one is `trace.open`, which shows a recording in Insights. To add one:

1. Include `Application/Console/Objects/MConsole.h`, and fill an `FConsoleCommandDesc` with a name and a description. `Arguments` is only the text that the help shows.

2. Give it a function in `Run`. It gets the console and the words after the name. All of them are text, so check them, and print an error that says what is missing.

3. Register it with `Application.GetConsole().RegisterCommand` in the `OnStart` of your game.

4. Call `UnregisterCommand` with its name in `OnShutdown`. The editor starts your game each time you play, and two commands cannot have the same name.

Set `bCheat` for a command that must not run in a Shipping build. See [Add your own command](../Technical/SettingsAndConsole.md#add-your-own-command).

[`Engine/Source/Engine/Application/Private/Developer/Application/Insights/Subsystems/SInsightsToolSubsystem.cpp`](../../Source/Engine/Application/Private/Developer/Application/Insights/Subsystems/SInsightsToolSubsystem.cpp)
