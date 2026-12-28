#include "Editor/AssetViewerPanel/Libraries/LMaterialGraphViewLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Materials/Libraries/LMaterialsLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Editor/AssetViewerPanel/Libraries/LAssetViewerLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Rendering/MaterialGraphs/Libraries/LMaterialGraphsLibrary.h"
#include "Rendering/MaterialGraphs/Types/FMaterialGraph.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"

bool LMaterialGraphViewLibrary::IsSurface(FName Type)
{
    return Type == FAssetsAssetTypes::Material || Type == FMaterialGraph::AssetType;
}

FAssetId LMaterialGraphViewLibrary::MakePreviewMaterial(const FAssetViewerData& Data, MEditor& Editor)
{
    if (Data.Type != FMaterialGraph::AssetType)
    {
        return Data.Asset;
    }
    const FAssetId Id = FAssetId::FromHash(HashCombine(FName("AssetViewer.Graph").GetTypeHash(), Data.Asset.GetTypeHash()));
    FMaterial Material;
    Material.Graph = Data.Asset;
    Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().ShowMaterial(Id, Material);
    return Id;
}

TResult<FString> LMaterialGraphViewLibrary::Show(FAssetViewerData& Data, MEditor& Editor, bool bGraph)
{
    if (!Data.Material.IsSet())
    {
        return MakeError("Only a material has a graph.");
    }
    if (Data.bMaterialChanged)
    {
        ENGINE_RETURN_IF_ERROR(LAssetViewerLibrary::SaveMaterial(Data, Editor));
    }
    FString Message;
    if (bGraph && !Data.Material->Graph.IsValid())
    {
        TResult<FString> Made = MakeGraph(Editor, Data.Asset);
        ENGINE_RETURN_IF_ERROR(Made);
        Message = Made.StealValue();
        LAssetViewerLibrary::ReadMaterial(Data, Editor);
    }
    Data.bShowGraph = bGraph;
    Refresh(Data, Editor);
    return Message;
}

TResult<FString> LMaterialGraphViewLibrary::MakeGraph(MEditor& Editor, FAssetId Material)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Registry.FindAsset(Material);
    if (Entry == nullptr || Entry->Type != FAssetsAssetTypes::Material)
    {
        return MakeError("Only a material can get a graph.");
    }
    ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Entry));
    const FString Name = MAssetRegistry::GetDisplayName(*Entry);
    TResult<FMaterial> Values = LMaterialsLibrary::Load(Registry, Material);
    ENGINE_RETURN_IF_ERROR(Values);
    if (Values->Graph.IsValid())
    {
        return MakeError("{} has a graph already.", Name);
    }
    if (Values->Kind != EMaterialKind::Solid)
    {
        return MakeError("Only a solid material can be made of nodes, not glass or water.");
    }

    // The new asset, then the material that names it
    const FMaterialGraph Graph = LMaterialGraphsLibrary::MakeGraph(*Values);
    FCommandArguments Asset;
    Asset.SetArgument("name", FString::Format("{}Graph", Name));
    Asset.SetArgument("type", FMaterialGraph::AssetType.GetText());
    Asset.SetArgument("text", LDataFilesLibrary::Write(LReflectionLibrary::GetStruct<FMaterialGraph>(), &Graph));
    Asset.SetArgument("folder", LPathLibrary::GetDirectory(Registry.GetDisplayPath(*Entry)));
    const TResult<FCommandResult> Made = Editor.GetCommands().Run("asset.create", Asset, EChangeSource::Editor);
    ENGINE_RETURN_IF_ERROR(Made);
    FMaterial Base;
    if (Values->BasedOn.IsValid())
    {
        TResult<FMaterial> Read = LMaterialsLibrary::Load(Registry, Values->BasedOn);
        ENGINE_RETURN_IF_ERROR(Read);
        Base = Read.StealValue();
        Base.BasedOn = {};
    }
    Values->Graph = FAssetId(Made->Asset);
    Values->Values.Clear();
    ENGINE_RETURN_IF_ERROR(LAssetViewerLibrary::WriteMaterial(Editor, Material, *Values, Base));
    return FString::Format("{} is made of nodes now, and looks the same.{}", Name, Values->Square > 0.0f ? " Only its grid is gone." : "");
}

MGraphAssetEditor* LMaterialGraphViewLibrary::GetShown(const FAssetViewerData& Data)
{
    if (Data.Type == FMaterialGraph::AssetType)
    {
        return static_cast<MGraphAssetEditor*>(Data.AssetEditor.Get());
    }
    return Data.bShowGraph ? Data.GraphEditor.Get() : nullptr;
}

void LMaterialGraphViewLibrary::Refresh(FAssetViewerData& Data, MEditor& Editor)
{
    // A material names its graph, which can become another one or none
    if (Data.Type == FAssetsAssetTypes::Material)
    {
        const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
        const bool bSolid = Data.Material.IsSet() && Data.Material->Kind == EMaterialKind::Solid;
        const FAssetId Graph = bSolid && Registry.FindAsset(Data.Material->Graph) != nullptr ? Data.Material->Graph : FAssetId();
        Data.bShowGraph = Data.bShowGraph && Graph.IsValid();
        if (Data.GraphEditor.IsValid() && (!Data.bShowGraph || Data.GraphEditor->GetAsset() != Graph))
        {
            if (Data.GraphEditor->HasChange())
            {
                (void)Data.GraphEditor->Save();
            }
            Data.GraphEditor.Reset();
        }
        if (Data.bShowGraph && !Data.GraphEditor.IsValid())
        {
            Data.GraphEditor = MakeUnique<MGraphAssetEditor>(Editor, Graph);
        }
        ReadValues(Data, Editor);
    }

    // The preview follows a value while it is dragged, and once more when that ends
    const MGraphAssetEditor* const Shown = GetShown(Data);
    if (Shown == nullptr || (!Shown->HasChange() && !Data.bGraphChanging))
    {
        return;
    }
    Data.bGraphChanging = Shown->HasChange();
    if (const void* const Graph = Shown->GetGraph())
    {
        Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().ShowGraph(Shown->GetAsset(), *static_cast<const FMaterialGraph*>(Graph));
    }
}

void LMaterialGraphViewLibrary::ReadValues(FAssetViewerData& Data, MEditor& Editor)
{
    Data.GraphValues.Clear();
    Data.GraphDefaults.Clear();
    if (HasGraph(Data))
    {
        const FMaterialCode& Code = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().GetGraphCode(Data.Material->Graph);
        Data.GraphValues = LMaterialGraphsLibrary::GetValues(Code, Data.Material->Values);
        const bool bBaseHasGraph = Data.MaterialBase.Graph == Data.Material->Graph;
        Data.GraphDefaults = LMaterialGraphsLibrary::GetValues(Code, bBaseHasGraph ? TArrayView<const FMaterialValue>(Data.MaterialBase.Values) : TArrayView<const FMaterialValue>());
    }
}

void LMaterialGraphViewLibrary::KeepValues(FAssetViewerData& Data)
{
    Data.Material->Values.Clear();
    for (int32 Index = 0; Index < Data.GraphValues.Num(); ++Index)
    {
        if (!(Data.GraphValues[Index] == Data.GraphDefaults[Index]))
        {
            Data.Material->Values.Add(Data.GraphValues[Index]);
        }
    }
}
