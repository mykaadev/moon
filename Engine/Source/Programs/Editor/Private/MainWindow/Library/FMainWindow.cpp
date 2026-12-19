#include "MainWindow/Library/FMainWindow.h"

#include "Application/MApplication.h"
#include "AssetViewerPanel/Library/FAssetViewer.h"
#include "Assets/MAssetRegistry.h"
#include "Builds/Library/FEditorBuilds.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommandArguments.h"
#include "Common/Library/FAssetPlacement.h"
#include "Common/Library/FSelectionCommands.h"
#include "Components/Data/Components.h"
#include "ContentBrowserPanel/Library/FContentBrowser.h"
#include "DetailsPanel/Library/FDetails.h"
#include "Documents/MEditorDocument.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "HistoryPanel/Library/FHistory.h"
#include "MEditor.h"
#include "MainWindow/MMainWindowTool.h"
#include "Menus/FEditorMenus.h"
#include "OutlinerPanel/Library/FOutliner.h"
#include "Panels/FEditorPanels.h"
#include "Misc/Library/FBuild.h"
#include "Platform/Library/FPlatformShell.h"
#include "PrefabInstancesPanel/Library/FPrefabInstances.h"
#include "ProblemsPanel/Library/FProblems.h"
#include "ProjectBuild/MProjectBuildTask.h"
#include "ProjectSettingsPanel/Library/FProjectSettings.h"
#include "Projects/Library/FProjects.h"
#include "AssetTabs/MAssetTabsTool.h"
#include "SceneDialogs/Library/FSceneDialogs.h"
#include "SceneEditing/MSceneDocument.h"
#include "Transactions/MTransactions.h"
#include "UI/MUIContext.h"
#include "UI/Library/FUIStyles.h"
#include "UI/MUIPanelRegistry.h"
#include "UI/Widgets/SUI.h"
#include "ViewportPanel/Library/FViewport.h"

TArray<FMenuItem> FMainWindow::BuildMenu(MEditor& Editor, EMainMenu Menu)
{
    // The menu's own items, then those that modules add at its extension point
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
    FMenuItem FromHere = FMenus::Command(Editor, "play.start", MCommandArguments().SetArgument("here", "true"), "Play from Here");
    FromHere.Shortcut.Clear();
    Items.Add(MoveTemp(FromHere));
    Items.Add(FMenus::Command(Editor, "play.keep"));
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::SubmenuBegin("Game Speed"));
    const float Current = Editor.GetTimeScale();
    for (const FStringView Scale : {"0.1", "0.25", "0.5", "1", "2"})
    {
        const TOptional<double> Parsed = FString(Scale).ToDouble();
        const float Value = Parsed.IsSet() ? static_cast<float>(Parsed.GetValue()) : 1.0f;
        FMenuItem Item = FMenus::Command(
            Editor, "play.timeScale", MCommandArguments().SetArgument("scale", Scale), FString::Format("{}\xC3\x97", Scale));
        Item.bChecked = FMath::Abs(Current - Value) < 0.001f;
        Items.Add(Item);
    }
    Items.Add(FMenus::SubmenuEnd());
    return Items;
}

TResult<FString> FMainWindow::RunMenuItem(MEditor& Editor, const FMenuItem& Item)
{
    if (Item.Type != EMenuItemType::Action)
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
    case EMainWindowAction::ShowSaveAs:
        FSceneDialogs::ShowSaveAs(Editor);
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
        ENGINE_RETURN_IF_ERROR(FPlatformShell::OpenUrl(Item.Value));
        break;
    case EMainWindowAction::ShowAbout:
        GetData(Editor).bOpenAbout = true;
        break;
    }
    return FString();
}

FPlayControlsView FMainWindow::GetPlayControls(MEditor& Editor)
{
    const bool bPlaying = Editor.IsPlaying();
    const bool bPaused = Editor.IsPaused();
    const FStringView PlayTip = "Play the game in the viewport, in a world of its own (Alt P)\nStop offers to keep the values you change by hand";
    const FStringView PauseOnTip = "Pause the game\nStop offers to keep the values you change by hand";
    const FStringView PauseOffTip = "Let the game run again\nStop offers to keep the values you change by hand";
    FPlayControlsView View;
    View.PlayLabel = FString(bPlaying && !bPaused ? FStringView("Pause") : (bPaused ? FStringView("Resume") : FStringView("Play")));
    View.PlayIcon = bPlaying && !bPaused ? EUIIcon::Pause : EUIIcon::Play;
    View.PlayTone = bPlaying ? EUITone::Warning : EUITone::Ok;
    View.PlayTooltip = FString(bPlaying ? (bPaused ? PauseOffTip : PauseOnTip) : PlayTip);
    View.bCanStep = Editor.GetCommands().CanRun("play.step");
    View.bCanStop = Editor.GetCommands().CanRun("play.stop");
    View.bEjected = Editor.IsEjected();
    View.bPlaying = bPlaying;
    return View;
}

void FMainWindow::PressPlay(MEditor& Editor)
{
    Editor.RunCommand(Editor.IsPlaying() ? "play.pause" : "play.start");
}

FToolbarView FMainWindow::GetToolbar(MEditor& Editor)
{
    // Save All saves every open document, so it counts them all
    int32 Unsaved = 0;
    TArray<FString> Where;
    for (MEditorDocument* const Document : Editor.GetDocuments())
    {
        if (const int32 Count = Document->GetFile().GetUnsavedCount(); Count > 0)
        {
            Unsaved += Count;
            Where.Add(Document->GetFile().GetName());
        }
    }
    const bool bBuilding = FEditorBuilds::IsBuilding(Editor);
    FToolbarView View;
    View.SaveLabel = Unsaved > 0 ? FString::Format("Save All ({})", Unsaved) : FString("Save All");
    View.bCanSave = Unsaved > 0;
    View.SaveTooltip = Unsaved > 0 ? FString::Format("Save All (Ctrl S)\n{} unsaved in {}",
                                         FString::FormatCount(Unsaved, "object", "objects"), FString::Join(Where, ", "))
                                   : FString("Save All (Ctrl S)\nEverything is saved");
    View.Configuration = FString::Format("{}  {}", FEditorBuilds::GetConfiguration(Editor), SUI::IconText(EUIIcon::ChevronDown));
    View.BuildLabel = FString(bBuilding ? FStringView("Cancel Build") : FStringView("Build & Run Game"));
    View.bBuilding = bBuilding;
    View.BuildTooltip = bBuilding ? FString("Stop the running build")
                                  : FString::Format("Build & Run Game (Ctrl F5)\nBuilds the game ({}), which can take minutes, then opens it in its own window.",
                                        FEditorBuilds::GetConfiguration(Editor));
    return View;
}

void FMainWindow::PressBuild(MEditor& Editor)
{
    const bool bBuilding = FEditorBuilds::IsBuilding(Editor);
    Editor.RunCommand(bBuilding ? "build.cancel" : "build.run");
}

FDocumentRowView FMainWindow::GetDocumentRow(MEditor& Editor)
{
    // The scene and its prefabs show in the viewport, which is in front when no other document is
    const MUIContext& UI = Editor.GetApplication().GetUI();
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FName Front = UI.GetFrontDocumentPanel();
    const bool bSceneInFront = Front.IsEmpty() || Front == FEditorPanels::Viewport;
    FDocumentRowView Row;
    Row.bCanOpenOther = !Editor.IsPlaying();
    const TArray<MEditorDocument*> Documents = Editor.GetDocuments();
    for (int32 Index = 0; Index < Documents.Num(); ++Index)
    {
        MSceneDocument& File = Documents[Index]->GetFile();
        const bool bPrefab = File.IsPrefab();
        const FAssetEntry* const Asset = Editor.FindDocumentAsset(File);
        FDocumentRowTab Tab;
        Tab.Name = File.GetName();
        Tab.Icon = bPrefab ? EUIIcon::Layers : EUIIcon::Map;
        Tab.IconColor = bPrefab ? Colors.Code : Colors.TypeScene;
        Tab.bActive = bSceneInFront && Index == Editor.GetActiveDocument();
        Tab.bUnsaved = File.GetUnsavedCount() > 0;
        Tab.bCanClose = bPrefab && !Editor.IsPlaying();
        Tab.Document = Index;
        if (bPrefab)
        {
            Tab.Tooltip = Asset != nullptr ? Editor.GetApplication().GetSubsystem<MAssetRegistry>().Describe(*Asset) : File.GetName();
        }
        else
        {
            Tab.Tooltip = Editor.IsPlaying() ? "The scene being played" : "The open scene; + opens another one";
        }
        Row.Tabs.Add(MoveTemp(Tab));
    }

    // Then every other panel in the documents' area
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const MAssetTabsTool* const AssetTabs = Editor.FindTool<MAssetTabsTool>();
    for (const FName Id : UI.GetDocumentPanels())
    {
        const FUIPanel* const Panel = UI.GetPanels().FindPanel(Id);
        if (Id == FEditorPanels::Viewport || Panel == nullptr)
        {
            continue;
        }
        FDocumentRowTab Tab;
        Tab.Name = Panel->Desc.Title;
        Tab.Icon = Panel->Desc.Icon;
        Tab.IconColor = Colors.TextMuted;
        Tab.bActive = Id == Front;
        Tab.bCanClose = Panel->Desc.bCanClose;
        Tab.Tooltip = Panel->Desc.Title;
        Tab.Panel = Id;
        const FAssetEntry* const Asset = AssetTabs != nullptr ? Registry.FindAsset(AssetTabs->FindAsset(Id)) : nullptr;
        if (const FAssetTypeDesc* const Type = Asset != nullptr ? Registry.GetAssetTypes().FindDesc(Asset->Type) : nullptr)
        {
            Tab.Name = MAssetRegistry::GetDisplayName(*Asset);
            Tab.Icon = Type->Icon;
            Tab.IconColor = FUIStyles::GetHueColor(SUI::GetStyle(), Type->Hue);
            Tab.Tooltip = Registry.Describe(*Asset);
        }
        Row.Tabs.Add(MoveTemp(Tab));
    }
    return Row;
}

void FMainWindow::ShowTab(MEditor& Editor, const FDocumentRowTab& Tab)
{
    if (Tab.Document != IndexNone)
    {
        FViewport::ActivateDocument(Editor, Tab.Document);
        Editor.GetApplication().GetUI().FocusPanel(FEditorPanels::Viewport);
        return;
    }
    Editor.GetApplication().GetUI().FocusPanel(Tab.Panel);
}

void FMainWindow::CloseTab(MEditor& Editor, const FDocumentRowTab& Tab)
{
    if (!Tab.bCanClose)
    {
        return;
    }
    if (Tab.Document != IndexNone)
    {
        FSceneDialogs::CloseTab(Editor, Tab.Document);
        return;
    }
    Editor.GetApplication().GetUI().GetPanels().SetOpen(Tab.Panel, false);
}

void FMainWindow::CloseOtherTabs(MEditor& Editor, const FDocumentRowView& Row, int32 Kept)
{
    // From the end, so that closing a document leaves the indices before it as they are
    for (int32 Index = Row.Tabs.Num() - 1; Index >= 0; --Index)
    {
        if (Index != Kept)
        {
            CloseTab(Editor, Row.Tabs[Index]);
        }
    }
}

void FMainWindow::UndockTab(MEditor& Editor, const FDocumentRowTab& Tab)
{
    if (Tab.Document == IndexNone)
    {
        MUIContext& UI = Editor.GetApplication().GetUI();
        UI.MovePanel(Tab.Panel, EUIDock::Floating);
        UI.FocusPanel(Tab.Panel);
    }
}

float FMainWindow::GetTabScroll(const MEditor& Editor)
{
    return GetData(Editor).TabScroll;
}

void FMainWindow::PressTab(MEditor& Editor, int32 Index)
{
    GetData(Editor).PressedTab = Index;
}

void FMainWindow::DragTab(MEditor& Editor, const FDocumentRowView& Row, bool bHeld, bool bOutside)
{
    // A tab pressed and dragged down out of the row comes out into a window of its own
    int32& Pressed = GetData(Editor).PressedTab;
    if (!bHeld)
    {
        Pressed = IndexNone;
        return;
    }
    if (bOutside && Row.Tabs.IsValidIndex(Pressed))
    {
        UndockTab(Editor, Row.Tabs[Pressed]);
        Pressed = IndexNone;
    }
}

float FMainWindow::ScrollTabs(MEditor& Editor, TArrayView<const float> Widths, int32 Active, float Room, float Wheel)
{
    FMainWindowData& Data = GetData(Editor);
    float Total = 0.0f;
    float Left = 0.0f;
    for (int32 Index = 0; Index < Widths.Num(); ++Index)
    {
        Left = Index == Active ? Total : Left;
        Total += Widths[Index];
    }

    // A change of the front tab or of the tabs' room brings the front tab into view
    FDocumentRowRest Rest;
    Rest.Active = Active;
    Rest.Room = Room;
    Data.TabScroll -= Wheel * TabWheelStep;
    if (Rest != Data.TabRest && Active >= 0 && Active < Widths.Num())
    {
        Data.TabRest = Rest;
        Data.TabScroll = FMath::Min(FMath::Max(Data.TabScroll, Left + Widths[Active] - Room), Left);
    }
    Data.TabScroll = FMath::Clamp(Data.TabScroll, 0.0f, FMath::Max(Total - Room, 0.0f));
    return FMath::Min(Total, Room);
}

FStatusBarView FMainWindow::GetStatusBar(MEditor& Editor)
{
    // What the editor does now, in a chip of its color
    FStatusBarView View;
    View.State = "Ready";
    View.StateTone = EUITone::Accent;
    if (const MProjectBuildTask* const Build = FEditorBuilds::GetTask(Editor); Build != nullptr && Build->IsBuilding())
    {
        View.State = "Building";
    }
    else if (Editor.IsPlaying())
    {
        View.State = Editor.IsPaused() ? "Paused" : "Playing";
        View.StateTone = EUITone::Warning;
    }
    else if (Build != nullptr && Build->GetState() == EBuildState::Failed)
    {
        View.State = "Build failed";
        View.StateTone = EUITone::Error;
    }

    // The scene and its entities; its settings object is not one of the entities people placed
    const int32 Entities = Editor.GetTransactions().GetWorld().GetEntityCount() - (Editor.GetActiveFile().GetSettings().IsValid() ? 1 : 0);
    View.Scene = FString::Format("{} \xC2\xB7 {}", Editor.GetActiveFile().GetName(), FString::FormatCount(Entities, "entity", "entities"));
    View.BuildText = GetBuildText();

    // The branch is found once
    FMainWindowData& Data = GetData(Editor);
    if (!Data.bBranchFound)
    {
        Data.Branch = FProjects::FindSourceBranch(
            FPath::GetDirectory(FPath::Normalize(Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetContentDirectory())));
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
    GetData(Editor).bOpenBuildFailed = true;
}

FStringView FMainWindow::TakeDialogToOpen(MEditor& Editor)
{
    FMainWindowData& Data = GetData(Editor);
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
    const MProjectBuildTask* const Task = FEditorBuilds::GetTask(Editor);
    const bool bShare = Task != nullptr && Task->GetTarget() == EBuildTarget::Share;
    FBuildFailedView View;
    View.Title = bShare ? "The game is not ready to share" : "The game does not compile";
    View.Summary = FString::Format("{} in {} ({}).{}", FString::FormatCount(Errors.Num(), "error", "errors"), Editor.GetProjectName(),
        Task != nullptr ? FStringView(Task->GetConfiguration()) : FStringView(),
        bShare ? "" : " Play in the editor still runs the game this editor was built with.");
    for (int32 Index = 0; Index < Errors.Num() && Index < 6; ++Index)
    {
        View.Errors.Add(Errors[Index]);
    }
    return View;
}

FAboutView FMainWindow::GetAbout(MEditor& Editor)
{
    FAboutView View;
    View.Version = FString::Format("Version 0.1 \xC2\xB7 {}", GetBuildText());
    View.Project = FString(Editor.GetProjectName());
    View.EngineFolder = FString(ENGINE_DIRECTORY);
    return View;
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
    Items.Last().Tooltip = "Starts an empty scene. Undo history is cleared.";
    Items.Add(Action("Open Scene\xE2\x80\xA6", EMainWindowAction::ShowOpenScene, {}, bCanEdit, false, "Ctrl O"));
    Items.Last().Tooltip = "Replaces the open scene. Undo history is cleared.";
    Items.Add(FMenus::Separator());
    Items.Add(Action("Save All", EMainWindowAction::SaveAll, {}, true, false, "Ctrl S"));
    Items.Add(Action("Save Scene As\xE2\x80\xA6", EMainWindowAction::ShowSaveAs, {}, bCanEdit));
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "scene.setStartup"));
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "file.close"));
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
    Items.Add(FMenus::Command(Editor, "edit.history"));
    Items.Add(FMenus::Separator());
    const bool bSelected = Editor.GetSelection().IsValid();
    Items.Add(FMenus::ForSelection(FMenus::Command(Editor, "edit.cut"), bSelected));
    Items.Add(FMenus::ForSelection(FMenus::Command(Editor, "edit.copy"), bSelected));
    Items.Add(FMenus::Paste(Editor));
    Items.Add(FMenus::ForSelection(FMenus::Command(Editor, "entity.duplicate"), bSelected));
    Items.Add(FMenus::ForSelection(FMenus::Command(Editor, "outliner.rename"), bSelected));
    Items.Add(FMenus::ForSelection(FMenus::Command(Editor, "entity.delete"), bSelected));
    Items.Add(FMenus::Separator());
    FSelectionCommands::AddSelectMenu(Items, Editor);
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
    const MCommandArguments OnEntity = MCommandArguments().SetArgument("entity", bSelected ? FWorldCommands::GetReference(Entity) : FString());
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
    FSelectionCommands::AddEntityItems(Items, Editor);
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
    // The listed panels by menu order: the main section first, every other under Debug
    TArray<const FUIPanel*> Listed;
    for (const FUIPanel& Panel : Editor.GetApplication().GetUI().GetPanels().GetPanels())
    {
        if (Panel.Desc.bListed)
        {
            Listed.Add(&Panel);
        }
    }
    Listed.StableSort([](const FUIPanel* Left, const FUIPanel* Right)
    {
        return Left->Desc.MenuOrder < Right->Desc.MenuOrder;
    });
    TArray<FMenuItem> Items;
    for (const FUIPanel* Panel : Listed)
    {
        if (Panel->Desc.bMainSection)
        {
            Items.Add(PanelItem(Editor, *Panel));
        }
    }
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::SubmenuBegin(FUIPanelGroups::Debug.GetText()));
    for (const FUIPanel* Panel : Listed)
    {
        if (!Panel->Desc.bMainSection)
        {
            Items.Add(PanelItem(Editor, *Panel));
        }
    }
    Items.Add(FMenus::SubmenuEnd());
    return Items;
}

TArray<FMenuItem> FMainWindow::BuildBuildMenu(MEditor& Editor)
{
    TArray<FMenuItem> Items;
    Items.Add(FMenus::Command(Editor, "build.build"));
    Items.Add(FMenus::Command(Editor, "build.share"));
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
    // A project without C++ gets its code here; one with C++ opens it here
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, FProjects::HasCode(FPath::GetDirectory(Editor.GetProjectFile())) ? "editor.openCode" : "editor.addCode"));
    return Items;
}

TArray<FMenuItem> FMainWindow::BuildHelpMenu()
{
    TArray<FMenuItem> Items;
    Items.Add(Action("Open Documentation", EMainWindowAction::OpenDocument, FString(FBuild::DocumentationUrl)));
    Items.Last().Tooltip = "Open Documentation\nOpens the moon website in your browser.";
    Items.Add(Action("About Moon", EMainWindowAction::ShowAbout));
    return Items;
}

FMenuItem FMainWindow::PanelItem(MEditor& Editor, const FUIPanel& Panel)
{
    // A panel with a toggle command shows that command and its keys; any other shows its title
    if (!Panel.Desc.ToggleCommand.IsEmpty())
    {
        FMenuItem Item = FMenus::Command(Editor, Panel.Desc.ToggleCommand);
        Item.bChecked = Panel.bOpen;
        return Item;
    }
    return Action(Panel.Desc.Title, EMainWindowAction::TogglePanel, Panel.Desc.Id.GetText(), true, Panel.bOpen);
}

FMainWindowData& FMainWindow::GetData(const MEditor& Editor)
{
    return Editor.GetTool<MMainWindowTool>().Data;
}
