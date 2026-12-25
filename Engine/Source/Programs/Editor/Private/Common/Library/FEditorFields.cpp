#include "Common/Library/FEditorFields.h"

#include "Application/MApplication.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Components/Library/FEntityProperties.h"
#include "Commands/MCommandArguments.h"
#include "Components/Data/Components.h"
#include "EditorRegistries/MPropertyOptions.h"
#include "Graphs/MGraphKinds.h"
#include "MEditor.h"
#include "Meshes/Library/FMeshes.h"
#include "Modules/MRegistries.h"
#include "Properties/PropertiesTypes.h"
#include "Reflection/Library/FReflection.h"
#include "Sprites/MSpriteSheets.h"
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
    Context.GetChoices = [&Editor](const FPropertyRowView& Row)
    {
        return GetChoices(Editor, Row);
    };
    Context.OnBrowseAsset = [&Editor](const FAssetId& Asset)
    {
        (void)Editor.RunCommand("content.browse", MCommandArguments().SetArgument("asset", Asset.ToString()));
    };
    return Context;
}

void FEditorFields::RegisterOptions(MRegistries& Registries)
{
    MPropertyOptions& Options = Registries.GetRegistry<MPropertyOptions>();
    FPropertyOptionsDesc Properties;
    Properties.Name = "EntityProperties";
    Properties.GetChoices = [](MEditorContext& Editor, const FPropertyRowView&) -> TOptional<TArray<FString>>
    {
        return FEntityProperties::GetPaths(Editor.GetApplication().GetComponentTypes());
    };
    Options.Register(MoveTemp(Properties));

    FPropertyOptionsDesc Values;
    Values.Name = "GraphValues";
    Values.GetChoices = [](MEditorContext& Editor, const FPropertyRowView& Row) -> TOptional<TArray<FString>>
    {
        for (const FGraphKindDesc& Kind : Editor.GetApplication().GetRegistries().GetRegistry<MGraphKinds>().GetAll())
        {
            if (Kind.Struct == Row.WholeStruct && Kind.AddValueNames != nullptr)
            {
                TArray<FString> Names;
                Kind.AddValueNames(Row.Whole, Names);
                return Names;
            }
        }
        return {};
    };
    Options.Register(MoveTemp(Values));

    FPropertyOptionsDesc Pieces;
    Pieces.Name = "SpritePieces";
    Pieces.GetChoices = &FEditorFields::GetSpritePieces;
    Options.Register(MoveTemp(Pieces));

    FPropertyOptionsDesc Clips;
    Clips.Name = "MeshClips";
    Clips.GetChoices = &FEditorFields::GetMeshClips;
    Options.Register(MoveTemp(Clips));

    FPropertyOptionsDesc Bones;
    Bones.Name = "ParentBones";
    Bones.GetChoices = &FEditorFields::GetParentBones;
    Options.Register(MoveTemp(Bones));
}

TOptional<TArray<FString>> FEditorFields::GetChoices(MEditorContext& Editor, const FPropertyRowView& Row)
{
    const FString& Name = Row.Property->Options;
    const FPropertyOptionsDesc* const Options = Name.IsEmpty()
        ? nullptr : Editor.GetApplication().GetRegistries().GetRegistry<MPropertyOptions>().FindDesc(FName::FromRuntime(Name));
    return Options != nullptr ? Options->GetChoices(Editor, Row) : TOptional<TArray<FString>>();
}

TOptional<TArray<FString>> FEditorFields::GetSpritePieces(MEditorContext& Editor, const FPropertyRowView& Row)
{
    const FPropertyInfo* const Texture = Row.Struct != nullptr && Row.Object != nullptr ? FReflection::FindProperty(*Row.Struct, "Texture") : nullptr;
    if (Texture == nullptr || Texture->Type != EPropertyType::AssetId)
    {
        return {};
    }
    return GetPieceNames(Editor.GetApplication().GetSubsystem<MSpriteSheets>(), Texture->GetValue<FAssetId>(Row.Object));
}

TOptional<TArray<FString>> FEditorFields::GetMeshClips(MEditorContext& Editor, [[maybe_unused]] const FPropertyRowView& Row)
{
    const TSharedPtr<const FMeshData> Data = FindMeshData(Editor, Editor.GetSelection());
    if (!Data.IsValid())
    {
        return {};
    }
    TArray<FString> Names;
    for (const FMeshClip& Clip : Data->Clips)
    {
        Names.Add(Clip.Name);
    }
    return Names;
}

TOptional<TArray<FString>> FEditorFields::GetParentBones(MEditorContext& Editor, [[maybe_unused]] const FPropertyRowView& Row)
{
    const MEntity Selected = Editor.GetSelection();
    const TSharedPtr<const FMeshData> Data = Selected.IsValid() ? FindMeshData(Editor, Selected.GetParent()) : nullptr;
    if (!Data.IsValid())
    {
        return {};
    }
    TArray<FString> Names;
    for (const FMeshNode& Node : Data->Nodes)
    {
        Names.Add(Node.Name);
    }
    return Names;
}

TSharedPtr<const FMeshData> FEditorFields::FindMeshData(MEditorContext& Editor, MEntity Entity)
{
    const FStaticMeshComponent* const Mesh = Entity.IsValid() ? Entity.FindComponent<FStaticMeshComponent>() : nullptr;
    if (Mesh == nullptr || !Mesh->Mesh.IsValid())
    {
        return nullptr;
    }
    MAssetLoader& Loader = Editor.GetApplication().GetSubsystem<MAssetLoader>();
    const TSharedPtr<const FMeshData> Data = Loader.FindMeshData(Mesh->Mesh);
    if (!Data.IsValid())
    {
        Loader.RequestMeshData(Mesh->Mesh);
    }
    return Data;
}

TArray<FString> FEditorFields::GetPieceNames(MSpriteSheets& Sheets, const FAssetId& Texture)
{
    TArray<FString> Names;
    for (const FSpritePiece& Piece : Sheets.FindSheet(Texture).Pieces)
    {
        Names.Add(Piece.Name);
    }
    return Names;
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
