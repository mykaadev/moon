#include "MainWindow/Library/FMainWindow.h"

#include "Application/FApplicationPanels.h"
#include "Application/MApplication.h"
#include "AssetViewerPanel/Library/FAssetViewer.h"
#include "Assets/MAssetRegistry.h"
#include "Builds/Library/FEditorBuilds.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommandArguments.h"
#include "Common/Library/FAssetPlacement.h"
#include "Components/Data/Components.h"
#include "ContentBrowserPanel/Library/FContentBrowser.h"
#include "DetailsPanel/Library/FDetails.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "HistoryPanel/Library/FHistory.h"
#include "MEditor.h"
#include "Menus/FEditorMenus.h"
#include "OutlinerPanel/Library/FOutliner.h"
#include "Panels/FEditorPanels.h"
#include "Platform/Library/FPlatformShell.h"
#include "PrefabInstancesPanel/Library/FPrefabInstances.h"
#include "ProblemsPanel/Library/FProblems.h"
#include "ProjectBuild/MProjectBuildTask.h"
#include "ProjectSettingsPanel/Library/FProjectSettings.h"
#include "Projects/Library/FProjects.h"
#include "SceneDialogs/Library/FSceneDialogs.h"
#include "SceneEditing/MSceneDocument.h"
#include "Transactions/MTransactions.h"
#include "UI/MUIContext.h"
#include "UI/MUIPanelRegistry.h"
#include "UI/Widgets/SUI.h"
#include "ViewportPanel/Library/FViewport.h"

/** The panels people work in, after the Content Browser in the Window menu */
static constexpr FName WorkPanels[] = {FEditorPanels::Outliner, FEditorPanels::Details, FApplicationPanels::Output, FEditorPanels::Problems};

/** The engine's debug tools, first in Window, Debug */
static constexpr FName DebugPanels[] = {FApplicationPanels::Stats, FApplicationPanels::Insights, FApplicationPanels::ConsoleVariables, FApplicationPanels::Input};

/** The editor's panels that other places open: the view, the scene list, the history, the asset viewer */
static constexpr FName UnlistedPanels[] = {FEditorPanels::Viewport, FEditorPanels::Scenes, FEditorPanels::History,
    FEditorPanels::PrefabInstances, FEditorPanels::AssetViewer, FEditorPanels::ProjectSettings};

TArray<FMenuItem> FMainWindow::BuildMenu(MEditor& Editor, EMainMenu Menu)
{
    // The menu's own items, then those that modules add at its extension point, such as MainMenu.Entity
    TArray<FMenuItem> Items;
    FStringView Point;
    switch (Menu)
    {
    case EMainMenu::File:
        Items = BuildFileMenu(Editor);
        Point = FEditorMenus::MainFile.GetText();
        break;
    case EMainMenu::Edit:
        Items = BuildEditMenu(Editor);
        Point = FEditorMenus::MainEdit.GetText();
        break;
    case EMainMenu::Entity:
        Items = BuildEntityMenu(Editor);
        Point = FEditorMenus::MainEntity.GetText();
        break;
    case EMainMenu::Window:
        Items = BuildWindowMenu(Editor);
        Point = FEditorMenus::MainWindow.GetText();
        break;
    case EMainMenu::Build:
        Items = BuildBuildMenu(Editor);
        Point = FEditorMenus::MainBuild.GetText();
        break;
    case EMainMenu::Help:
        Items = BuildHelpMenu();
        Point = FEditorMenus::MainHelp.GetText();
        break;
    }
    FMenus::AddExtensions(Items, Editor, Point);
    return Items;
}

TResult<TArray<FMenuItem>> FMainWindow::BuildMenuByName(MEditor& Editor, FStringView Name)
{
    static constexpr FStringView Names[] = {"File", "Edit", "Entity", "Window", "Build", "Help"};
    static constexpr EMainMenu Menus[] = {
        EMainMenu::File, EMainMenu::Edit, EMainMenu::Entity, EMainMenu::Window, EMainMenu::Build, EMainMenu::Help};
    int32 Index = 0;
    for (const FStringView Each : Names)
    {
        if (Each.Equals(Name, ECaseSensitivity::Insensitive))
        {
            return BuildMenu(Editor, Menus[Index]);
        }
        ++Index;
    }
    if (Name.Equals("Play", ECaseSensitivity::Insensitive))
    {
        return BuildPlayOptions(Editor);
    }
    return MakeError("No menu is named '{}'. The menus are File, Edit, Entity, Window, Help, Build and Play.", Name);
}

TArray<FMenuItem> FMainWindow::BuildPlayOptions(MEditor& Editor)
{
    TArray<FMenuItem> Items;
    Items.Add(FMenus::Command(Editor, "play.start"));
    // Alt P plays in the viewport, so the key shows on that item only
    FMenuItem FromHere = FMenus::Command(Editor, "play.start", MCommandArguments().Set("here", "true"), "Play from Here");
    FromHere.Shortcut.Clear();
    Items.Add(MoveTemp(FromHere));
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::SubmenuBegin("Time Scale"));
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
    Items.Add(FMenus::SubmenuEnd());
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
    case EMainWindowAction::ShowOpenScene:
        FSceneDialogs::ShowOpen(Editor);
        break;
    case EMainWindowAction::SaveAll:
        FSceneDialogs::SaveAll(Editor);
        break;
    case EMainWindowAction::FocusPanel:
        Editor.GetApplication().GetUI().FocusPanel(FName::FromRuntime(Item.Value));
        break;
    case EMainWindowAction::TogglePanel:
        if (MUIContext& UI = Editor.GetApplication().GetUI(); UI.IsPanelShown(FName::FromRuntime(Item.Value)))
        {
            UI.GetPanels().SetOpen(FName::FromRuntime(Item.Value), false);
        }
        else
        {
            UI.FocusPanel(FName::FromRuntime(Item.Value));
        }
        break;
    case EMainWindowAction::AddComponent:
        Editor.OpenAddComponentMenu();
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
    const FStringView PlayTip = "Play the game in the viewport, in a world of its own (Alt P)\nChanges made while it plays are gone when it stops";
    const FStringView PauseOnTip = "Pause the game\nChanges made while it plays are gone when it stops";
    const FStringView PauseOffTip = "Let the game run again\nChanges made while it plays are gone when it stops";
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
        .SaveLabel = Unsaved > 0 ? FString::Format("Save All {}", Unsaved) : FString("Save All"),
        .bCanSave = Unsaved > 0,
        .SaveTooltip = Unsaved > 0 ? FString::Format("Save All (Ctrl S)\n{} unsaved in {}",
                                         FString::FormatCount(Unsaved, "object", "objects"), Editor.GetActiveFile().GetName())
                                   : FString::Format("Save All (Ctrl S)\n{} is saved", Editor.GetActiveFile().GetName()),
        .Configuration = FString::Format("{}  {}", FEditorBuilds::GetConfiguration(Editor), SUI::IconText(EUIIcon::ChevronDown)),
        .BuildLabel = FString(bBuilding ? FStringView("Cancel Build") : FStringView("Build & Run")),
        .bBuilding = bBuilding,
        .BuildTooltip = bBuilding ? FString("Stop the running build")
                                  : FString::Format("Build & Run (Ctrl F5)\nBuilds the game ({}) and starts it in its own window",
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
            FPath::GetDirectory(FPath::Normalize(Editor.GetApplication().Get<MAssetRegistry>().GetContentDirectory())));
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
    const bool bCanEdit = !Editor.IsPlaying();
    Items.Add(Action("New Scene", EMainWindowAction::NewScene, {}, bCanEdit, false, "Ctrl N"));
    Items.Add(Action("Open Scene\xE2\x80\xA6", EMainWindowAction::ShowOpenScene, {}, bCanEdit, false, "Ctrl O"));
    Items.Add(FMenus::Separator());
    Items.Add(Action("Save All", EMainWindowAction::SaveAll, {}, true, false, "Ctrl S"));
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
    Items.Add(Action("Undo History\xE2\x80\xA6", EMainWindowAction::FocusPanel, FEditorPanels::History.GetText()));
    Items.Add(FMenus::Separator());
    const bool bSelected = Editor.GetSelection().IsValid();
    Items.Add(FMenus::ForSelection(FMenus::Command(Editor, "edit.copy"), bSelected));
    Items.Add(FMenus::Paste(Editor));
    Items.Add(FMenus::ForSelection(FMenus::Command(Editor, "entity.duplicate"), bSelected));
    Items.Add(FMenus::ForSelection(FMenus::Command(Editor, "outliner.rename"), bSelected));
    Items.Add(FMenus::ForSelection(FMenus::Command(Editor, "entity.delete"), bSelected));
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "settings.open"));
    return Items;
}

TArray<FMenuItem> FMainWindow::BuildEntityMenu(MEditor& Editor)
{
    // Every item acts on the selected entity; with none, they say so
    TArray<FMenuItem> Items;
    const MEntity Entity = Editor.GetSelection();
    const bool bSelected = Entity.IsValid();
    const MCommandArguments OnEntity = MCommandArguments().Set("entity", bSelected ? FWorldCommands::GetReference(Entity) : FString());
    const bool bOne = bSelected && Editor.GetSelectedEntities().Num() == 1;
    FMenuItem AddComponent = Action("Add Component\xE2\x80\xA6", EMainWindowAction::AddComponent, {}, bOne && !Editor.IsPlaying());
    if (bSelected && !bOne)
    {
        AddComponent.Tooltip = "Select one entity.";
    }
    Items.Add(FMenus::ForSelection(MoveTemp(AddComponent), bSelected));
    Items.Add(FMenus::Separator());

    // An instance edits its prefab and can be unpacked
    FMenus::AddEditPrefab(Items, Editor, Entity);
    Items.Add(FMenus::BrowseToAsset(Editor, FAssetPlacement::FindAssetOf(Entity)));
    Items.Add(FMenus::ForSelection(FMenus::Command(Editor, "view.focus"), bSelected));
    Items.Add(FMenus::Separator());
    if (bSelected)
    {
        FMenus::AddPrefabItems(Items, Editor, Entity);
    }
    else
    {
        Items.Add(FMenus::ForSelection(FMenus::Command(Editor, "prefab.create", OnEntity), false));
    }
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::ForSelection(FMenus::Command(Editor, "view.snapToFloor"), bSelected));
    return Items;
}

TArray<FMenuItem> FMainWindow::BuildWindowMenu(MEditor& Editor)
{
    // The panels people work in, then the debug tools and the project's own panels
    const MUIPanelRegistry& Panels = Editor.GetApplication().GetUI().GetPanels();
    TArray<FMenuItem> Items;
    FMenuItem Content = FMenus::Command(Editor, "content.toggle");
    Content.bChecked = Panels.IsOpen(FEditorPanels::ContentBrowser);
    Items.Add(MoveTemp(Content));
    for (const FName Panel : WorkPanels)
    {
        AddPanelItem(Items, Editor, Panel);
    }
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::SubmenuBegin("Debug"));
    for (const FName Panel : DebugPanels)
    {
        AddPanelItem(Items, Editor, Panel);
    }
    for (const FUIPanel& Panel : Panels.GetPanels())
    {
        if (IsProjectPanel(Panel.Desc.Id))
        {
            AddPanelItem(Items, Editor, Panel.Desc.Id);
        }
    }
    Items.Add(FMenus::SubmenuEnd());
    return Items;
}

TArray<FMenuItem> FMainWindow::BuildBuildMenu(MEditor& Editor)
{
    TArray<FMenuItem> Items;
    Items.Add(FMenus::Command(Editor, "build.build"));
    if (FEditorBuilds::IsBuilding(Editor))
    {
        Items.Add(FMenus::Command(Editor, "build.cancel"));
    }
    Items.Add(FMenus::Separator());
    for (const FStringView Configuration : MProjectBuildTask::Configurations)
    {
        Items.Add(Action(Configuration, EMainWindowAction::SetConfiguration, Configuration, true,
            FEditorBuilds::GetConfiguration(Editor) == Configuration));
    }
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "editor.restart"));
    Items.Add(FMenus::Command(Editor, "editor.rebuildRestart"));
    return Items;
}

TArray<FMenuItem> FMainWindow::BuildHelpMenu()
{
    TArray<FMenuItem> Items;
    Items.Add(Action("Documentation", EMainWindowAction::OpenDocument, "Docs/README.md"));
    Items.Add(Action("About Moon", EMainWindowAction::ShowAbout));
    return Items;
}

void FMainWindow::AddPanelItem(TArray<FMenuItem>& Items, MEditor& Editor, FName Panel)
{
    const MUIPanelRegistry& Panels = Editor.GetApplication().GetUI().GetPanels();
    if (const FUIPanelDesc* const Desc = Panels.FindDesc(Panel))
    {
        Items.Add(Action(Desc->Title, EMainWindowAction::TogglePanel, Panel.GetText(), true, Panels.IsOpen(Panel)));
    }
}

bool FMainWindow::IsProjectPanel(FName Panel)
{
    // Every panel of the editor and the engine has its own place in the menu, or none
    if (Panel == FEditorPanels::ContentBrowser)
    {
        return false;
    }
    for (const TArrayView<const FName> Known : {TArrayView<const FName>(WorkPanels), TArrayView<const FName>(DebugPanels), TArrayView<const FName>(UnlistedPanels)})
    {
        for (const FName Id : Known)
        {
            if (Id == Panel)
            {
                return false;
            }
        }
    }
    return true;
}
