#include "Editor/AssetTabs/Tools/MAssetTabsTool.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Audio/Types/FAudioAssetTypes.h"
#include "Authoring/Transactions/Objects/MHistory.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Editor/AssetViewerPanel/Widgets/WAssetViewerPanelWidget.h"
#include "Editor/CommandBar/Tools/MCommandBarTool.h"
#include "Editor/MaterialEditor/Libraries/LMaterialFilesLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/SceneDialogs/Tools/MSceneDialogsTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "UI/Objects/MUIContext.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Types/FWorldAssetTypes.h"

MAssetTabsTool::MAssetTabsTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    RegisterCommands();
}

MAssetTabsTool::~MAssetTabsTool() = default;

void MAssetTabsTool::RegisterCommands()
{
    FCommandDesc OpenCommand("asset.open", "Open");
    OpenCommand.Category = "Asset";
    OpenCommand.Description = "Opens an asset where it is edited: a scene in place of the open one, a prefab in a tab of "
                              "its own, and so anything else.";
    OpenCommand.Inputs.Add(FCommandInput::MakeRequired(
        "asset", "asset", "The asset's name, its path in Content such as Meshes/Rover, or its id"));
    OpenCommand.Inputs.Add(
        FCommandInput::MakeOptional("discard", "bool", "Leave the scene even with unsaved changes"));
    OpenCommand.Run = [this](const FCommandArguments& Arguments)
    {
        return RunOpenAsset(Arguments);
    };
    RegisterCommand(MoveTemp(OpenCommand));

    FCommandDesc View = FCommandDesc("asset.view", "View Asset");
    View.Category = "Asset";
    View.Description = "Opens an asset other than a scene or prefab in its own tab, or shows the tab when it is open: a mesh in a "
                       "world of its own, a texture's picture, a sound with Play, and what any asset holds and what uses it.";
    View.Inputs = {FCommandInput::MakeRequired(
        "asset", "asset", "The asset's name, its path in Content such as Meshes/Rover, or its id"),
        FCommandInput::MakeOptional("part", "text", "What to choose in it, such as the name of a widget of a screen")};
    View.Run = [this](const FCommandArguments& Arguments)
    {
        return Open(Arguments.GetArgument("asset"), Arguments.GetArgumentOr("part", ""));
    };
    RegisterCommand(MoveTemp(View));

    FCommandDesc Play = FCommandDesc("asset.play", "Play Sound");
    Play.Category = "Asset";
    Play.Description = "Plays the sound in the tab in front once, or the sound opened last, as its Play button does.";
    Play.Run = [this](const FCommandArguments&)
    {
        return RunPlay();
    };
    RegisterCommand(MoveTemp(Play));

    FCommandDesc Graph = FCommandDesc("material.makegraph", "Make Material Graph");
    Graph.Category = "Asset";
    Graph.Description = "Gives a solid material a material graph of its own beside it, which looks as the material did. The graph commands change it from there.";
    Graph.Inputs = {FCommandInput::MakeRequired("asset", "asset", "The material's name, its path in Content such as Materials/Wall, or its id")};
    Graph.Run = [this](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const TResult<FAssetEntry> Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().Resolve(Arguments.GetArgument("asset"), FAssetsAssetTypes::Material);
        ENGINE_RETURN_IF_ERROR(Entry);
        TResult<FString> Made = LMaterialFilesLibrary::MakeGraph(Editor, Entry->Id);
        ENGINE_RETURN_IF_ERROR(Made);
        return FCommandResult(Made.StealValue());
    };
    RegisterCommand(MoveTemp(Graph));
}

TResult<FCommandResult> MAssetTabsTool::RunOpenAsset(const FCommandArguments& Arguments)
{
    const TResult<FAssetEntry> Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().Resolve(Arguments.GetArgument("asset"));
    ENGINE_RETURN_IF_ERROR(Entry);
    const FString Id = Entry->Id.ToString();
    Editor.GetTool<MCommandBarTool>().NoteOpened(Entry->Id);
    if (Entry->Type != FWorldAssetTypes::Scene && Entry->Type != FWorldAssetTypes::Prefab)
    {
        return Editor.GetCommands().Run("asset.view", FCommandArguments().SetArgument("asset", Id), EChangeSource::Editor);
    }

    // Scenes and prefabs open where they are edited, which play cannot share
    if (Editor.IsPlaying())
    {
        return MakeError("Stop playing to open {}.", MAssetRegistry::GetDisplayName(*Entry));
    }
    if (Entry->Type == FWorldAssetTypes::Prefab)
    {
        return Editor.GetCommands().Run("prefab.edit", FCommandArguments().SetArgument("prefab", Id), EChangeSource::Editor);
    }
    if (Arguments.IsOn("discard"))
    {
        return Editor.GetCommands().Run(
            "scene.open", FCommandArguments().SetArgument("scene", Id).SetArgument("discard", "true"), EChangeSource::Editor);
    }
    ENGINE_RETURN_IF_ERROR(Editor.GetTool<MSceneDialogsTool>().Open(Id));

    // With a person there, a question about unsaved changes may show first
    return Editor.IsUnattended() ? FCommandResult(FString::Format("Opened {}.", MAssetRegistry::GetDisplayName(*Entry))) : FCommandResult();
}

void MAssetTabsTool::Update()
{
    MUIPanelRegistry& Registered = Editor.GetApplication().GetUI().GetPanels();
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    for (int32 Index = Tabs.Num() - 1; Index >= 0; --Index)
    {
        const FName Panel = Tabs[Index]->GetPanelId();
        if (Registered.IsOpen(Panel) && Registry.FindAsset(Tabs[Index]->GetAsset()) != nullptr)
        {
            Registered.SetTitle(Panel, Tabs[Index]->GetTitle());
            continue;
        }
        UnregisterPanel(Panel);

        // It may still save a change, which then goes to the scene's history, as its own ends here
        const TUniquePtr<WAssetViewerPanelWidget> Closed = MoveTemp(Tabs[Index]);
        Tabs.RemoveAt(Index);
    }

    // A panel that belongs to no tab, such as History, leaves the one before it in front
    if (const FUIPanel* const Panel = Registered.FindPanel(Editor.GetApplication().GetUI().FindFocusedPanel()))
    {
        const FAssetId Asset = FindAsset(Panel->Desc.Id);
        Front = Asset.IsValid() || Panel->Desc.bShowsScene || Panel->Desc.bSceneOnly ? Asset : Front;
    }
}

void MAssetTabsTool::Render(MRenderer& Renderer)
{
    for (const TUniquePtr<WAssetViewerPanelWidget>& Tab : Tabs)
    {
        Tab->Render(Renderer);
    }
}

TResult<FCommandResult> MAssetTabsTool::Open(FStringView Asset, FStringView Part)
{
    // Scenes and prefabs open where they are edited, so a name shared with one finds the other type
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    TArray<FName> Viewable;
    for (const FAssetTypeDesc* const Type : Registry.GetAssetTypes().GetSorted())
    {
        if (!LSceneLibrary::HoldsObjects(Type->Name))
        {
            Viewable.Add(Type->Name);
        }
    }
    const TResult<FAssetEntry> Found = Registry.Resolve(Asset, Viewable);
    ENGINE_RETURN_IF_ERROR(Found);
    const FString Name = MAssetRegistry::GetDisplayName(*Found);
    if (const FAssetEntry* const Table = Registry.FindTable(*Found))
    {
        // A row shows among the others of its table
        ENGINE_RETURN_IF_ERROR(Open(Table->Id.ToString(), Part.IsEmpty() ? Name.View() : Part));
        return FCommandResult(FString::Format("Showing {} in {}.", Name, MAssetRegistry::GetDisplayName(*Table)));
    }
    WAssetViewerPanelWidget* Tab = FindTab(Found->Id);
    const bool bWasOpen = Tab != nullptr;
    if (bWasOpen)
    {
        Editor.GetApplication().GetUI().FocusPanel(Tab->GetPanelId());
    }
    else
    {
        Tab = Tabs.Emplace(MakeUnique<WAssetViewerPanelWidget>(Editor, *Found)).Get();
        ShowNew(*Tab, *Found);
    }
    if (!Part.IsEmpty())
    {
        ENGINE_RETURN_IF_ERROR(Tab->Select(Part));
    }
    return FCommandResult(FString::Format("{} {}.", bWasOpen ? "Showing" : "Opened", Name));
}

WAssetViewerPanelWidget* MAssetTabsTool::FindTab(FAssetId Asset) const
{
    const TUniquePtr<WAssetViewerPanelWidget>* const Found = Tabs.FindByPredicate([Asset](const TUniquePtr<WAssetViewerPanelWidget>& Tab)
    {
        return Tab->GetAsset() == Asset;
    });
    return Found != nullptr ? Found->Get() : nullptr;
}

void MAssetTabsTool::ShowNew(WAssetViewerPanelWidget& Tab, const FAssetEntry& Entry)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    // Scripts and saved layouts name the tab by the asset's path without .asset
    const FString Content = Registry.GetContentPath(Entry);
    const FString Path = FString::Format("Asset.{}", LPathLibrary::Combine(LPathLibrary::GetDirectory(Content), LPathLibrary::GetBaseFileName(Content)));
    FUIPanelDesc Panel = FUIPanelDesc(Tab.GetPanelId(), Tab.GetTitle());
    Panel.OldIds = {FName::FromRuntime(Path)};
    Panel.bDocument = true;
    Panel.bListed = false;
    Panel.DefaultDock = EUIDock::Center;
    Panel.DefaultSize = FVector2(960.0f, 600.0f);
    Panel.Draw = [&Tab]()
    {
        Tab.Draw();
    };
    RegisterPanel(MoveTemp(Panel));
    Editor.GetApplication().GetUI().FocusPanel(Tab.GetPanelId());
}

void MAssetTabsTool::Close(FAssetId Asset)
{
    if (const WAssetViewerPanelWidget* const Tab = FindTab(Asset))
    {
        Editor.GetApplication().GetUI().GetPanels().SetOpen(Tab->GetPanelId(), false);
    }
}

FAssetId MAssetTabsTool::FindAsset(FName Panel) const
{
    for (const TUniquePtr<WAssetViewerPanelWidget>& Tab : Tabs)
    {
        if (Tab->GetPanelId() == Panel)
        {
            return Tab->GetAsset();
        }
    }
    return {};
}

TArray<FAssetId> MAssetTabsTool::GetOpen() const
{
    TArray<FAssetId> Open;
    for (const TUniquePtr<WAssetViewerPanelWidget>& Tab : Tabs)
    {
        Open.Add(Tab->GetAsset());
    }
    return Open;
}

FAssetId MAssetTabsTool::FindViewed() const
{
    const MUIContext& UI = Editor.GetApplication().GetUI();
    if (UI.IsPanelShown(FEditorPanels::Viewport))
    {
        return {};
    }
    for (const TUniquePtr<WAssetViewerPanelWidget>& Tab : Tabs)
    {
        if (UI.IsPanelInFront(Tab->GetPanelId()))
        {
            return Tab->GetAsset();
        }
    }
    return {};
}

FAssetId MAssetTabsTool::FindActive() const
{
    const WAssetViewerPanelWidget* const Tab = Front.IsValid() ? FindTab(Front) : nullptr;
    return Tab != nullptr && Editor.GetApplication().GetUI().IsPanelInFront(Tab->GetPanelId()) ? Front : FindViewed();
}

MHistory* MAssetTabsTool::FindHistory(FAssetId Asset) const
{
    if (!Asset.IsValid())
    {
        return nullptr;
    }
    WAssetViewerPanelWidget* const Own = FindTab(Asset);
    const FAssetId Active = FindActive();
    WAssetViewerPanelWidget* const Shown = Active.IsValid() ? FindTab(Active) : nullptr;
    WAssetViewerPanelWidget* const Tab = Shown != nullptr && Shown->Holds(Asset) ? Shown : Own;
    return Tab != nullptr ? &Tab->GetHistory() : nullptr;
}

TArray<MHistory*> MAssetTabsTool::GetHistories() const
{
    TArray<MHistory*> Histories;
    for (const TUniquePtr<WAssetViewerPanelWidget>& Tab : Tabs)
    {
        Histories.Add(&Tab->GetHistory());
    }
    return Histories;
}

TResult<FCommandResult> MAssetTabsTool::RunPlay()
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetId Active = FindActive();
    WAssetViewerPanelWidget* Found = nullptr;
    for (const TUniquePtr<WAssetViewerPanelWidget>& Tab : Tabs)
    {
        const FAssetEntry* const Entry = Registry.FindAsset(Tab->GetAsset());
        const bool bKeep = Found != nullptr && Found->GetAsset() == Active;
        if (Entry != nullptr && Entry->Type == FAudioAssetTypes::Sound && !bKeep)
        {
            Found = Tab.Get();
        }
    }
    if (Found == nullptr)
    {
        return MakeError("No sound is open: open one first, such as asset.view Sounds/Hit.");
    }
    ENGINE_RETURN_IF_ERROR(Found->Play());
    return FCommandResult(FString::Format("Playing {}.", MAssetRegistry::GetDisplayName(*Registry.FindAsset(Found->GetAsset()))));
}
