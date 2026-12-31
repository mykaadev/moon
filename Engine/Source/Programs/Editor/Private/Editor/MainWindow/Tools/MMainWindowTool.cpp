#include "Editor/MainWindow/Tools/MMainWindowTool.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Libraries/LBuildLibrary.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Editor/AssetTabs/Tools/MAssetTabsTool.h"
#include "Editor/AssetViewerPanel/Libraries/LAssetViewerLibrary.h"
#include "Editor/Builds/Tools/MBuildsTool.h"
#include "Editor/Common/Libraries/LAssetPlacementLibrary.h"
#include "Editor/Common/Libraries/LSelectionCommandsLibrary.h"
#include "Editor/ContentBrowserPanel/Libraries/LContentBrowserLibrary.h"
#include "Editor/DetailsPanel/Libraries/LDetailsLibrary.h"
#include "Editor/HistoryPanel/Libraries/LHistoryLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/OutlinerPanel/Libraries/LOutlinerLibrary.h"
#include "Editor/PrefabInstancesPanel/Libraries/LPrefabInstancesLibrary.h"
#include "Editor/ProblemsPanel/Tools/MProblemsTool.h"
#include "Editor/ProjectSettingsPanel/Libraries/LProjectSettingsLibrary.h"
#include "Editor/SceneDialogs/Tools/MSceneDialogsTool.h"
#include "Editor/ViewportPanel/Libraries/LViewportLibrary.h"
#include "EditorFramework/Documents/Objects/MEditorDocument.h"
#include "EditorFramework/EditorSettings/Types/EditorSettingsTypes.h"
#include "EditorFramework/Menus/Types/FEditorMenus.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "Input/Types/FTouchSettings.h"
#include "Platform/Libraries/LPlatformShellLibrary.h"
#include "ProjectBuild/Objects/MProjectBuildTask.h"
#include "Projects/Libraries/LProjectsLibrary.h"
#include "UI/Libraries/LUILayoutsLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Registries/MUIPanelRegistry.h"
#include "World/Objects/MWorld.h"

MMainWindowTool::MMainWindowTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor), Toolbar(InEditor)
{
    RegisterCommands();
}

void MMainWindowTool::DrawOverlay()
{
    Toolbar.Draw();
}

TArray<FMenuItem> MMainWindowTool::BuildMenu(EMainMenu Menu)
{
    // The menu's own items, then those that modules add at its extension point
    TArray<FMenuItem> Items;
    FStringView Point;
    switch (Menu)
    {
    case EMainMenu::File:
        Items = BuildFileMenu();
        Point = FEditorMenus::MainFile.GetText();
        break;
    case EMainMenu::Edit:
        Items = BuildEditMenu();
        Point = FEditorMenus::MainEdit.GetText();
        break;
    case EMainMenu::Entity:
        Items = BuildEntityMenu();
        Point = FEditorMenus::MainEntity.GetText();
        break;
    case EMainMenu::Window:
        Items = BuildWindowMenu();
        Point = FEditorMenus::MainWindow.GetText();
        break;
    case EMainMenu::Build:
        Items = BuildBuildMenu();
        Point = FEditorMenus::MainBuild.GetText();
        break;
    case EMainMenu::Help:
        Items = BuildHelpMenu();
        Point = FEditorMenus::MainHelp.GetText();
        break;
    }
    LMenusLibrary::AddExtensions(Items, Editor, Point);
    return Items;
}

TResult<TArray<FMenuItem>> MMainWindowTool::BuildMenuByName(FStringView Name)
{
    static constexpr FStringView Names[] = {"File", "Edit", "Entity", "Window", "Build", "Help"};
    static constexpr EMainMenu Menus[] = {
        EMainMenu::File, EMainMenu::Edit, EMainMenu::Entity, EMainMenu::Window, EMainMenu::Build, EMainMenu::Help};
    int32 Index = 0;
    for (const FStringView Each : Names)
    {
        if (Each.Equals(Name, ECaseSensitivity::Insensitive))
        {
            return BuildMenu(Menus[Index]);
        }
        ++Index;
    }
    if (Name.Equals("Play", ECaseSensitivity::Insensitive))
    {
        return BuildPlayOptions();
    }
    return MakeError("No menu is named '{}'. The menus are File, Edit, Entity, Window, Help, Build and Play.", Name);
}

TArray<FMenuItem> MMainWindowTool::BuildPlayOptions()
{
    TArray<FMenuItem> Items;
    Items.Add(LMenusLibrary::Command(Editor, "play.start"));
    // Alt P plays in the viewport, so the key shows on that item only
    FMenuItem FromHere = LMenusLibrary::Command(Editor, "play.start", FCommandArguments().SetArgument("here", "true"), "Play from Here");
    FromHere.Shortcut.Clear();
    Items.Add(MoveTemp(FromHere));
    Items.Add(LMenusLibrary::Command(Editor, "play.keep"));
    Items.Add(LMenusLibrary::Separator());
    FMenuItem Touch = LMenusLibrary::Command(Editor, "play.touch");
    Touch.bChecked = Editor.GetApplication().GetSubsystem<MSettingRegistry>().GetSettings<FTouchSettings>().bMouseIsFinger;
    Items.Add(MoveTemp(Touch));
    Items.Add(LMenusLibrary::SubmenuBegin("Game Speed"));
    const float Current = Editor.GetPlay().GetTimeScale();
    for (const FStringView Scale : {"0.1", "0.25", "0.5", "1", "2"})
    {
        const TOptional<double> Parsed = FString(Scale).ToDouble();
        const float Value = Parsed.IsSet() ? static_cast<float>(Parsed.GetValue()) : 1.0f;
        FMenuItem Item = LMenusLibrary::Command(
            Editor, "play.timeScale", FCommandArguments().SetArgument("scale", Scale), FString::Format("{}\xC3\x97", Scale));
        Item.bChecked = LMathLibrary::Abs(Current - Value) < 0.001f;
        Items.Add(Item);
    }
    Items.Add(LMenusLibrary::SubmenuEnd());
    return Items;
}

TResult<FString> MMainWindowTool::RunMenuItem(const FMenuItem& Item)
{
    if (Item.Type != EMenuItemType::Action)
    {
        return LMenusLibrary::Run(Editor, Item);
    }
    switch (static_cast<EMainWindowAction>(Item.Action))
    {
    case EMainWindowAction::NewScene:
        (void)Editor.GetTool<MSceneDialogsTool>().New();
        break;
    case EMainWindowAction::ShowOpenScene:
        Editor.GetTool<MSceneDialogsTool>().ShowOpen();
        break;
    case EMainWindowAction::SaveAll:
        Editor.GetTool<MSceneDialogsTool>().SaveAll();
        break;
    case EMainWindowAction::ShowSaveAs:
        Editor.GetTool<MSceneDialogsTool>().ShowSaveAs();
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
        Editor.GetTool<MBuildsTool>().SetConfiguration(Item.Value);
        break;
    case EMainWindowAction::OpenDocument:
        ENGINE_RETURN_IF_ERROR(LPlatformShellLibrary::OpenUrl(Item.Value));
        break;
    case EMainWindowAction::ShowAbout:
        Data.bOpenAbout = true;
        break;
    }
    return FString();
}

FPlayControlsView MMainWindowTool::GetPlayControls()
{
    const bool bPlaying = Editor.IsPlaying();
    const bool bPaused = Editor.GetPlay().IsPaused();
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
    View.bEjected = Editor.GetPlay().IsEjected();
    View.bPlaying = bPlaying;
    return View;
}

void MMainWindowTool::PressPlay()
{
    Editor.RunCommand(Editor.IsPlaying() ? "play.pause" : "play.start");
}

FToolbarView MMainWindowTool::GetToolbar()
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
    const bool bBuilding = Editor.GetTool<MBuildsTool>().IsBuilding();
    FToolbarView View;
    View.SaveLabel = Unsaved > 0 ? FString::Format("Save All ({})", Unsaved) : FString("Save All");
    View.bCanSave = Unsaved > 0;
    View.SaveTooltip = Unsaved > 0 ? FString::Format("Save All (Ctrl S)\n{} unsaved in {}",
                                         FString::FormatCount(Unsaved, "object", "objects"), FString::Join(Where, ", "))
                                   : FString("Save All (Ctrl S)\nEverything is saved");
    View.Configuration = FString::Format("{}  {}", Editor.GetTool<MBuildsTool>().GetConfiguration(), LUILibrary::IconText(EUIIcon::ChevronDown));
    View.BuildLabel = FString(bBuilding ? FStringView("Cancel Build") : FStringView("Build & Run Game"));
    View.bBuilding = bBuilding;
    View.BuildTooltip = bBuilding ? FString("Stop the running build")
                                  : FString::Format("Build & Run Game (Ctrl F5)\nBuilds the game ({}), which can take minutes, then opens it in its own window.",
                                        Editor.GetTool<MBuildsTool>().GetConfiguration());
    return View;
}

void MMainWindowTool::PressBuild()
{
    const bool bBuilding = Editor.GetTool<MBuildsTool>().IsBuilding();
    Editor.RunCommand(bBuilding ? "build.cancel" : "build.run");
}

FDocumentRowView MMainWindowTool::GetDocumentRow()
{
    // The scene and its prefabs show in the viewport, which is in front when no other document is
    const MUIContext& UI = Editor.GetApplication().GetUI();
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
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
        Tab.Name = Panel->Desc.GetTabTitle();
        Tab.Icon = Panel->Desc.Icon;
        Tab.IconColor = Colors.TextMuted;
        Tab.bActive = Id == Front;
        Tab.bCanClose = Panel->Desc.bCanClose;
        Tab.Tooltip = Panel->Desc.GetTooltip ? Panel->Desc.GetTooltip() : Panel->Desc.Title;
        Tab.Panel = Id;
        const FAssetEntry* const Asset = AssetTabs != nullptr ? Registry.FindAsset(AssetTabs->FindAsset(Id)) : nullptr;
        if (const FAssetTypeDesc* const Type = Asset != nullptr ? Registry.GetAssetTypes().FindDesc(Asset->Type) : nullptr)
        {
            Tab.Name = MAssetRegistry::GetDisplayName(*Asset);
            Tab.Icon = Type->Icon;
            Tab.IconColor = LUIStylesLibrary::GetHueColor(LUILibrary::GetStyle(), Type->Hue);
            Tab.Tooltip = Registry.Describe(*Asset);
        }
        Row.Tabs.Add(MoveTemp(Tab));
    }
    return Row;
}

void MMainWindowTool::ShowTab(const FDocumentRowTab& Tab)
{
    if (Tab.Document != IndexNone)
    {
        LViewportLibrary::ActivateDocument(Editor, Tab.Document);
        Editor.GetApplication().GetUI().FocusPanel(FEditorPanels::Viewport);
        return;
    }
    Editor.GetApplication().GetUI().FocusPanel(Tab.Panel);
}

void MMainWindowTool::CloseTab(const FDocumentRowTab& Tab)
{
    if (!Tab.bCanClose)
    {
        return;
    }
    if (Tab.Document != IndexNone)
    {
        (void)Editor.GetTool<MSceneDialogsTool>().CloseTab(Tab.Document);
        return;
    }
    Editor.GetApplication().GetUI().GetPanels().SetOpen(Tab.Panel, false);
}

void MMainWindowTool::CloseOtherTabs(const FDocumentRowView& Row, int32 Kept)
{
    // From the end, so that closing a document leaves the indices before it as they are
    for (int32 Index = Row.Tabs.Num() - 1; Index >= 0; --Index)
    {
        if (Index != Kept)
        {
            CloseTab(Row.Tabs[Index]);
        }
    }
}

void MMainWindowTool::UndockTab(const FDocumentRowTab& Tab)
{
    if (Tab.Document == IndexNone)
    {
        MUIContext& UI = Editor.GetApplication().GetUI();
        UI.MovePanel(Tab.Panel, EUIDock::Floating);
        UI.FocusPanel(Tab.Panel);
    }
}

float MMainWindowTool::GetTabScroll() const
{
    return Data.TabScroll;
}

void MMainWindowTool::PressTab(int32 Index)
{
    Data.PressedTab = Index;
}

void MMainWindowTool::DragTab(const FDocumentRowView& Row, bool bHeld, bool bOutside)
{
    // A tab pressed and dragged down out of the row comes out into a window of its own
    int32& Pressed = Data.PressedTab;
    if (!bHeld)
    {
        Pressed = IndexNone;
        return;
    }
    if (bOutside && Row.Tabs.IsValidIndex(Pressed))
    {
        UndockTab(Row.Tabs[Pressed]);
        Pressed = IndexNone;
    }
}

float MMainWindowTool::ScrollTabs(TArrayView<const float> Widths, int32 Active, float Room, float Wheel)
{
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
        Data.TabScroll = LMathLibrary::Min(LMathLibrary::Max(Data.TabScroll, Left + Widths[Active] - Room), Left);
    }
    Data.TabScroll = LMathLibrary::Clamp(Data.TabScroll, 0.0f, LMathLibrary::Max(Total - Room, 0.0f));
    return LMathLibrary::Min(Total, Room);
}

FStatusBarView MMainWindowTool::GetStatusBar()
{
    // What the editor does now, in a chip of its color
    FStatusBarView View;
    View.State = "Ready";
    View.StateTone = EUITone::Accent;
    if (const MProjectBuildTask* const Build = Editor.GetTool<MBuildsTool>().GetTask(); Build != nullptr && Build->IsBuilding())
    {
        View.State = "Building";
    }
    else if (Editor.IsPlaying())
    {
        View.State = Editor.GetPlay().IsPaused() ? "Paused" : "Playing";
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
    if (!Data.bBranchFound)
    {
        Data.Branch = LProjectsLibrary::FindSourceBranch(
            LPathLibrary::GetDirectory(LPathLibrary::Normalize(Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetContentDirectory())));
        Data.bBranchFound = true;
    }
    View.Branch = Data.Branch;
    return View;
}

FString MMainWindowTool::GetBuildText()
{
#if ENGINE_BUILD_DEBUG
    static constexpr FStringView Configuration = "Debug";
#elif ENGINE_BUILD_SHIPPING
    static constexpr FStringView Configuration = "Shipping";
#else
    static constexpr FStringView Configuration = "Development";
#endif
    return FString::Format("{} \xC2\xB7 Clang {}.{}", Configuration, __clang_major__, __clang_minor__);
}

void MMainWindowTool::ShowBuildFailed()
{
    Data.bOpenBuildFailed = true;
}

FStringView MMainWindowTool::TakeDialogToOpen()
{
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

FBuildFailedView MMainWindowTool::GetBuildFailed()
{
    const TArray<FString>& Errors = Editor.GetTool<MBuildsTool>().GetErrors();
    const MProjectBuildTask* const Task = Editor.GetTool<MBuildsTool>().GetTask();
    const bool bShare = Task != nullptr && Task->GetTarget() == EBuildTarget::Share;
    FBuildFailedView View;
    View.Title = bShare ? "The game is not ready to share" : "The game does not compile";
    View.Summary = FString::Format("{} in {} ({}).{}", FString::FormatCount(Errors.Num(), "error", "errors"), Editor.GetProjectTitle(),
        Task != nullptr ? FStringView(Task->GetConfiguration()) : FStringView(),
        bShare ? "" : " Play in the editor still runs the game this editor was built with.");
    for (int32 Index = 0; Index < Errors.Num() && Index < 6; ++Index)
    {
        View.Errors.Add(Errors[Index]);
    }
    return View;
}

FAboutView MMainWindowTool::GetAbout()
{
    FAboutView View;
    View.Version = FString::Format("Version {} \xC2\xB7 {}", ENGINE_VERSION_TEXT, GetBuildText());
    View.Project = FString(Editor.GetProjectTitle());
    View.EngineFolder = FString(ENGINE_DIRECTORY);
    return View;
}

FMenuItem MMainWindowTool::Action(
    FStringView Label, EMainWindowAction Action, FStringView Value, bool bEnabled, bool bChecked, FStringView Shortcut)
{
    FMenuItem Item = LMenusLibrary::Action(Label, Action, bChecked, bEnabled, Value);
    Item.Shortcut = FString(Shortcut);
    return Item;
}

TArray<FMenuItem> MMainWindowTool::BuildFileMenu()
{
    TArray<FMenuItem> Items;
    const bool bCanEdit = !Editor.IsPlaying();
    Items.Add(Action("New Scene", EMainWindowAction::NewScene, {}, bCanEdit, false, "Ctrl N"));
    Items.Last().Tooltip = "Starts an empty scene. Undo history is cleared.";
    Items.Add(Action("Open Scene\xE2\x80\xA6", EMainWindowAction::ShowOpenScene, {}, bCanEdit, false, "Ctrl O"));
    Items.Last().Tooltip = "Replaces the open scene. Undo history is cleared.";
    Items.Add(LMenusLibrary::Separator());
    Items.Add(Action("Save All", EMainWindowAction::SaveAll, {}, true, false, "Ctrl S"));
    Items.Add(Action("Save Scene As\xE2\x80\xA6", EMainWindowAction::ShowSaveAs, {}, bCanEdit));
    Items.Add(LMenusLibrary::Separator());
    Items.Add(LMenusLibrary::Command(Editor, "scene.setStartup"));
    Items.Add(LMenusLibrary::Separator());
    Items.Add(LMenusLibrary::Command(Editor, "file.close"));
    Items.Add(LMenusLibrary::Command(Editor, "file.quit"));
    return Items;
}

TArray<FMenuItem> MMainWindowTool::BuildEditMenu()
{
    TArray<FMenuItem> Items;
    const MHistory& History = Editor.GetHistory();
    Items.Add(LMenusLibrary::Command(Editor, "edit.undo", {},
        History.CanUndo() ? FString::Format("Undo {}", History.GetInfo(History.GetDoneCount() - 1).Title) : FString("Undo")));
    Items.Add(LMenusLibrary::Command(Editor, "edit.redo", {},
        History.CanRedo() ? FString::Format("Redo {}", History.GetInfo(History.GetDoneCount()).Title) : FString("Redo")));
    Items.Add(LMenusLibrary::Command(Editor, "edit.history"));
    Items.Add(LMenusLibrary::Separator());
    const bool bSelected = Editor.GetSelection().IsValid();
    Items.Add(LMenusLibrary::ForSelection(LMenusLibrary::Command(Editor, "edit.cut"), bSelected));
    Items.Add(LMenusLibrary::ForSelection(LMenusLibrary::Command(Editor, "edit.copy"), bSelected));
    Items.Add(LMenusLibrary::Paste(Editor));
    Items.Add(LMenusLibrary::ForSelection(LMenusLibrary::Command(Editor, "entity.duplicate"), bSelected));
    Items.Add(LMenusLibrary::ForSelection(LMenusLibrary::Command(Editor, "outliner.rename"), bSelected));
    Items.Add(LMenusLibrary::ForSelection(LMenusLibrary::Command(Editor, "entity.delete"), bSelected));
    Items.Add(LMenusLibrary::Separator());
    LSelectionCommandsLibrary::AddSelectMenu(Items, Editor);
    Items.Add(LMenusLibrary::Separator());
    Items.Add(LMenusLibrary::Command(Editor, "settings.open"));
    return Items;
}

TArray<FMenuItem> MMainWindowTool::BuildEntityMenu()
{
    // Every item acts on the selected entity; with none, they say so
    TArray<FMenuItem> Items;
    const FEntity Entity = Editor.GetSelection();
    const bool bSelected = Entity.IsValid();
    const FCommandArguments OnEntity = FCommandArguments().SetArgument("entity", bSelected ? LWorldCommandsLibrary::GetReference(Entity) : FString());
    const bool bOne = bSelected && Editor.GetSelectedEntities().Num() == 1;
    FMenuItem AddComponent = Action("Add Component\xE2\x80\xA6", EMainWindowAction::AddComponent, {}, bOne && !Editor.IsPlaying());
    if (bSelected && !bOne)
    {
        AddComponent.Tooltip = "Select one entity.";
    }
    Items.Add(LMenusLibrary::ForSelection(MoveTemp(AddComponent), bSelected));
    Items.Add(LMenusLibrary::Separator());

    // An instance edits its prefab and can be unpacked
    LMenusLibrary::AddEditPrefab(Items, Editor, Entity);
    Items.Add(LMenusLibrary::BrowseToAsset(Editor, LAssetPlacementLibrary::FindAssetOf(Editor, Entity)));
    Items.Add(LMenusLibrary::ForSelection(LMenusLibrary::Command(Editor, "view.focus"), bSelected));
    Items.Add(LMenusLibrary::Separator());
    LSelectionCommandsLibrary::AddEntityItems(Items, Editor);
    Items.Add(LMenusLibrary::Separator());
    if (bSelected)
    {
        LMenusLibrary::AddPrefabItems(Items, Editor, Entity);
    }
    else
    {
        Items.Add(LMenusLibrary::ForSelection(LMenusLibrary::Command(Editor, "prefab.create", OnEntity), false));
    }
    Items.Add(LMenusLibrary::Separator());
    Items.Add(LMenusLibrary::ForSelection(LMenusLibrary::Command(Editor, "view.snapToFloor"), bSelected));
    return Items;
}

TArray<FMenuItem> MMainWindowTool::BuildWindowMenu()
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
            Items.Add(PanelItem(*Panel));
        }
    }
    Items.Add(LMenusLibrary::Separator());
    Items.Add(LMenusLibrary::SubmenuBegin(FUIPanelGroups::Debug.GetText()));
    for (const FUIPanel* Panel : Listed)
    {
        if (!Panel->Desc.bMainSection)
        {
            Items.Add(PanelItem(*Panel));
        }
    }
    Items.Add(LMenusLibrary::SubmenuEnd());
    return Items;
}

TArray<FMenuItem> MMainWindowTool::BuildBuildMenu()
{
    TArray<FMenuItem> Items;
    Items.Add(LMenusLibrary::Command(Editor, "build.build"));
    Items.Add(LMenusLibrary::Command(Editor, "build.share"));
    if (Editor.GetTool<MBuildsTool>().IsBuilding())
    {
        Items.Add(LMenusLibrary::Command(Editor, "build.cancel"));
    }
    Items.Add(LMenusLibrary::Separator());
    for (const FString& Configuration : LReflectionLibrary::GetEnum<EBuildConfiguration>().Names)
    {
        Items.Add(Action(Configuration, EMainWindowAction::SetConfiguration, Configuration, true,
            Editor.GetTool<MBuildsTool>().GetConfiguration() == Configuration));
    }
    Items.Add(LMenusLibrary::Separator());
    Items.Add(LMenusLibrary::Command(Editor, "editor.restart"));
    Items.Add(LMenusLibrary::Command(Editor, "editor.rebuildRestart"));
    // A project without C++ gets its code here; one with C++ opens it here
    Items.Add(LMenusLibrary::Separator());
    Items.Add(LMenusLibrary::Command(Editor, LProjectsLibrary::HasCode(LPathLibrary::GetDirectory(Editor.GetProjectFile())) ? "editor.openCode" : "editor.addCode"));
    return Items;
}

TArray<FMenuItem> MMainWindowTool::BuildHelpMenu()
{
    TArray<FMenuItem> Items;
    Items.Add(Action("Open Documentation", EMainWindowAction::OpenDocument, FString(LBuildLibrary::DocumentationUrl)));
    Items.Last().Tooltip = "Open Documentation\nOpens the moon website in your browser.";
    Items.Add(Action("About Moon", EMainWindowAction::ShowAbout));
    return Items;
}

FMenuItem MMainWindowTool::PanelItem(const FUIPanel& Panel)
{
    // A panel with a toggle command shows that command and its keys; any other shows its title
    if (!Panel.Desc.ToggleCommand.IsEmpty())
    {
        FMenuItem Item = LMenusLibrary::Command(Editor, Panel.Desc.ToggleCommand);
        Item.bChecked = Panel.bOpen;
        return Item;
    }
    return Action(Panel.Desc.Title, EMainWindowAction::TogglePanel, Panel.Desc.Id.GetText(), true, Panel.bOpen);
}

void MMainWindowTool::RegisterCommands()
{
    FCommandDesc PanelCommand("panel.show", "Show Panel");
    PanelCommand.Category = "View";
    PanelCommand.Description = "Opens a panel and brings it to the front; --dock puts it in a dock, such as Bottom, or Floating.";
    PanelCommand.Inputs.Add(FCommandInput::MakeRequired("panel", "panel id", ""));
    PanelCommand.Inputs.Add(FCommandInput::MakeOptional("dock", "dock", "Where it goes: Left, Right, RightTop, RightBottom, Bottom, Center or Floating"));
    PanelCommand.Run = [this](const FCommandArguments& Arguments)
    {
        return RunShowPanel(Arguments);
    };
    RegisterCommand(MoveTemp(PanelCommand));

    FCommandDesc LayoutCommand("layout.check", "Check Layout Presets");
    LayoutCommand.Category = "View";
    LayoutCommand.Description = "Fails when one of the editor's layout presets names a panel that no panel has; other "
                                "programs' presets are not checked.";
    LayoutCommand.bReadsOnly = true;
    LayoutCommand.Run = [this](const FCommandArguments&)
    {
        return RunCheckLayouts();
    };
    RegisterCommand(MoveTemp(LayoutCommand));
}

TResult<FCommandResult> MMainWindowTool::RunShowPanel(const FCommandArguments& Arguments)
{
    const FString& Id = Arguments.GetArgument("panel");
    MUIContext& UI = Editor.GetApplication().GetUI();
    if (UI.GetPanels().FindDesc(FName::FromRuntime(Id)) == nullptr)
    {
        return MakeError("No panel has the id '{}'. The Window menu lists the panels.", Id);
    }
    if (const FString* const DockName = Arguments.FindArgument("dock"); DockName != nullptr && !DockName->IsEmpty())
    {
        const TOptional<EUIDock> Dock = LUILayoutsLibrary::FindDock(*DockName);
        if (!Dock.IsSet())
        {
            return MakeError("'{}' is no dock. Write Left, Right, RightTop, RightBottom, Bottom, Center or Floating.", *DockName);
        }
        UI.MovePanel(FName::FromRuntime(Id), Dock.GetValue());
    }
    UI.FocusPanel(FName::FromRuntime(Id));
    return FCommandResult(FString::Format("Showed {}.", Id));
}

TResult<FCommandResult> MMainWindowTool::RunCheckLayouts()
{
    const MUIPanelRegistry& Panels = Editor.GetApplication().GetUI().GetPanels();
    const TArray<FString> Names = LUILayoutsLibrary::GetNames("");
    TArray<FString> Unknown;
    for (const FString& Name : Names)
    {
        const TResult<FUILayout> Layout = LUILayoutsLibrary::FindLayout(Name, "");
        ENGINE_RETURN_IF_ERROR(Layout);
        for (const FString& Id : LUILayoutsLibrary::GetPanelIds(Layout.GetValue()))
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
    return FCommandResult(
        FString::Format("Every panel that the presets {} name is registered.", FString::Join(Names, ", ")));
}
