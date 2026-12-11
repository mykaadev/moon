#include "MEditor.h"

#include "Application/MApplication.h"
#include "AssetViewerPanel/Library/FAssetViewer.h"
#include "AssetViewerPanel/UI/SAssetViewerPanel.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Builds/Library/FEditorBuilds.h"
#include "CommandPalette/UI/SCommandPalette.h"
#include "Commands/Library/FAuthoringCommands.h"
#include "Commands/Library/FWorldCommands.h"
#include "Common/Library/FAssetPlacement.h"
#include "Console/MConsole.h"
#include "ContentBrowserPanel/Library/FContentBrowser.h"
#include "ContentBrowserPanel/UI/SContentBrowserPanel.h"
#include "Documents/MEditorDocument.h"
#include "FileSystem/Library/FPath.h"
#include "Panels/FEditorPanels.h"
#include "Prefabs/MPrefabLibrary.h"
#include "ProjectSettingsPanel/Library/FProjectSettingsSteps.h"
#include "SceneDialogs/Library/FSceneDialogs.h"
#include "SceneEditing/MSceneDocument.h"
#include "Settings/MSettings.h"
#include "UI/Library/FUILayouts.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"
#include "ViewportPanel/Library/FViewport.h"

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
    const auto CanEdit = [this]()
    {
        return !IsPlaying();
    };
    const auto GetSelectedEntity = [this]()
    {
        return GetSelection();
    };
    const auto GetSelectedList = [this]()
    {
        return GetSelectedEntities();
    };
    const auto SelectEntity = [this](MEntity Entity)
    {
        Select(Entity);
    };
    const auto SelectEntities = [this](TArrayView<const MEntity> Entities)
    {
        SelectMany(Entities);
    };
    const auto GetViewMiddle = [this]()
    {
        return GetViewCenter();
    };
    const auto GetClipboardText = []()
    {
        return SUI::GetClipboard();
    };
    const auto SetClipboardText = [](FStringView Text)
    {
        SUI::CopyToClipboard(Text);
    };
    const auto OnFilesAdded = [this]()
    {
        OnSceneFilesAdded();
    };
    const auto GetScene = [this]() -> MSceneDocument&
    {
        return GetSceneDocument();
    };
    const auto GetOpenFiles = [this]()
    {
        TArray<MSceneDocument*> Files;
        for (const TUniquePtr<MEditorDocument>& Document : Documents)
        {
            Files.Add(&Document->GetFile());
        }
        return Files;
    };
    const auto OpenPrefab = [this](FStringView File)
    {
        return OpenPrefabDocument(File);
    };

    // The world and the documents change only while the game does not play; the registry scans the content folder
    // again after files change
    FAuthoringCommands::RegisterAll(*Commands,
        {
            .GetScene = GetScene,
            .Assets = &Application->Get<MAssetRegistry>(),
            .Types = &Application->GetComponentTypes(),
            .Prefabs = &Application->Get<MPrefabLibrary>(),
            .Meshes = &Application->Get<MAssetLoader>(),
            .ProjectFile = GetProjectFile(),
            .GetDocuments = GetOpenFiles,
            .OpenPrefab = OpenPrefab,
            .CanEdit = CanEdit,
            .OnFilesChanged = OnFilesAdded,
            .GetSelection = GetSelectedEntity,
            .GetSelectedEntities = GetSelectedList,
            .Select = SelectEntity,
            .SelectMany = SelectEntities,
            .GetNewLocation = GetViewMiddle,
            .GetClipboard = GetClipboardText,
            .SetClipboard = SetClipboardText,
        });
}

void MEditor::RegisterEditCommands()
{
    const auto CanUndo = [this]()
    {
        return !IsPlaying() && GetTransactions().CanUndo();
    };
    const auto CanRedo = [this]()
    {
        return !IsPlaying() && GetTransactions().CanRedo();
    };

    // Undo and redo, which the play world does not have
    Commands->Register({
        .Id = "edit.undo",
        .Title = "Undo",
        .Category = "Edit",
        .Description = "Takes back the last change to the edit world.",
        .Shortcut = "Ctrl Z",
        .CanRun = CanUndo,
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
        .CanRun = CanRedo,
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        const FString Title = GetTransactions().GetInfo(GetTransactions().GetDoneCount()).Title;
        GetTransactions().Redo();
        return FCommandResult{.Message = FString::Format("Redid {}.", Title)};
    },
    });
    Commands->Register({
        .Id = "palette.open",
        .Title = "Search or Run",
        .Category = "Edit",
        .Description = "Opens the command palette, to find any command by name and run it.",
        .Shortcut = "Ctrl K",
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        GetTool<SCommandPalette>().Open();
        return FCommandResult{};
    },
    });
}

void MEditor::RegisterPlayCommands()
{
    const auto CanEdit = [this]()
    {
        return !IsPlaying();
    };
    const auto IsInPlay = [this]()
    {
        return IsPlaying();
    };

    Commands->Register({
        .Id = "play.start",
        .Title = "Play in Viewport",
        .Category = "Play",
        .Description =
            "Runs the game in the viewport, in a world of its own. The edit world stays as it is. --simulate runs it "
            "without the game's controls, with the view free; --here starts the player in the middle of the view.",
        .Shortcut = "Alt P",
        .Inputs =
            {
                {.Name = "simulate",
                    .Type = "bool",
                    .Description = "Run the world without giving the game its controls"},
                {.Name = "here", .Type = "bool", .Description = "Start the player in the middle of the view"},
            },
        .CanRun = CanEdit,
        .Run = [this](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const bool bSimulate = Arguments.IsOn("simulate");
        Play(bSimulate, Arguments.IsOn("here") ? TOptional<FVector>(GetViewCenter()) : TOptional<FVector>());
        return FCommandResult{.Message = FString::Format("{} {}.", bSimulate ? "Simulating" : "Playing", ProjectName)};
    },
    });
    Commands->Register({
        .Id = "play.eject",
        .Title = "Eject or Possess",
        .Category = "Play",
        .Description = "While the game plays, leaves its camera for the editor's free view, muting its controls; "
                       "again, gives the game its view and controls back.",
        .Shortcut = "F8",
        .CanRun = IsInPlay,
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        SetEjected(!bEjected);
        return FCommandResult{.Message = bEjected
                ? FString("Ejected: the view is free, and the game's controls are muted.")
                : FString("Possessed: the game has its view and controls.")};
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
    const auto IsInPlay = [this]()
    {
        return IsPlaying();
    };
    const auto IsPaused = [this]()
    {
        return IsPlaying() && bPaused;
    };
    const auto CanSimulatePrefab = [this]()
    {
        return !IsPlaying() && ActiveDocument > 0;
    };

    Commands->Register({
        .Id = "play.pause",
        .Title = "Pause",
        .Category = "Play",
        .Description = "Pauses the game, or lets it run again.",
        .CanRun = IsInPlay,
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        TogglePause();
        return FCommandResult{.Message = bPaused ? FString("Paused.") : FString("Running.")};
    },
    });
    Commands->Register({
        .Id = "play.step",
        .Title = "Step",
        .Category = "Play",
        .Description = "While paused, runs the game for one fixed step.",
        .CanRun = IsPaused,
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
        .CanRun = IsInPlay,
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
        .Description = "Runs a copy of the open prefab in the play world, with its physics, flipbooks and behaviors "
                       "but no game. Stop throws the copy away.",
        .CanRun = CanSimulatePrefab,
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        SimulatePrefab();
        return FCommandResult{.Message = FString::Format("Simulating {}.", GetActiveFile().GetName())};
    },
    });
}

void MEditor::RegisterProjectCommands()
{
    const auto HasSceneFile = [this]()
    {
        return !GetSceneDocument().IsUntitled();
    };
    const auto CanBuild = [this]()
    {
        return !FEditorBuilds::IsBuilding(*this);
    };
    const auto IsBuildRunning = [this]()
    {
        return FEditorBuilds::IsBuilding(*this);
    };

    Commands->Register({
        .Id = "scene.setStartup",
        .Title = "Set as Startup Scene",
        .Category = "Scene",
        .Description = "Makes the open scene the one the game starts in and the editor opens, in the project file.",
        .CanRun = HasSceneFile,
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
        .Shortcut = "Ctrl F5",
        .CanRun = CanBuild,
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        ENGINE_RETURN_IF_ERROR(FEditorBuilds::Start(*this, true));
        return FCommandResult{.Message = FString::Format("Building {} ({}).", ProjectName, FEditorBuilds::GetConfiguration(*this))};
    },
    });
    Commands->Register({
        .Id = "build.build",
        .Title = "Build",
        .Category = "Build",
        .Description = "Builds the game with the chosen configuration, without starting it.",
        .Shortcut = "Ctrl Shift B",
        .CanRun = CanBuild,
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        ENGINE_RETURN_IF_ERROR(FEditorBuilds::Start(*this, false));
        return FCommandResult{.Message = FString::Format("Building {} ({}).", ProjectName, FEditorBuilds::GetConfiguration(*this))};
    },
    });
    Commands->Register({
        .Id = "build.cancel",
        .Title = "Cancel Build",
        .Category = "Build",
        .Description = "Stops the running build.",
        .CanRun = IsBuildRunning,
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        FEditorBuilds::Cancel(*this);
        return FCommandResult{.Message = "Canceled the build."};
    },
    });
}

void MEditor::RegisterRestartCommands()
{
    const auto CanEdit = [this]()
    {
        return !IsPlaying();
    };
    const auto CanRestart = [this]()
    {
        return !IsPlaying() && !FEditorBuilds::IsBuilding(*this);
    };

    Commands->Register({
        .Id = "editor.restart",
        .Title = "Restart Editor",
        .Category = "Build",
        .Description = "Starts the editor again, as after building it elsewhere, reopening the scene, the prefab tabs, "
                       "the selection and the views. Needs everything saved.",
        .CanRun = CanEdit,
        .Run =
            [this](const MCommandArguments&)
    {
        return Restart(false);
    },
    });
    Commands->Register({
        .Id = "editor.rebuildRestart",
        .Title = "Rebuild and Restart",
        .Category = "Build",
        .Description = "Builds the editor with the project's code, then starts it again, reopening the scene, the "
                       "prefab tabs, the selection and the views. Needs everything saved.",
        .Shortcut = "Ctrl Alt R",
        .CanRun = CanRestart,
        .Run =
            [this](const MCommandArguments&)
    {
        return Restart(true);
    },
    });
}

FAssetId MEditor::FindViewedAsset() const
{
    const MUIContext& UI = Application->GetUI();
    const SAssetViewerPanel* const AssetViewer = FindTool<SAssetViewerPanel>();
    if (AssetViewer == nullptr || !UI.IsPanelInFront(FEditorPanels::AssetViewer) || UI.IsPanelShown(FEditorPanels::Viewport))
    {
        return {};
    }
    const FAssetId Asset = AssetViewer->GetAsset();
    return Application->Get<MAssetRegistry>().Find(Asset) != nullptr ? Asset : FAssetId();
}

FAssetId MEditor::GetBrowsedAsset() const
{
    const SContentBrowserPanel* const ContentBrowser = FindTool<SContentBrowserPanel>();
    return ContentBrowser != nullptr ? ContentBrowser->GetSelected() : FAssetId();
}

const FAssetEntry* MEditor::FindDocumentAsset(const MSceneDocument& File) const
{
    return File.GetAssetId().IsValid() ? Application->Get<MAssetRegistry>().Find(File.GetAssetId()) : nullptr;
}

TResult<FAssetId> MEditor::FindBrowseTarget() const
{
    if (const FAssetId Viewed = FindViewedAsset(); Viewed.IsValid())
    {
        return Viewed;
    }
    const MSceneDocument& Active = GetActiveFile();
    if (!GetSelection().IsValid() && Active.IsPrefab())
    {
        if (!Active.GetAssetId().IsValid())
        {
            return MakeError("{} is not imported yet; try again in a moment.", Active.GetName());
        }
        return Active.GetAssetId();
    }
    return FAssetPlacement::FindAssetOf(GetSelection());
}

void MEditor::RegisterWindowCommands()
{
    Commands->Register({
        .Id = "content.toggle",
        .Title = "Content Browser",
        .Category = "View",
        .Description = "Opens the Content Browser and brings it to the front, or closes it when it is in front already.",
        .Shortcut = "Ctrl Space",
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        MUIContext& UI = Application->GetUI();
        if (UI.IsPanelShown(FEditorPanels::ContentBrowser))
        {
            UI.GetPanels().SetOpen(FEditorPanels::ContentBrowser, false);
        }
        else
        {
            UI.FocusPanel(FEditorPanels::ContentBrowser);
        }
        return FCommandResult{};
    },
    });
    Commands->Register({
        .Id = "asset.open",
        .Title = "Open",
        .Category = "Asset",
        .Description = "Opens an asset where it is edited: a scene in place of the open one, a prefab in a tab of its "
                       "own, anything else in the Asset Viewer.",
        .Inputs = {{.Name = "asset",
                       .Type = "asset",
                       .bRequired = true,
                       .Description = "The asset's name, its path in Content such as Meshes/Rover, or its id"},
            {.Name = "discard", .Type = "bool", .Description = "Leave the scene even with unsaved changes"}},
        .Run = [this](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const TResult<FAssetEntry> Entry = Application->Get<MAssetRegistry>().Resolve(*Arguments.Find("asset"));
        ENGINE_RETURN_IF_ERROR(Entry);
        const FString Id = Entry->Id.ToString();
        if (Entry->Type != EAssetType::Scene && Entry->Type != EAssetType::Prefab)
        {
            return Commands->Run("asset.view", MCommandArguments().Set("asset", Id), EChangeSource::Editor);
        }

        // Scenes and prefabs open where they are edited, which play cannot share
        if (IsPlaying())
        {
            return MakeError("Stop playing to open {}.", MAssetRegistry::GetDisplayName(*Entry));
        }
        if (Entry->Type == EAssetType::Prefab)
        {
            return Commands->Run("prefab.edit", MCommandArguments().Set("prefab", Id), EChangeSource::Editor);
        }
        if (Arguments.IsOn("discard"))
        {
            return Commands->Run("scene.open", MCommandArguments().Set("scene", Id).Set("discard", "true"), EChangeSource::Editor);
        }
        FSceneDialogs::Open(*this, Entry->Id.ToString());
        return FCommandResult{};
    },
    });
    Commands->Register({
        .Id = "content.browse",
        .Title = "Browse to Asset",
        .Category = "Asset",
        .Description = "Shows an asset in the Content Browser: its folder, with the asset selected and scrolled to. "
                       "Without --asset, the Asset Viewer's asset while it hides the viewport, else the selected "
                       "entity's, else the open prefab's.",
        .Shortcut = "Ctrl B",
        .Inputs = {{.Name = "asset",
            .Type = "asset",
            .Description = "The asset's name, its path in Content such as Meshes/Rover, or its id; left out, the one "
                           "in front"}},
        .Run = [this](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        FString Asset;
        if (const FString* const Named = Arguments.Find("asset"))
        {
            Asset = *Named;
        }
        else
        {
            const TResult<FAssetId> Target = FindBrowseTarget();
            ENGINE_RETURN_IF_ERROR(Target);
            Asset = Target->ToString();
        }
        const TResult<FAssetEntry> Entry = Application->Get<MAssetRegistry>().Resolve(Asset);
        ENGINE_RETURN_IF_ERROR(Entry);
        Application->GetUI().FocusPanel(FEditorPanels::ContentBrowser);
        GetTool<SContentBrowserPanel>().BrowseTo(Entry->Id);
        return FCommandResult{
            .Message = FString::Format("Showing {} in the Content Browser.", MAssetRegistry::GetDisplayName(*Entry))};
    },
    });
    Commands->Register({
        .Id = "asset.copyid",
        .Title = "Copy Asset Id",
        .Category = "Asset",
        .Description = "Puts an asset's id on the clipboard: the asset given, or the one selected in the Content Browser.",
        .Inputs = {{.Name = "asset", .Type = "asset", .Description = "The asset's name, its path in Content, or its id; left out, the selected one"}},
        .Run = [this](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        FAssetId Id = GetBrowsedAsset();
        if (const FString* const Asset = Arguments.Find("asset"))
        {
            const TResult<FAssetEntry> Entry = Application->Get<MAssetRegistry>().Resolve(*Asset);
            ENGINE_RETURN_IF_ERROR(Entry);
            Id = Entry->Id;
        }
        if (!Id.IsValid())
        {
            return MakeError("Select an asset in the Content Browser, or give --asset.");
        }
        SUI::CopyToClipboard(Id.ToString());
        return FCommandResult{.Message = FString("Copied the asset's id.")};
    },
    });
    Commands->Register({
        .Id = "panel.show",
        .Title = "Show Panel",
        .Category = "View",
        .Description = "Opens a panel and brings it to the front, such as --panel=Scene.History.",
        .Inputs = {{.Name = "panel", .Type = "panel id", .bRequired = true}},
        .Run = [this](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const FString& Id = *Arguments.Find("panel");
        MUIContext& UI = Application->GetUI();
        if (UI.GetPanels().FindDesc(FName::FromRuntime(Id)) == nullptr)
        {
            return MakeError("No panel has the id '{}'. The Window menu lists the panels.", Id);
        }
        UI.FocusPanel(FName::FromRuntime(Id));
        return FCommandResult{.Message = FString::Format("Showed {}.", Id)};
    },
    });
    Commands->Register({
        .Id = "layout.check",
        .Title = "Check Layout Presets",
        .Category = "View",
        .Description = "Fails when one of the editor's layout presets names a panel that no panel has; other programs' presets are not checked.",
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        const MUIPanelRegistry& Panels = Application->GetUI().GetPanels();
        const TArray<FString> Names = FUILayouts::GetNames("");
        TArray<FString> Unknown;
        for (const FString& Name : Names)
        {
            const TResult<FUILayout> Layout = FUILayouts::Find(Name, "");
            ENGINE_RETURN_IF_ERROR(Layout);
            for (const FString& Id : FUILayouts::GetPanelIds(Layout.GetValue()))
            {
                if (Panels.FindDesc(FName::FromRuntime(Id)) == nullptr)
                {
                    Unknown.Add(FString::Format("{} in {}", Id, Name));
                }
            }
        }
        if (!Unknown.IsEmpty())
        {
            return MakeError("No panel has these ids: {}.", FString::Join(Unknown, ", "));
        }
        return FCommandResult{.Message = FString::Format("Every panel that the presets {} name is registered.", FString::Join(Names, ", "))};
    },
    });
    Commands->Register({
        .Id = "file.quit",
        .Title = "Quit",
        .Category = "File",
        .Description = "Closes the editor.",
        .Shortcut = "Ctrl Q",
        .Run = [this](const MCommandArguments&) -> TResult<FCommandResult>
    {
        FSceneDialogs::Quit(*this);
        return FCommandResult{};
    },
    });
}

void MEditor::RegisterConsoleCommands()
{
    const auto RunSelect = [this](MConsole& InConsole, TArrayView<const FString> Words)
    {
        SelectFromConsole(InConsole, Words);
    };

    // Each command also runs from the console, by its id, as the palette shows it
    MConsole& Console = Application->GetConsole();
    for (const FCommandDesc& Command : Commands->GetCommands())
    {
        const FString Id = Command.Id;
        const auto RunCommand = [this, Id](MConsole& InConsole, TArrayView<const FString> Words)
        {
            RunFromConsole(InConsole, Id, Words);
        };
        Console.RegisterCommand({
            .Name = Id,
            .Arguments = MCommands::GetUsage(Command).Mid(Id.Len()).TrimStartAndEnd(),
            .Description = Command.Title,
            .Run = RunCommand,
        });
        ConsoleCommands.Add(Id);
    }

    // Selecting is no change to the world, so it is a console command only
    Console.RegisterCommand({
        .Name = "select",
        .Arguments = "<name>[, <name>...]",
        .Description = "Select entities of the shown world by name or # and number, separated by commas; the last one is the primary",
        .Run = RunSelect,
    });
    ConsoleCommands.Add("select");
}

void MEditor::RunFromConsole(MConsole& Console, FStringView Id, TArrayView<const FString> Words)
{
    const FCommandDesc* const Command = Commands->Find(Id);
    const TResult<MCommandArguments> Arguments =
        Command != nullptr ? MCommandArguments::Parse(Words, *Command) : TResult<MCommandArguments>(MCommandArguments());
    const TResult<FCommandResult> Result = Arguments.IsOk() ? Commands->Run(Id, *Arguments, EChangeSource::Console)
                                                            : TResult<FCommandResult>(Arguments.GetError());
    // A failed command prints as an error, which also fails its line in a command file
    if (Result.IsError())
    {
        Console.Print(Result.GetError().Message, EConsoleTone::Error);
    }
    else if (!Result->Message.IsEmpty())
    {
        Console.Print(Result->Message);
    }
}

void MEditor::SelectFromConsole(MConsole& Console, TArrayView<const FString> Words)
{
    const FString Names = FString::Join(Words, " ").TrimStartAndEnd();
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
            Console.Print(Entity.GetError().Message, EConsoleTone::Error);
            continue;
        }
        Found.Remove(*Entity);
        Found.Add(*Entity);
    }
    SelectMany(Found);
    Console.Print(FString::Format("Selected {}.", FString::FormatCount(Found.Num(), "entity", "entities")));
}

void MEditor::RegisterShortcutSettings()
{
    // keys.entity.duplicate = "Ctrl D": files, the console and Project Settings can change it
    MSettings& Settings = Application->Get<MSettings>();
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
                .Description = FString::Format(
                    "The keys of {}: modifiers then a key, such as Ctrl Shift D; empty for none", Command->Title),
                .Section = FString(FProjectSettingsSteps::ShortcutsSection),
                .bPreference = true,
                .OnChanged =
                    [this, Id, Name]()
        {
            if (const TOptional<FSettingInfo> Info = Application->Get<MSettings>().FindSetting(Name))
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

    // While the game has the keyboard, only the play controls listen, so Esc still stops it, and the capture ones, so a
    // picture of the game can be taken
    const bool bGameHasKeys = IsPlaying() && !SUI::WantsKeyboard();
    const bool bOneHeld = ShortcutHeldFrame.IsSet() && Application->GetFrameCount() <= ShortcutHeldFrame.GetValue() + 1;
    for (const FCommandDesc& Command : Commands->GetCommands())
    {
        if (Command.Shortcut.IsEmpty() || (bGameHasKeys && Command.Category != "Play" && Command.Category != "Capture") || (bOneHeld && Command.Shortcut == HeldShortcut)
            || !SUI::IsShortcutPressed(Command.Shortcut) || !Commands->CanRun(Command.Id))
        {
            continue;
        }

        // Saving, opening and starting a scene go through their dialogs, which ask for what they need
        if (Command.Id == "file.saveAll")
        {
            FSceneDialogs::SaveAll(*this);
        }
        else if (Command.Id == "scene.open")
        {
            FSceneDialogs::ShowOpen(*this);
        }
        else if (Command.Id == "scene.new")
        {
            FSceneDialogs::New(*this);
        }
        else
        {
            RunCommand(Command.Id);
        }
        return;
    }
}
