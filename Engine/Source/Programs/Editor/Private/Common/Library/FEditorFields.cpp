#include "Common/Library/FEditorFields.h"

#include "Application/MApplication.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Components/Library/FEntityProperties.h"
#include "Commands/MCommandArguments.h"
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
