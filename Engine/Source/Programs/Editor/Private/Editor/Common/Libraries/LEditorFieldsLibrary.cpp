#include "Editor/Common/Libraries/LEditorFieldsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/Thumbnails/Tools/MAssetThumbnailsTool.h"
#include "EditorFramework/EditorRegistries/Registries/MPropertyFieldRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MPropertyOptionsRegistry.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "Input/Libraries/LInputActionFileLibrary.h"
#include "Rendering/Registries/MDetailRulesRegistry.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Graphs/Registries/MGraphKindRegistry.h"
#include "World/Libraries/LEntityPropertiesLibrary.h"
#include "World/Objects/MWorld.h"
#include "World/Sprites/Subsystems/SSpriteSheetsSubsystem.h"

FPropertyGridContext LEditorFieldsLibrary::MakeContext(MEditor& Editor)
{
    MApplication& Application = Editor.GetApplication();
    FPropertyGridContext Context;
    Context.Assets = &Application.GetSubsystem<MAssetRegistry>();
    Context.Fields = &Application.GetRegistries().GetRegistry<MPropertyFieldRegistry>();
    Context.DescribeAsset = [&Editor](const FAssetEntry& Asset)
    {
        return Editor.GetTool<MAssetThumbnailsTool>().Describe(Asset);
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
        (void)Editor.RunCommand("content.browse", FCommandArguments().SetArgument("asset", Asset.ToString()));
    };
    return Context;
}

void LEditorFieldsLibrary::RegisterOptions(MRegistries& Registries)
{
    MPropertyOptionsRegistry& Options = Registries.GetRegistry<MPropertyOptionsRegistry>();
    FPropertyOptionsDesc Properties;
    Properties.Name = "EntityProperties";
    Properties.GetChoices = [](IEditorContext& Editor, const FPropertyRowView&) -> TOptional<TArray<FString>>
    {
        return LEntityPropertiesLibrary::GetPaths(Editor.GetApplication().GetComponentTypes());
    };
    Options.Register(MoveTemp(Properties));

    FPropertyOptionsDesc Rules;
    Rules.Name = "DetailRules";
    Rules.GetChoices = [](IEditorContext& Editor, const FPropertyRowView&) -> TOptional<TArray<FString>>
    {
        TArray<FString> Names;
        for (const FDetailRules& Each : Editor.GetApplication().GetRegistries().GetRegistry<MDetailRulesRegistry>().GetAll())
        {
            Names.Add(FString(Each.Name.GetText()));
        }
        return Names;
    };
    Options.Register(MoveTemp(Rules));

    FPropertyOptionsDesc Values;
    Values.Name = "GraphValues";
    Values.GetChoices = [](IEditorContext& Editor, const FPropertyRowView& Row) -> TOptional<TArray<FString>>
    {
        for (const FGraphKindDesc& Kind : Editor.GetApplication().GetRegistries().GetRegistry<MGraphKindRegistry>().GetAll())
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
    Pieces.GetChoices = &LEditorFieldsLibrary::GetSpritePieces;
    Options.Register(MoveTemp(Pieces));

    FPropertyOptionsDesc Clips;
    Clips.Name = "MeshClips";
    Clips.GetChoices = &LEditorFieldsLibrary::GetMeshClips;
    Options.Register(MoveTemp(Clips));

    FPropertyOptionsDesc Bones;
    Bones.Name = "ParentBones";
    Bones.GetChoices = &LEditorFieldsLibrary::GetParentBones;
    Options.Register(MoveTemp(Bones));

    FPropertyOptionsDesc Actions;
    Actions.Name = "InputActions";
    Actions.GetChoices = [](IEditorContext& Editor, const FPropertyRowView&) { return GetInputNames(Editor, true); };
    Options.Register(MoveTemp(Actions));

    FPropertyOptionsDesc Contexts;
    Contexts.Name = "InputContexts";
    Contexts.GetChoices = [](IEditorContext& Editor, const FPropertyRowView&) { return GetInputNames(Editor, false); };
    Options.Register(MoveTemp(Contexts));
}

TOptional<TArray<FString>> LEditorFieldsLibrary::GetChoices(IEditorContext& Editor, const FPropertyRowView& Row)
{
    const FString& Name = Row.Property->Options;
    const FPropertyOptionsDesc* const Options = Name.IsEmpty()
        ? nullptr : Editor.GetApplication().GetRegistries().GetRegistry<MPropertyOptionsRegistry>().FindDesc(FName::FromRuntime(Name));
    if (Options == nullptr && Row.Property->bSuggests)
    {
        return GetUsedTexts(Editor, Name);
    }
    return Options != nullptr ? Options->GetChoices(Editor, Row) : TOptional<TArray<FString>>();
}

TArray<FString> LEditorFieldsLibrary::GetUsedTexts(IEditorContext& Editor, FStringView Path)
{
    TArray<FString> Texts;
    const TResult<FEntityProperty> Property = LEntityPropertiesLibrary::Parse(Editor.GetApplication().GetComponentTypes(), Path);
    if (Property.IsError() || Property->GetType() != EPropertyType::String)
    {
        return Texts;
    }
    for (const FEntity Entity : Editor.GetShownWorld().GetAuthoredEntities())
    {
        const FString* const Text = static_cast<const FString*>(LEntityPropertiesLibrary::FindValue(*Property, Entity));
        if (Text != nullptr && !Text->IsEmpty())
        {
            Texts.AddUnique(*Text);
        }
    }
    Texts.Sort();
    return Texts;
}

TOptional<TArray<FString>> LEditorFieldsLibrary::GetInputNames(IEditorContext& Editor, bool bActions)
{
    MApplication& Application = Editor.GetApplication();
    const TResult<FInputActionSet> Set = LInputActionFileLibrary::Load(Application.GetSubsystem<MAssetRegistry>(), Application.GetProjectInputActions());
    TArray<FString> Names;
    if (Set.IsError())
    {
        return Names;
    }
    for (const FInputContextDesc& Context : Set->Contexts)
    {
        if (!bActions)
        {
            Names.Add(Context.Name);
            continue;
        }
        for (const FInputActionDesc& Action : Context.Actions)
        {
            Names.AddUnique(Action.Name);
        }
    }
    Names.Sort();
    return Names;
}

TOptional<TArray<FString>> LEditorFieldsLibrary::GetSpritePieces(IEditorContext& Editor, const FPropertyRowView& Row)
{
    const FPropertyInfo* const Texture = Row.Struct != nullptr && Row.Object != nullptr ? LReflectionLibrary::FindProperty(*Row.Struct, "Texture") : nullptr;
    if (Texture == nullptr || Texture->Type != EPropertyType::AssetId)
    {
        return {};
    }
    return GetPieceNames(Editor.GetApplication().GetSubsystem<SSpriteSheetsSubsystem>(), Texture->GetValue<FAssetId>(Row.Object));
}

TOptional<TArray<FString>> LEditorFieldsLibrary::GetMeshClips(IEditorContext& Editor, [[maybe_unused]] const FPropertyRowView& Row)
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

TOptional<TArray<FString>> LEditorFieldsLibrary::GetParentBones(IEditorContext& Editor, [[maybe_unused]] const FPropertyRowView& Row)
{
    const FEntity Selected = Editor.GetSelection();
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

TSharedPtr<const FMeshData> LEditorFieldsLibrary::FindMeshData(IEditorContext& Editor, FEntity Entity)
{
    const CStaticMeshComponent* const Mesh = Entity.IsValid() ? Entity.FindComponent<CStaticMeshComponent>() : nullptr;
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

TArray<FString> LEditorFieldsLibrary::GetPieceNames(SSpriteSheetsSubsystem& Sheets, const FAssetId& Texture)
{
    TArray<FString> Names;
    for (const FSpritePiece& Piece : Sheets.FindSheet(Texture).Pieces)
    {
        Names.Add(Piece.Name);
    }
    return Names;
}

TOptional<TArray<FString>> LEditorFieldsLibrary::GetMeshParts(MAssetLoader& Loader, const FAssetId& Mesh)
{
    if (const TSharedPtr<const FMeshData> Data = Loader.FindMeshData(Mesh); Data.IsValid())
    {
        return LMeshesLibrary::GetPartNames(*Data);
    }
    Loader.RequestMeshData(Mesh);
    return Loader.IsLoading(Mesh) ? TOptional<TArray<FString>>() : TOptional<TArray<FString>>(TArray<FString>());
}
