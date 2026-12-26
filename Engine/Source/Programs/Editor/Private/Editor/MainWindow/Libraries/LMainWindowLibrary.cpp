#include "Editor/MainWindow/Libraries/LMainWindowLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Libraries/LBuildLibrary.h"
#include "Editor/AssetTabs/Tools/MAssetTabsTool.h"
#include "Editor/AssetViewerPanel/Libraries/LAssetViewerLibrary.h"
#include "Editor/Builds/Libraries/LEditorBuildsLibrary.h"
#include "Editor/Common/Libraries/LAssetPlacementLibrary.h"
#include "Editor/Common/Libraries/LSelectionCommandsLibrary.h"
#include "Editor/ContentBrowserPanel/Libraries/LContentBrowserLibrary.h"
#include "Editor/DetailsPanel/Libraries/LDetailsLibrary.h"
#include "Editor/HistoryPanel/Libraries/LHistoryLibrary.h"
#include "Editor/MainWindow/Tools/MMainWindowTool.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/OutlinerPanel/Libraries/LOutlinerLibrary.h"
#include "Editor/PrefabInstancesPanel/Libraries/LPrefabInstancesLibrary.h"
#include "Editor/ProblemsPanel/Libraries/LProblemsLibrary.h"
#include "Editor/ProjectSettingsPanel/Libraries/LProjectSettingsLibrary.h"
#include "Editor/SceneDialogs/Libraries/LSceneDialogsLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportLibrary.h"
#include "EditorFramework/Documents/Objects/MEditorDocument.h"
#include "EditorFramework/EditorSettings/Types/EditorSettingsTypes.h"
#include "EditorFramework/Menus/Types/FEditorMenus.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "Platform/Libraries/LPlatformShellLibrary.h"
#include "ProjectBuild/Objects/MProjectBuildTask.h"
#include "Projects/Libraries/LProjectsLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Registries/MUIPanelRegistry.h"

TArray<FMenuItem> LMainWindowLibrary::BuildMenu(MEditor& Editor, EMainMenu Menu)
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
    LMenusLibrary::AddExtensions(Items, Editor, Point);
    return Items;
}

TResult<TArray<FMenuItem>> LMainWindowLibrary::BuildMenuByName(MEditor& Editor, FStringView Name)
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

TArray<FMenuItem> LMainWindowLibrary::BuildPlayOptions(MEditor& Editor)
{
    TArray<FMenuItem> Items;
    Items.Add(LMenusLibrary::Command(Editor, "play.start"));
    // Alt P plays in the viewport, so the key shows on that item only
    FMenuItem FromHere = LMenusLibrary::Command(Editor, "play.start", FCommandArguments().SetArgument("here", "true"), "Play from Here");
    FromHere.Shortcut.Clear();
    Items.Add(MoveTemp(FromHere));
    Items.Add(LMenusLibrary::Command(Editor, "play.keep"));
    Items.Add(LMenusLibrary::Separator());
    Items.Add(LMenusLibrary::SubmenuBegin("Game Speed"));
    const float Current = Editor.GetTimeScale();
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

TResult<FString> LMainWindowLibrary::RunMenuItem(MEditor& Editor, const FMenuItem& Item)
{
    if (Item.Type != EMenuItemType::Action)
    {
        return LMenusLibrary::Run(Editor, Item);
    }
    switch (static_cast<EMainWindowAction>(Item.Action))
    {
    case EMainWindowAction::NewScene:
        (void)LSceneDialogsLibrary::New(Editor);
        break;
    case EMainWindowAction::ShowOpenScene:
        LSceneDialogsLibrary::ShowOpen(Editor);
        break;
    case EMainWindowAction::SaveAll:
        LSceneDialogsLibrary::SaveAll(Editor);
        break;
    case EMainWindowAction::ShowSaveAs:
        LSceneDialogsLibrary::ShowSaveAs(Editor);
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
        LEditorBuildsLibrary::SetConfiguration(Editor, Item.Value);
        break;
    case EMainWindowAction::OpenDocument:
        ENGINE_RETURN_IF_ERROR(LPlatformShellLibrary::OpenUrl(Item.Value));
        break;
    case EMainWindowAction::ShowAbout:
        GetData(Editor).bOpenAbout = true;
        break;
    }
    return FString();
}

FPlayControlsView LMainWindowLibrary::GetPlayControls(MEditor& Editor)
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

void LMainWindowLibrary::PressPlay(MEditor& Editor)
{
    Editor.RunCommand(Editor.IsPlaying() ? "play.pause" : "play.start");
}

FToolbarView LMainWindowLibrary::GetToolbar(MEditor& Editor)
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
    const bool bBuilding = LEditorBuildsLibrary::IsBuilding(Editor);
    FToolbarView View;
    View.SaveLabel = Unsaved > 0 ? FString::Format("Save All ({})", Unsaved) : FString("Save All");
    View.bCanSave = Unsaved > 0;
    View.SaveTooltip = Unsaved > 0 ? FString::Format("Save All (Ctrl S)\n{} unsaved in {}",
                                         FString::FormatCount(Unsaved, "object", "objects"), FString::Join(Where, ", "))
                                   : FString("Save All (Ctrl S)\nEverything is saved");
    View.Configuration = FString::Format("{}  {}", LEditorBuildsLibrary::GetConfiguration(Editor), LUILibrary::IconText(EUIIcon::ChevronDown));
    View.BuildLabel = FString(bBuilding ? FStringView("Cancel Build") : FStringView("Build & Run Game"));
    View.bBuilding = bBuilding;
    View.BuildTooltip = bBuilding ? FString("Stop the running build")
                                  : FString::Format("Build & Run Game (Ctrl F5)\nBuilds the game ({}), which can take minutes, then opens it in its own window.",
                                        LEditorBuildsLibrary::GetConfiguration(Editor));
    return View;
}

void LMainWindowLibrary::PressBuild(MEditor& Editor)
{
    const bool bBuilding = LEditorBuildsLibrary::IsBuilding(Editor);
    Editor.RunCommand(bBuilding ? "build.cancel" : "build.run");
}

FDocumentRowView LMainWindowLibrary::GetDocumentRow(MEditor& Editor)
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

void LMainWindowLibrary::ShowTab(MEditor& Editor, const FDocumentRowTab& Tab)
{
    if (Tab.Document != IndexNone)
    {
        LViewportLibrary::ActivateDocument(Editor, Tab.Document);
        Editor.GetApplication().GetUI().FocusPanel(FEditorPanels::Viewport);
        return;
    }
    Editor.GetApplication().GetUI().FocusPanel(Tab.Panel);
}

void LMainWindowLibrary::CloseTab(MEditor& Editor, const FDocumentRowTab& Tab)
{
    if (!Tab.bCanClose)
    {
        return;
    }
    if (Tab.Document != IndexNone)
    {
        (void)LSceneDialogsLibrary::CloseTab(Editor, Tab.Document);
        return;
    }
    Editor.GetApplication().GetUI().GetPanels().SetOpen(Tab.Panel, false);
}

void LMainWindowLibrary::CloseOtherTabs(MEditor& Editor, const FDocumentRowView& Row, int32 Kept)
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

void LMainWindowLibrary::UndockTab(MEditor& Editor, const FDocumentRowTab& Tab)
{
    if (Tab.Document == IndexNone)
    {
        MUIContext& UI = Editor.GetApplication().GetUI();
        UI.MovePanel(Tab.Panel, EUIDock::Floating);
        UI.FocusPanel(Tab.Panel);
    }
}

float LMainWindowLibrary::GetTabScroll(const MEditor& Editor)
{
    return GetData(Editor).TabScroll;
}

void LMainWindowLibrary::PressTab(MEditor& Editor, int32 Index)
{
    GetData(Editor).PressedTab = Index;
}

void LMainWindowLibrary::DragTab(MEditor& Editor, const FDocumentRowView& Row, bool bHeld, bool bOutside)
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

float LMainWindowLibrary::ScrollTabs(MEditor& Editor, TArrayView<const float> Widths, int32 Active, float Room, float Wheel)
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
        Data.TabScroll = LMathLibrary::Min(LMathLibrary::Max(Data.TabScroll, Left + Widths[Active] - Room), Left);
    }
    Data.TabScroll = LMathLibrary::Clamp(Data.TabScroll, 0.0f, LMathLibrary::Max(Total - Room, 0.0f));
    return LMathLibrary::Min(Total, Room);
}

FStatusBarView LMainWindowLibrary::GetStatusBar(MEditor& Editor)
{
    // What the editor does now, in a chip of its color
    FStatusBarView View;
    View.State = "Ready";
    View.StateTone = EUITone::Accent;
    if (const MProjectBuildTask* const Build = LEditorBuildsLibrary::GetTask(Editor); Build != nullptr && Build->IsBuilding())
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
        Data.Branch = LProjectsLibrary::FindSourceBranch(
            LPathLibrary::GetDirectory(LPathLibrary::Normalize(Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetContentDirectory())));
        Data.bBranchFound = true;
    }
    View.Branch = Data.Branch;
    return View;
}

FString LMainWindowLibrary::GetBuildText()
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

void LMainWindowLibrary::ShowBuildFailed(MEditor& Editor)
{
    GetData(Editor).bOpenBuildFailed = true;
}

FStringView LMainWindowLibrary::TakeDialogToOpen(MEditor& Editor)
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

FBuildFailedView LMainWindowLibrary::GetBuildFailed(MEditor& Editor)
{
    const TArray<FString>& Errors = LEditorBuildsLibrary::GetErrors(Editor);
    const MProjectBuildTask* const Task = LEditorBuildsLibrary::GetTask(Editor);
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

FAboutView LMainWindowLibrary::GetAbout(MEditor& Editor)
{
    FAboutView View;
    View.Version = FString::Format("Version {} \xC2\xB7 {}", ENGINE_VERSION_TEXT, GetBuildText());
    View.Project = FString(Editor.GetProjectName());
    View.EngineFolder = FString(ENGINE_DIRECTORY);
    return View;
}

FMenuItem LMainWindowLibrary::Action(
    FStringView Label, EMainWindowAction Action, FStringView Value, bool bEnabled, bool bChecked, FStringView Shortcut)
{
    FMenuItem Item = LMenusLibrary::Action(Label, Action, bChecked, bEnabled, Value);
    Item.Shortcut = FString(Shortcut);
    return Item;
}

TArray<FMenuItem> LMainWindowLibrary::BuildFileMenu(MEditor& Editor)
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

TArray<FMenuItem> LMainWindowLibrary::BuildEditMenu(MEditor& Editor)
{
    TArray<FMenuItem> Items;
    const MTransactions& Transactions = Editor.GetTransactions();
    Items.Add(LMenusLibrary::Command(Editor, "edit.undo", {},
        Transactions.CanUndo() ? FString::Format("Undo {}", Transactions.GetInfo(Transactions.GetDoneCount() - 1).Title)
                               : FString("Undo")));
    Items.Add(LMenusLibrary::Command(Editor, "edit.redo", {},
        Transactions.CanRedo() ? FString::Format("Redo {}", Transactions.GetInfo(Transactions.GetDoneCount()).Title)
                               : FString("Redo")));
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

TArray<FMenuItem> LMainWindowLibrary::BuildEntityMenu(MEditor& Editor)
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
    Items.Add(LMenusLibrary::BrowseToAsset(Editor, LAssetPlacementLibrary::FindAssetOf(Editor.GetApplication(), Entity)));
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

TArray<FMenuItem> LMainWindowLibrary::BuildWindowMenu(MEditor& Editor)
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
    Items.Add(LMenusLibrary::Separator());
    Items.Add(LMenusLibrary::SubmenuBegin(FUIPanelGroups::Debug.GetText()));
    for (const FUIPanel* Panel : Listed)
    {
        if (!Panel->Desc.bMainSection)
        {
            Items.Add(PanelItem(Editor, *Panel));
        }
    }
    Items.Add(LMenusLibrary::SubmenuEnd());
    return Items;
}

TArray<FMenuItem> LMainWindowLibrary::BuildBuildMenu(MEditor& Editor)
{
    TArray<FMenuItem> Items;
    Items.Add(LMenusLibrary::Command(Editor, "build.build"));
    Items.Add(LMenusLibrary::Command(Editor, "build.share"));
    if (LEditorBuildsLibrary::IsBuilding(Editor))
    {
        Items.Add(LMenusLibrary::Command(Editor, "build.cancel"));
    }
    Items.Add(LMenusLibrary::Separator());
    for (const FString& Configuration : LReflectionLibrary::GetEnum<EBuildConfiguration>().Names)
    {
        Items.Add(Action(Configuration, EMainWindowAction::SetConfiguration, Configuration, true,
            LEditorBuildsLibrary::GetConfiguration(Editor) == Configuration));
    }
    Items.Add(LMenusLibrary::Separator());
    Items.Add(LMenusLibrary::Command(Editor, "editor.restart"));
    Items.Add(LMenusLibrary::Command(Editor, "editor.rebuildRestart"));
    // A project without C++ gets its code here; one with C++ opens it here
    Items.Add(LMenusLibrary::Separator());
    Items.Add(LMenusLibrary::Command(Editor, LProjectsLibrary::HasCode(LPathLibrary::GetDirectory(Editor.GetProjectFile())) ? "editor.openCode" : "editor.addCode"));
    return Items;
}

TArray<FMenuItem> LMainWindowLibrary::BuildHelpMenu()
{
    TArray<FMenuItem> Items;
    Items.Add(Action("Open Documentation", EMainWindowAction::OpenDocument, FString(LBuildLibrary::DocumentationUrl)));
    Items.Last().Tooltip = "Open Documentation\nOpens the moon website in your browser.";
    Items.Add(Action("About Moon", EMainWindowAction::ShowAbout));
    return Items;
}

FMenuItem LMainWindowLibrary::PanelItem(MEditor& Editor, const FUIPanel& Panel)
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

FMainWindowData& LMainWindowLibrary::GetData(const MEditor& Editor)
{
    return Editor.GetTool<MMainWindowTool>().Data;
}
