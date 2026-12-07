#include "MEditor.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FAssetCommands.h"
#include "Commands/Library/FPrefabCommands.h"
#include "Commands/Library/FWorldCommands.h"
#include "Console/MConsole.h"
#include "ContentBrowserPanel/UI/SContentBrowserPanel.h"
#include "Documents/MEditorDocument.h"
#include "Prefabs/MPrefabLibrary.h"
#include "ProjectBuild/MProjectBuildTask.h"
#include "Rendering/MRenderAssets.h"
#include "SceneDialogs/Library/FSceneDialogs.h"
#include "SceneEditing/Library/FSceneCommands.h"
#include "SceneEditing/MSceneDocument.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"

void MEditor::RegisterCommands()
{
    RegisterLibraryCommands();
    RegisterEditCommands();
    RegisterPlayCommands();
    RegisterRunCommands();
    RegisterProjectCommands();
    RegisterRestartCommands();
    RegisterWindowCommands();
    RegisterConsoleCommands();
}

void MEditor::RegisterLibraryCommands()
{
    // The scene's commands, and the world's, which change the edit world only while the game does not play
    FSceneCommands::Register(*Commands,
        {
            .GetScene = [this]() -> MSceneDocument&
    {
        return GetSceneDocument();
    },
            .GetDocuments = [this]()
    {
        TArray<MSceneDocument*> Files;
        for (const TUniquePtr<MEditorDocument>& Document : Documents)
        {
            Files.Add(&Document->GetFile());
        }
        return Files;
    },
            .CanEdit = [this]()
    {
        return !IsPlaying();
    },
            .OnSceneAdded = [this]()
    {
        OnSceneFilesAdded();
    },
            .OpenPrefab = [this](FStringView Reference)
    {
        return OpenPrefabDocument(Reference);
    },
        });
    FWorldCommands::Register(*Commands,
        {
            .Types = &Application->GetComponentTypes(),
            .Prefabs = &Application->GetPrefabs(),
            .Meshes = &Application->GetRenderAssets().GetLoader(),
            .CanEdit = [this]()
    { return !IsPlaying(); },
            .GetSelection = [this]()
    { return GetSelection(); },
            .GetSelectedEntities = [this]()
    { return GetSelectedEntities(); },
            .Select = [this](MEntity Entity)
    { Select(Entity); },
            .SelectMany = [this](TArrayView<const MEntity> Entities)
    { SelectMany(Entities); },
            .GetNewLocation = [this]()
    { return GetViewCenter(); },
            .GetClipboard = []()
    { return SUI::GetClipboard(); },
            .SetClipboard = [](FStringView Text)
    { SUI::CopyToClipboard(Text); },
        });

    // The asset commands change files; the registry scans the content folder again after each
    FAssetCommands::Register(*Commands, GetAssetContext());
    FPrefabCommands::Register(*Commands,
        {
            .Prefabs = &Application->GetPrefabs(),
            .Assets = &Application->GetAssetRegistry(),
            .Types = &Application->GetComponentTypes(),
            .CanEdit = [this]()
    { return !IsPlaying(); },
            .OnChanged = [this]()
    { OnSceneFilesAdded(); },
            .Select = [this](MEntity Entity)
    { Select(Entity); },
            .GetNewLocation = [this]()
    { return GetViewCenter(); },
        });
}

void MEditor::RegisterEditCommands()
{
    // Undo and redo, which the play world does not have
    Commands->Register({
        .Id = "edit.undo",
        .Title = "Undo",
        .Category = "Edit",
        .Description = "Takes back the last change to the edit world.",
        .Shortcut = "Ctrl Z",
        .CanRun = [this]()
    { return !IsPlaying() && GetTransactions().CanUndo(); },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        const FString Title = GetTransactions().GetInfo(GetTransactions().GetDoneCount() - 1).Title;
        GetTransactions().Undo();
        return FCommandResult{.Message = FString::Format("Undid {}.", Title)};
    },
    });
    Commands->Register({
        .Id = "edit.redo",
        .Title = "Redo",
        .Category = "Edit",
        .Description = "Makes the last change that was undone again.",
        .Shortcut = "Ctrl Y",
        .CanRun = [this]()
    { return !IsPlaying() && GetTransactions().CanRedo(); },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        const FString Title = GetTransactions().GetInfo(GetTransactions().GetDoneCount()).Title;
        GetTransactions().Redo();
        return FCommandResult{.Message = FString::Format("Redid {}.", Title)};
    },
    });
    Commands->Register({
        .Id = "palette.open",
        .Title = "Run a Command",
        .Category = "Edit",
        .Description = "Opens the command palette, to find any command by name and run it.",
        .Shortcut = "Ctrl K",
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        OpenCommandPalette();
        return FCommandResult{};
    },
    });
}

void MEditor::RegisterPlayCommands()
{
    Commands->Register({
        .Id = "play.start",
        .Title = "Play in Editor",
        .Category = "Play",
        .Description = "Runs the game in the viewport, in a world of its own. The edit world stays as it is. --simulate runs it without the game's controls, with the view free; --here starts the player in the middle of the view.",
        .Shortcut = "Alt P",
        .Inputs = {{.Name = "simulate", .Type = "bool", .Description = "Run the world without giving the game its controls"}, {.Name = "here", .Type = "bool", .Description = "Start the player in the middle of the view"}},
        .CanRun = [this]()
    { return !IsPlaying(); },
        .Run = [this](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const auto IsOn = [&Arguments](FStringView Name)
        {
            const FString* const Value = Arguments.Find(Name);
            return Value != nullptr && *Value != "false";
        };
        const bool bSimulate = IsOn("simulate");
        Play(bSimulate, IsOn("here") ? TOptional<FVector>(GetViewCenter()) : TOptional<FVector>());
        return FCommandResult{.Message = FString::Format("{} {}.", bSimulate ? "Simulating" : "Playing", ProjectName)};
    },
    });
    Commands->Register({
        .Id = "play.eject",
        .Title = "Eject or Possess",
        .Category = "Play",
        .Description = "While the game plays, leaves its camera for the editor's free view, muting its controls; again, gives the game its view and controls back.",
        .Shortcut = "F8",
        .CanRun = [this]()
    { return IsPlaying(); },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        SetEjected(!bEjected);
        return FCommandResult{.Message = bEjected ? FString("Ejected: the view is free, and the game's controls are muted.") : FString("Possessed: the game has its view and controls.")};
    },
    });
    Commands->Register({
        .Id = "play.timeScale",
        .Title = "Set Time Scale",
        .Category = "Play",
        .Description = "Sets how fast game time runs, for this run of the editor: 0.5 is half speed, 1 is normal.",
        .Inputs = {{.Name = "scale", .Type = "number", .bRequired = true, .Description = "From 0 to 10"}},
        .Run = [this](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const TOptional<double> Scale = Arguments.Find("scale")->ToDouble();
        if (!Scale.IsSet() || Scale.GetValue() < 0.0 || Scale.GetValue() > 10.0)
        {
            return MakeError("The time scale must be a number from 0 to 10, not '{}'.", *Arguments.Find("scale"));
        }
        SetTimeScale(static_cast<float>(Scale.GetValue()));
        return FCommandResult{.Message = FString::Format("Time scale {}.", GetTimeScale())};
    },
    });
}

void MEditor::RegisterRunCommands()
{
    Commands->Register({
        .Id = "play.pause",
        .Title = "Pause or Resume",
        .Category = "Play",
        .Description = "Pauses the game, or lets it run again.",
        .CanRun = [this]()
    { return IsPlaying(); },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        TogglePause();
        return FCommandResult{.Message = bPaused ? FString("Paused.") : FString("Running.")};
    },
    });
    Commands->Register({
        .Id = "play.step",
        .Title = "Step One Frame",
        .Category = "Play",
        .Description = "While paused, runs the game for one fixed step.",
        .CanRun = [this]()
    { return IsPlaying() && bPaused; },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        Step();
        return FCommandResult{};
    },
    });
    Commands->Register({
        .Id = "play.stop",
        .Title = "Stop",
        .Category = "Play",
        .Description = "Ends the game or the prefab's simulation and throws the play world away; the edit world shows again.",
        .Shortcut = "Esc",
        .CanRun = [this]()
    { return IsPlaying(); },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        Stop();
        return FCommandResult{.Message = "Stopped."};
    },
    });
    Commands->Register({
        .Id = "prefab.simulate",
        .Title = "Simulate Prefab",
        .Category = "Play",
        .Description = "Runs a copy of the open prefab in the play world, with its physics, flipbooks and behaviors but no game. Stop throws the copy away.",
        .CanRun = [this]()
    { return !IsPlaying() && ActiveDocument > 0; },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        SimulatePrefab();
        return FCommandResult{.Message = FString::Format("Simulating {}.", GetActiveFile().GetReference())};
    },
    });
}

void MEditor::RegisterProjectCommands()
{
    Commands->Register({
        .Id = "scene.setStartup",
        .Title = "Set as Startup Scene",
        .Category = "Scene",
        .Description = "Makes the open scene the one the game starts in and the editor opens, in the project file.",
        .CanRun = [this]()
    { return !GetSceneDocument().IsUntitled(); },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        return SetStartupScene();
    },
    });
    Commands->Register({
        .Id = "build.run",
        .Title = "Build & Run",
        .Category = "Build",
        .Description = "Builds the game with the chosen configuration, then starts it in its own window.",
        .Shortcut = "Ctrl B",
        .CanRun = [this]()
    { return !Build.IsValid() || !Build->IsBuilding(); },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        StartBuild(true);
        return FCommandResult{.Message = FString::Format("Building {} ({}).", ProjectName, BuildConfiguration.Get())};
    },
    });
    Commands->Register({
        .Id = "build.build",
        .Title = "Build",
        .Category = "Build",
        .Description = "Builds the game with the chosen configuration, without starting it.",
        .Shortcut = "Ctrl Shift B",
        .CanRun = [this]()
    { return !Build.IsValid() || !Build->IsBuilding(); },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        StartBuild(false);
        return FCommandResult{.Message = FString::Format("Building {} ({}).", ProjectName, BuildConfiguration.Get())};
    },
    });
    Commands->Register({
        .Id = "build.cancel",
        .Title = "Cancel Build",
        .Category = "Build",
        .Description = "Stops the running build.",
        .CanRun = [this]()
    { return Build.IsValid() && Build->IsBuilding(); },
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        CancelBuild();
        return FCommandResult{.Message = "Canceled the build."};
    },
    });
}

void MEditor::RegisterRestartCommands()
{
    Commands->Register({
        .Id = "editor.restart",
        .Title = "Restart Editor",
        .Category = "Build",
        .Description = "Starts the editor again, as after building it elsewhere, reopening the scene, the prefab tabs, the selection and the views. Needs everything saved.",
        .CanRun = [this]()
    { return !IsPlaying(); },
        .Run = [this](const MCommandArguments&)
    {
        return Restart(false);
    },
    });
    Commands->Register({
        .Id = "editor.rebuildRestart",
        .Title = "Rebuild and Restart Editor",
        .Category = "Build",
        .Description = "Builds the editor with the project's code, then starts it again, reopening the scene, the prefab tabs, the selection and the views. Needs everything saved.",
        .Shortcut = "Ctrl Alt R",
        .CanRun = [this]()
    { return !IsPlaying() && (!Build.IsValid() || !Build->IsBuilding()); },
        .Run = [this](const MCommandArguments&)
    {
        return Restart(true);
    },
    });
}

void MEditor::RegisterWindowCommands()
{
    Commands->Register({
        .Id = "content.toggle",
        .Title = "Show or Hide Content",
        .Category = "View",
        .Description = "Opens the Content Browser and brings it to the front, or closes it when it is in front already.",
        .Shortcut = "Ctrl Space",
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        MUIContext& UI = Application->GetUI();
        if (UI.IsPanelShown("Assets.ContentBrowser"))
        {
            UI.GetPanels().SetOpen("Assets.ContentBrowser", false);
        }
        else
        {
            UI.FocusPanel("Assets.ContentBrowser");
        }
        return FCommandResult{};
    },
    });
    Commands->Register({
        .Id = "content.browse",
        .Title = "Browse to Asset",
        .Category = "View",
        .Description = "Shows an asset in the Content Browser, selected, with its references.",
        .Inputs = {{.Name = "asset", .Type = "asset id or path", .bRequired = true}},
        .Run = [this](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const TResult<FAssetEntry> Entry = FAssetCommands::FindAsset(*Arguments.Find("asset"), Application->GetAssetRegistry());
        if (Entry.IsError())
        {
            return Entry.GetError();
        }
        Application->GetUI().FocusPanel("Assets.ContentBrowser");
        ContentBrowser->BrowseTo(Entry->Id);
        return FCommandResult{};
    },
    });
    Commands->Register({
        .Id = "panel.show",
        .Title = "Show Panel",
        .Category = "View",
        .Description = "Opens a panel and brings it to the front, such as --panel=Scene.WorldSettings.",
        .Inputs = {{.Name = "panel", .Type = "panel id", .bRequired = true}},
        .Run = [this](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const FString& Id = *Arguments.Find("panel");
        MUIContext& UI = Application->GetUI();
        if (UI.GetPanels().FindDesc(Id) == nullptr)
        {
            return MakeError("No panel has the id '{}'. The Window menu lists the panels.", Id);
        }
        UI.FocusPanel(Id);
        return FCommandResult{.Message = FString::Format("Showed {}.", Id)};
    },
    });
    Commands->Register({
        .Id = "file.quit",
        .Title = "Quit",
        .Category = "File",
        .Description = "Closes the editor.",
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        FSceneDialogs::Quit(*this);
        return FCommandResult{};
    },
    });
}

void MEditor::RegisterConsoleCommands()
{
    // Each command also runs from the console, by its id, as the palette shows it
    MConsole& Console = Application->GetConsole();
    for (const FCommandDesc& Command : Commands->GetCommands())
    {
        const FString Id = Command.Id;
        Console.RegisterCommand({
            .Name = Id,
            .Arguments = MCommands::GetUsage(Command).Mid(Id.Len()).TrimStartAndEnd(),
            .Description = Command.Title,
            .Run = [this, Id](MConsole& InConsole, TArrayView<const FString> Words)
        { RunFromConsole(InConsole, Id, Words); },
        });
        ConsoleCommands.Add(Id);
    }

    // Selecting is no change to the world, so it is a console command only
    Console.RegisterCommand({
        .Name = "select",
        .Arguments = "<name>[, <name>...]",
        .Description = "Select entities of the shown world by name or # and number, separated by commas; the last one is the primary",
        .Run = [this](MConsole& InConsole, TArrayView<const FString> Words)
    { SelectFromConsole(InConsole, Words); },
    });
    ConsoleCommands.Add("select");
}

void MEditor::RunFromConsole(MConsole& Console, FStringView Id, TArrayView<const FString> Words)
{
    const TResult<MCommandArguments> Arguments = MCommandArguments::Parse(Words);
    const TResult<FCommandResult> Result = Arguments.IsOk() ? Commands->Run(Id, *Arguments, EChangeSource::Console) : TResult<FCommandResult>(Arguments.GetError());
    if (Result.IsError())
    {
        Console.Print(Result.GetError().Message, EConsoleTone::Warning);
    }
    else if (!Result->Message.IsEmpty())
    {
        Console.Print(Result->Message);
    }
}

void MEditor::SelectFromConsole(MConsole& Console, TArrayView<const FString> Words)
{
    const FString Names = FString::Join(Words, " ");
    if (Names.IsEmpty())
    {
        Select(MEntity());
        Console.Print("select needs a name, such as select Ship, or several, such as select Rock, Ship.", EConsoleTone::Warning);
        return;
    }
    TArray<MEntity> Found;
    for (const FString& Name : Names.Split(",", true))
    {
        const TResult<MEntity> Entity = FWorldCommands::FindEntity(GetShownWorld(), Name.View().TrimStartAndEnd());
        if (Entity.IsError())
        {
            Console.Print(Entity.GetError().Message, EConsoleTone::Warning);
            continue;
        }
        Found.Remove(*Entity);
        Found.Add(*Entity);
    }
    SelectMany(Found);
    Console.Print(FString::Format("Selected {} {}.", Found.Num(), Found.Num() == 1 ? "entity" : "entities"));
}

void MEditor::RegisterShortcutSettings()
{
    // keys.entity.duplicate = "Ctrl D": files, the console and Project Settings can change it
    MSettings& Settings = Application->GetSettings();
    TArray<FString> Ids;
    for (const FCommandDesc& Command : Commands->GetCommands())
    {
        if (!Command.Shortcut.IsEmpty())
        {
            Ids.Add(Command.Id);
        }
    }
    for (const FString& Id : Ids)
    {
        const FString Name = FString::Format("keys.{}", Id);
        const FCommandDesc* const Command = Commands->Find(Id);
        const TSetting<FString> Keys = Settings.Register<FString>(
            {
                .Name = Name,
                .Description = FString::Format("The keys of {}: modifiers then a key, such as Ctrl Shift D; empty for none", Command->Title),
                .OnChanged = [this, Id, Name]()
        {
            if (const TOptional<FSettingInfo> Info = Application->GetSettings().FindSetting(Name))
            {
                Commands->SetShortcut(Id, Info->Value);
            }
        },
            },
            Command->Shortcut);
        Commands->SetShortcut(Id, Keys.Get());
        ShortcutSettings.Add(Name);
    }
}

void MEditor::HoldShortcuts()
{
    ShortcutsHeldFrame = Application->GetFrameCount();
}

void MEditor::HoldShortcut(FStringView Shortcut)
{
    HeldShortcut = FString(Shortcut);
    ShortcutHeldFrame = Application->GetFrameCount();
}

void MEditor::RunShortcuts()
{
    // While something held the keys this frame or the last, they run nothing
    if (ShortcutsHeldFrame.IsSet() && Application->GetFrameCount() <= ShortcutsHeldFrame.GetValue() + 1)
    {
        return;
    }

    // While the game has the keyboard, only the play controls listen, so Esc still stops it
    const bool bGameHasKeys = IsPlaying() && !SUI::WantsKeyboard();
    const bool bOneHeld = ShortcutHeldFrame.IsSet() && Application->GetFrameCount() <= ShortcutHeldFrame.GetValue() + 1;
    for (const FCommandDesc& Command : Commands->GetCommands())
    {
        if (Command.Shortcut.IsEmpty() || (bGameHasKeys && Command.Category != "Play") || (bOneHeld && Command.Shortcut == HeldShortcut) || !SUI::IsShortcutPressed(Command.Shortcut) || !Commands->CanRun(Command.Id))
        {
            continue;
        }

        // Saving and opening go through their dialogs, which ask for what they need
        if (Command.Id == "file.saveAll")
        {
            FSceneDialogs::SaveAll(*this);
        }
        else if (Command.Id == "scene.open")
        {
            FSceneDialogs::ShowOpen(*this);
        }
        else
        {
            RunCommand(Command.Id);
        }
        return;
    }
}
