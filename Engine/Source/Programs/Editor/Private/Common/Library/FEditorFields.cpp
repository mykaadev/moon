#include "Common/Library/FEditorFields.h"

#include "Application/MApplication.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/MCommandArguments.h"
#include "MEditor.h"
#include "Meshes/Library/FMeshes.h"
#include "Properties/PropertiesTypes.h"
#include "Thumbnails/Library/FAssetThumbnails.h"

FPropertyGridContext FEditorFields::MakeContext(MEditor& Editor)
{
    MApplication& Application = Editor.GetApplication();
    FPropertyGridContext Context;
    Context.Assets = &Application.GetSubsystem<MAssetRegistry>();
    Context.DescribeAsset = [&Editor](const FAssetEntry& Asset)
    {
        return FAssetThumbnails::Describe(Editor, Asset);
    };
    Context.GetMeshParts = [&Application](const FAssetId& Mesh)
    {
        return GetMeshParts(Application.GetSubsystem<MAssetLoader>(), Mesh);
    };
    Context.OnBrowseAsset = [&Editor](const FAssetId& Asset)
    {
        (void)Editor.RunCommand("content.browse", MCommandArguments().SetArgument("asset", Asset.ToString()));
    };
    return Context;
}

TOptional<TArray<FString>> FEditorFields::GetMeshParts(MAssetLoader& Loader, const FAssetId& Mesh)
{
    if (const TSharedPtr<const FMeshData> Data = Loader.FindMeshData(Mesh); Data.IsValid())
    {
        return FMeshes::GetPartNames(*Data);
    }
    Loader.RequestMeshData(Mesh);
    return Loader.IsLoading(Mesh) ? TOptional<TArray<FString>>() : TOptional<TArray<FString>>(TArray<FString>());
}
