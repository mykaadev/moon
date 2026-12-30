#include "Editor/MaterialEditor/Libraries/LMaterialFilesLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Materials/Libraries/LMaterialsLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Authoring/Transactions/Libraries/LFileEditsLibrary.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Rendering/MaterialGraphs/Libraries/LMaterialGraphsLibrary.h"
#include "Rendering/MaterialGraphs/Types/FMaterialGraph.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"

TResult<void> LMaterialFilesLibrary::Write(MEditor& Editor, FAssetId Id, const FMaterial& Values, const FMaterial& Base)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TResult<FString> Before = Registry.LoadText(Id, FAssetsAssetTypes::Material);
    ENGINE_RETURN_IF_ERROR(LMaterialsLibrary::Save(Registry, Id, Values, Base));
    if (const TResult<FString> After = Registry.LoadText(Id, FAssetsAssetTypes::Material); Before.IsOk() && After.IsOk())
    {
        const FAssetEntry& Entry = *Registry.FindAsset(Id);
        FFileEdit Edit;
        Edit.Path = Entry.File;
        Edit.Before = *Before;
        Edit.After = *After;
        Edit.Asset = Id;
        LFileEditsLibrary::Record(Editor.GetAssetHistory(Id), FString::Format("Change {}", MAssetRegistry::GetDisplayName(Entry)), EChangeSource::Editor, {Edit}, &Registry);
    }
    return {};
}

TResult<FString> LMaterialFilesLibrary::MakeGraph(MEditor& Editor, FAssetId Material)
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
    if (!LMaterialsLibrary::GetRules(Values->Kind).bGraphs)
    {
        return MakeError("Water cannot be made of nodes, only what is solid or glass.");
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
    ENGINE_RETURN_IF_ERROR(Write(Editor, Material, *Values, Base));
    return FString::Format("{} is made of nodes now, and looks the same.{}", Name, Values->Square > 0.0f ? " Only its grid is gone." : "");
}
