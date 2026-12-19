#include "AssetTabs/MAssetTabsTool.h"

#include "Application/MApplication.h"
#include "AssetViewerPanel/UI/SAssetViewerPanel.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Audio/FAudioAssetTypes.h"
#include "Commands/MCommands.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Panels/FEditorPanels.h"
#include "Scenes/Library/FScene.h"
#include "UI/MUIContext.h"

MAssetTabsTool::MAssetTabsTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    RegisterCommands();
}

MAssetTabsTool::~MAssetTabsTool() = default;

void MAssetTabsTool::RegisterCommands()
{
    FCommandDesc View = FCommandDesc("asset.view", "View Asset");
    View.Category = "Asset";
    View.Description = "Opens an asset other than a scene or prefab in its own tab, or shows the tab when it is open: a mesh in a "
                       "world of its own, a texture's picture, a sound with Play, and what any asset holds and what uses it.";
    View.Inputs = {FCommandInput::MakeRequired(
        "asset", "asset", "The asset's name, its path in Content such as Meshes/Rover, or its id")};
    View.Run = [this](const MCommandArguments& Arguments)
    {
        return Open(Arguments.GetArgument("asset"));
    };
    RegisterCommand(MoveTemp(View));

    FCommandDesc Play = FCommandDesc("asset.play", "Play Sound");
    Play.Category = "Asset";
    Play.Description = "Plays the sound in the tab in front once, or the sound opened last, as its Play button does.";
    Play.Run = [this](const MCommandArguments&)
    {
        return RunPlay();
    };
    RegisterCommand(MoveTemp(Play));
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
        Tabs.RemoveAt(Index);
    }
}

void MAssetTabsTool::Render(MRenderer& Renderer)
{
    for (const TUniquePtr<SAssetViewerPanel>& Tab : Tabs)
    {
        Tab->Render(Renderer);
    }
}

TResult<FCommandResult> MAssetTabsTool::Open(FStringView Asset)
{
    // Scenes and prefabs open where they are edited, so a name shared with one finds the other type
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    TArray<FName> Viewable;
    for (const FAssetTypeDesc* const Type : Registry.GetAssetTypes().GetSorted())
    {
        if (!FScene::HoldsObjects(Type->Name))
        {
            Viewable.Add(Type->Name);
        }
    }
    const TResult<FAssetEntry> Found = Registry.Resolve(Asset, Viewable);
    ENGINE_RETURN_IF_ERROR(Found);
    const FString Name = MAssetRegistry::GetDisplayName(*Found);
    for (const TUniquePtr<SAssetViewerPanel>& Tab : Tabs)
    {
        if (Tab->GetAsset() == Found->Id)
        {
            Editor.GetApplication().GetUI().FocusPanel(Tab->GetPanelId());
            return FCommandResult(FString::Format("Showing {}.", Name));
        }
    }
    Tabs.Add(MakeUnique<SAssetViewerPanel>(Editor, *Found));
    ShowNew(*Tabs.Last(), *Found);
    return FCommandResult(FString::Format("Opened {}.", Name));
}

void MAssetTabsTool::ShowNew(SAssetViewerPanel& Tab, const FAssetEntry& Entry)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    // Scripts and saved layouts name the tab by the asset's path without .asset
    const FString Content = Registry.GetContentPath(Entry);
    const FString Path = FString::Format("Asset.{}", FPath::Combine(FPath::GetDirectory(Content), FPath::GetBaseFileName(Content)));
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
    for (const TUniquePtr<SAssetViewerPanel>& Tab : Tabs)
    {
        if (Tab->GetAsset() == Asset)
        {
            Editor.GetApplication().GetUI().GetPanels().SetOpen(Tab->GetPanelId(), false);
        }
    }
}

FAssetId MAssetTabsTool::FindAsset(FName Panel) const
{
    for (const TUniquePtr<SAssetViewerPanel>& Tab : Tabs)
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
    for (const TUniquePtr<SAssetViewerPanel>& Tab : Tabs)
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
    for (const TUniquePtr<SAssetViewerPanel>& Tab : Tabs)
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
    for (const TUniquePtr<SAssetViewerPanel>& Tab : Tabs)
    {
        if (Tab->HadFocus() && Editor.GetApplication().GetUI().IsPanelInFront(Tab->GetPanelId()))
        {
            return Tab->GetAsset();
        }
    }
    return FindViewed();
}

TResult<FCommandResult> MAssetTabsTool::RunPlay()
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetId Active = FindActive();
    SAssetViewerPanel* Found = nullptr;
    for (const TUniquePtr<SAssetViewerPanel>& Tab : Tabs)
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
        return MakeError("No sound is open: open one first, such as asset.view Sounds/Hit.wav.");
    }
    ENGINE_RETURN_IF_ERROR(Found->Play());
    return FCommandResult(FString::Format("Playing {}.", MAssetRegistry::GetDisplayName(*Registry.FindAsset(Found->GetAsset()))));
}
