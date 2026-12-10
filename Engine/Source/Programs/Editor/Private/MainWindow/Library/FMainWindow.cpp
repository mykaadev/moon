#include "MainWindow/Library/FMainWindow.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Builds/Library/FEditorBuilds.h"
#include "Commands/MCommandArguments.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "HistoryPanel/Library/FHistory.h"
#include "MEditor.h"
#include "Platform/Library/FPlatformShell.h"
#include "ProjectBuild/MProjectBuildTask.h"
#include "Projects/Library/FProjects.h"
#include "Rendering/MRenderAssets.h"
#include "SceneDialogs/Library/FSceneDialogs.h"
#include "SceneEditing/MSceneDocument.h"
#include "Transactions/MTransactions.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"

TArray<FMenuItem> FMainWindow::BuildMenu(MEditor& Editor, EMainMenu Menu)
{
    // The menu's own items, then those that modules add at its extension point, such as MainMenu.Tools
    TArray<FMenuItem> Items;
    FStringView Point;
    switch (Menu)
    {
    case EMainMenu::File:
        Items = BuildFileMenu(Editor);
        Point = "MainMenu.File";
        break;
    case EMainMenu::Edit:
        Items = BuildEditMenu(Editor);
        Point = "MainMenu.Edit";
        break;
    case EMainMenu::Entity:
        Items = BuildEntityMenu(Editor);
        Point = "MainMenu.Entity";
        break;
    case EMainMenu::Build:
        Items = BuildBuildMenu(Editor);
        Point = "MainMenu.Build";
        break;
    case EMainMenu::Tools:
        Items = BuildToolsMenu(Editor);
        Point = "MainMenu.Tools";
        break;
    case EMainMenu::Help:
        Items = BuildHelpMenu(Editor);
        Point = "MainMenu.Help";
        break;
    }
    FMenus::AddExtensions(Items, Editor, Point);
    return Items;
}

TArray<FMenuItem> FMainWindow::BuildViewItems(MEditor& Editor)
{
    FMenuItem Content = FMenus::Command(Editor, "content.toggle", {}, "Content Browser");
    Content.bChecked = Editor.GetApplication().GetUI().GetPanels().IsOpen("Assets.ContentBrowser");
    return {Content};
}

TArray<FMenuItem> FMainWindow::BuildConfigurationItems(MEditor& Editor)
{
    TArray<FMenuItem> Items;
    for (const FStringView Configuration : MProjectBuildTask::Configurations)
    {
        Items.Add(Action(Configuration, EMainWindowAction::SetConfiguration, Configuration, true,
            FEditorBuilds::GetConfiguration(Editor) == Configuration));
    }
    return Items;
}

TArray<FMenuItem> FMainWindow::BuildPlayOptions(MEditor& Editor)
{
    TArray<FMenuItem> Items;
    Items.Add(FMenus::Command(Editor, "play.start", {}, "Play in Viewport"));
    Items.Add(FMenus::Command(Editor, "play.start", MCommandArguments().Set("simulate", "true"), "Simulate"));
    Items.Add(FMenus::Command(Editor, "play.start", MCommandArguments().Set("here", "true"), "Play from Here"));
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "play.eject", {}, Editor.IsEjected() ? FStringView("Possess") : FStringView("Eject")));
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Section("Time Scale"));
    const float Current = Editor.GetTimeScale();
    for (const FStringView Scale : {"0.1", "0.25", "0.5", "1", "2"})
    {
        const TOptional<double> Parsed = FString(Scale).ToDouble();
        const float Value = Parsed.IsSet() ? static_cast<float>(Parsed.GetValue()) : 1.0f;
        FMenuItem Item = FMenus::Command(
            Editor, "play.timeScale", MCommandArguments().Set("scale", Scale), FString::Format("{}\xC3\x97", Scale));
        Item.bChecked = FMath::Abs(Current - Value) < 0.001f;
        Items.Add(Item);
    }
    return Items;
}

FRunResult FMainWindow::RunMenuItem(MEditor& Editor, const FMenuItem& Item)
{
    if (Item.Kind != EMenuItemKind::Action)
    {
        return FMenus::Run(Editor, Item);
    }
    switch (static_cast<EMainWindowAction>(Item.Action))
    {
    case EMainWindowAction::NewScene:
        FSceneDialogs::New(Editor);
        break;
    case EMainWindowAction::OpenScene:
        FSceneDialogs::Open(Editor, Item.Value);
        break;
    case EMainWindowAction::ShowOpenScene:
        FSceneDialogs::ShowOpen(Editor);
        break;
    case EMainWindowAction::SaveAll:
        FSceneDialogs::SaveAll(Editor);
        break;
    case EMainWindowAction::SaveSceneAs:
        FSceneDialogs::ShowSaveAs(Editor);
        break;
    case EMainWindowAction::FocusPanel:
        Editor.GetApplication().GetUI().FocusPanel(Item.Value);
        break;
    case EMainWindowAction::SetConfiguration:
        FEditorBuilds::SetConfiguration(Editor, Item.Value);
        break;
    case EMainWindowAction::OpenDocument:
        if (const TResult<void> Opened = FPlatformShell::OpenFile(FPath::Combine(ENGINE_DIRECTORY, Item.Value)); Opened.IsError())
        {
            return {.Message = Opened.GetError().Message, .Kind = EUINotify::Warning};
        }
        break;
    case EMainWindowAction::ShowAbout:
        Editor.GetMainWindowData().bOpenAbout = true;
        break;
    }
    return {};
}

FPlayControlsView FMainWindow::GetPlayControls(MEditor& Editor)
{
    const bool bPlaying = Editor.IsPlaying();
    const bool bPaused = Editor.IsPaused();
    const FStringView PlayTip = "Play the game in the viewport, in a world of its own (Alt P)";
    const FStringView PauseOnTip = "Pause the game";
    const FStringView PauseOffTip = "Let the game run again";
    return {
        .PlayLabel = FString(bPlaying && !bPaused ? FStringView("Pause") : (bPaused ? FStringView("Resume") : FStringView("Play"))),
        .PlayIcon = bPlaying && !bPaused ? EUIIcon::Pause : EUIIcon::Play,
        .PlayTone = bPlaying ? EUITone::Warning : EUITone::Ok,
        .PlayTooltip = FString(bPlaying ? (bPaused ? PauseOffTip : PauseOnTip) : PlayTip),
        .bCanStep = Editor.GetCommands().CanRun("play.step"),
        .bCanStop = Editor.GetCommands().CanRun("play.stop"),
        .bPlaying = bPlaying,
    };
}

void FMainWindow::PressPlay(MEditor& Editor)
{
    Editor.RunCommand(Editor.IsPlaying() ? "play.pause" : "play.start");
}

FToolbarView FMainWindow::GetToolbar(MEditor& Editor)
{
    const int32 Unsaved = Editor.GetActiveFile().GetUnsavedCount();
    const bool bBuilding = FEditorBuilds::IsBuilding(Editor);
    return {
        .SaveLabel = Unsaved > 0 ? FString::Format("Save {}", Unsaved) : FString("Save"),
        .bCanSave = Unsaved > 0,
        .SaveTooltip = Unsaved > 0 ? FString::Format("Save {}: {} changed (Ctrl S)", Editor.GetActiveFile().GetName(),
                                         FString::FormatCount(Unsaved, "object", "objects"))
                                   : FString::Format("{} is saved", Editor.GetActiveFile().GetName()),
        .Configuration = FString::Format("{}  {}", FEditorBuilds::GetConfiguration(Editor), SUI::IconText(EUIIcon::ChevronDown)),
        .BuildLabel = FString(bBuilding ? FStringView("Cancel Build") : FStringView("Build & Run")),
        .bBuilding = bBuilding,
        .BuildTooltip = bBuilding ? FString("Stop the running build")
                                  : FString::Format("Build the game ({}) and start it in its own window (Ctrl B)",
                                        FEditorBuilds::GetConfiguration(Editor)),
    };
}

void FMainWindow::PressBuild(MEditor& Editor)
{
    const bool bBuilding = FEditorBuilds::IsBuilding(Editor);
    Editor.RunCommand(bBuilding ? "build.cancel" : "build.run");
}

FStatusBarView FMainWindow::GetStatusBar(MEditor& Editor)
{
    // What the editor does now, in a chip of its color
    FStatusBarView View{.State = FString("Ready"), .StateTone = EUITone::Accent};
    if (const MProjectBuildTask* const Build = FEditorBuilds::GetTask(Editor); Build != nullptr && Build->IsBuilding())
    {
        View.State = "Building";
    }
    else if (Build != nullptr && Build->GetState() == EBuildState::Failed)
    {
        View.State = "Build failed";
        View.StateTone = EUITone::Error;
    }
    else if (Editor.IsPlaying())
    {
        View.State = Editor.IsPaused() ? "Paused" : "Playing";
        View.StateTone = EUITone::Warning;
    }

    // The scene and its entities; its settings object is not one of the entities people placed
    const int32 Entities = Editor.GetTransactions().GetWorld().GetEntityCount() - (Editor.GetActiveFile().GetSettings().IsValid() ? 1 : 0);
    View.Scene = FString::Format("{} \xC2\xB7 {}", Editor.GetActiveFile().GetName(), FString::FormatCount(Entities, "entity", "entities"));
    View.BuildText = GetBuildText();

    // The branch is found once
    FMainWindowData& Data = Editor.GetMainWindowData();
    if (!Data.bBranchFound)
    {
        Data.Branch = FProjects::FindSourceBranch(
            FPath::GetDirectory(FPath::Normalize(Editor.GetApplication().GetAssetRegistry().GetContentDirectory())));
        Data.bBranchFound = true;
    }
    View.Branch = Data.Branch;
    return View;
}

FString FMainWindow::GetBuildText()
{
#if ENGINE_BUILD_DEBUG
    static constexpr FStringView Configuration = "Debug";
#elif ENGINE_BUILD_SHIPPING
    static constexpr FStringView Configuration = "Shipping";
#else
    static constexpr FStringView Configuration = "Development";
#endif
#if defined(__clang__)
    return FString::Format("{} \xC2\xB7 Clang {}.{}", Configuration, __clang_major__, __clang_minor__);
#elif defined(__GNUC__)
    return FString::Format("{} \xC2\xB7 GCC {}.{}", Configuration, __GNUC__, __GNUC_MINOR__);
#else
    return FString(Configuration);
#endif
}

void FMainWindow::ShowBuildFailed(MEditor& Editor)
{
    Editor.GetMainWindowData().bOpenBuildFailed = true;
}

FStringView FMainWindow::TakeDialogToOpen(MEditor& Editor)
{
    FMainWindowData& Data = Editor.GetMainWindowData();
    if (Data.bOpenBuildFailed)
    {
        Data.bOpenBuildFailed = false;
        return BuildFailedId;
    }
    if (Data.bOpenAbout)
    {
        Data.bOpenAbout = false;
        return AboutId;
    }
    return {};
}

FBuildFailedView FMainWindow::GetBuildFailed(MEditor& Editor)
{
    const TArray<FString>& Errors = FEditorBuilds::GetErrors(Editor);
    FBuildFailedView View;
    View.Summary = FString::Format(
        "Build & Run stopped: {} in {} ({}). Play in the editor still runs the game this editor was built with.",
        FString::FormatCount(Errors.Num(), "error", "errors"), Editor.GetProjectName(), FEditorBuilds::GetConfiguration(Editor));
    for (int32 Index = 0; Index < Errors.Num() && Index < 6; ++Index)
    {
        View.Errors.Add(Errors[Index]);
    }
    return View;
}

FAboutView FMainWindow::GetAbout(MEditor& Editor)
{
    return {.Version = FString::Format("Version 0.1 \xC2\xB7 {}", GetBuildText()),
        .Project = FString(Editor.GetProjectName()),
        .EngineFolder = FString(ENGINE_DIRECTORY)};
}

FMenuItem FMainWindow::Action(
    FStringView Label, EMainWindowAction Action, FStringView Value, bool bEnabled, bool bChecked, FStringView Shortcut)
{
    FMenuItem Item = FMenus::Action(Label, Action, bChecked, bEnabled, Value);
    Item.Shortcut = FString(Shortcut);
    return Item;
}

TArray<FMenuItem> FMainWindow::BuildFileMenu(MEditor& Editor)
{
    TArray<FMenuItem> Items;
    MSceneDocument& Scene = Editor.GetActiveFile();
    const bool bCanEdit = !Editor.IsPlaying();
    Items.Add(Action("New Scene", EMainWindowAction::NewScene, {}, bCanEdit));
    Items.Add(FMenus::SubmenuBegin("Open Scene", bCanEdit));
    const TArray<FString> Scenes = Scene.ListScenes();
    for (const FString& Reference : Scenes)
    {
        Items.Add(Action(Reference, EMainWindowAction::OpenScene, Reference, true, Reference == Scene.GetReference()));
    }
    if (Scenes.IsEmpty())
    {
        Items.Add(FMenus::Unavailable("No scenes yet", "Save the open scene with Save Scene as"));
    }
    Items.Add(FMenus::Separator());
    Items.Add(Action("Open Scene\xE2\x80\xA6", EMainWindowAction::ShowOpenScene, {}, true, false, "Ctrl O"));
    Items.Add(FMenus::SubmenuEnd());
    Items.Add(Action("Save All", EMainWindowAction::SaveAll, {}, true, false, "Ctrl S"));
    Items.Add(Action("Save Scene as\xE2\x80\xA6", EMainWindowAction::SaveSceneAs, {}, bCanEdit));
    Items.Add(FMenus::Command(Editor, "scene.setStartup"));
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "file.quit"));
    return Items;
}

TArray<FMenuItem> FMainWindow::BuildEditMenu(MEditor& Editor)
{
    TArray<FMenuItem> Items;
    const MTransactions& Transactions = Editor.GetTransactions();
    Items.Add(FMenus::Command(Editor, "edit.undo", {},
        Transactions.CanUndo() ? FString::Format("Undo {}", Transactions.GetInfo(Transactions.GetDoneCount() - 1).Title)
                               : FString("Undo")));
    Items.Add(FMenus::Command(Editor, "edit.redo", {},
        Transactions.CanRedo() ? FString::Format("Redo {}", Transactions.GetInfo(Transactions.GetDoneCount()).Title)
                               : FString("Redo")));
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "edit.copy", {}, "Copy"));
    Items.Add(FMenus::Command(Editor, "edit.paste", {}, "Paste"));
    Items.Add(FMenus::Command(Editor, "entity.duplicate", {}, "Duplicate"));
    Items.Add(FMenus::Command(Editor, "entity.delete", {}, "Delete"));
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "palette.open", {}, "Run a Command\xE2\x80\xA6"));
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "settings.open", MCommandArguments().Set("section", "General"), "Project Settings\xE2\x80\xA6"));
    Items.Add(FMenus::Command(Editor, "settings.open", MCommandArguments().Set("section", "Appearance"), "Editor Preferences\xE2\x80\xA6"));
    Items.Add(Action("History", EMainWindowAction::FocusPanel, FHistory::PanelId));
    return Items;
}

TArray<FMenuItem> FMainWindow::BuildEntityMenu(MEditor& Editor)
{
    TArray<FMenuItem> Items;
    Items.Add(FMenus::Command(Editor, "entity.create"));
    Items.Add(FMenus::Command(Editor, "entity.duplicate"));
    Items.Add(FMenus::Command(Editor, "entity.delete"));
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "component.add"));
    Items.Add(FMenus::Command(Editor, "component.remove"));
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::BrowseToAsset(Editor, Editor.GetSelection()));
    return Items;
}

TArray<FMenuItem> FMainWindow::BuildBuildMenu(MEditor& Editor)
{
    TArray<FMenuItem> Items;
    Items.Add(FMenus::Command(Editor, "build.run"));
    Items.Add(FMenus::Command(Editor, "build.build"));
    Items.Add(FMenus::Command(Editor, "build.cancel"));
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "editor.rebuildRestart"));
    Items.Add(FMenus::Command(Editor, "editor.restart"));
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Section("Configuration"));
    Items.Append(FMainWindow::BuildConfigurationItems(Editor));
    return Items;
}

TArray<FMenuItem> FMainWindow::BuildToolsMenu(MEditor& Editor)
{
    TArray<FMenuItem> Items;
    Items.Add(FMenus::Command(Editor, "palette.open", {}, "Run a Command\xE2\x80\xA6"));
    static constexpr FStringView Panels[] = {FHistory::PanelId, "Debug.Insights", "Debug.ConsoleVariables", "Debug.Input"};
    for (const FStringView Panel : Panels)
    {
        if (const FUIPanelDesc* const Desc = Editor.GetApplication().GetUI().GetPanels().FindDesc(Panel))
        {
            Items.Add(Action(Desc->Title, EMainWindowAction::FocusPanel, Panel));
        }
    }
    return Items;
}

TArray<FMenuItem> FMainWindow::BuildHelpMenu(MEditor& Editor)
{
    TArray<FMenuItem> Items;
    Items.Add(Action("Documentation", EMainWindowAction::OpenDocument, "Docs/README.md"));
    Items.Add(Action("Getting Started", EMainWindowAction::OpenDocument, "Docs/Guides/01-GettingStarted.md"));
    Items.Add(FMenus::Command(Editor, "palette.open", {}, "Keyboard Shortcuts"));
    Items.Add(FMenus::Separator());
    Items.Add(Action("About Moon", EMainWindowAction::ShowAbout));
    return Items;
}
