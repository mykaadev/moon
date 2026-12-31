#include "Editor/Common/Libraries/LBuiltInAssetsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Audio/Assets/ASoundAsset.h"
#include "Audio/Types/FAudioAssetTypes.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Editor/Common/Libraries/LAssetPlacementLibrary.h"
#include "Editor/DataEditor/Objects/MDataAssetEditor.h"
#include "Editor/FlipbookEditor/Objects/MFlipbookAssetEditor.h"
#include "Editor/InputEditor/Objects/MInputAssetEditor.h"
#include "Editor/MaterialEditor/Objects/MMaterialAssetEditor.h"
#include "Editor/MeshEditor/Objects/MMeshAssetEditor.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/SoundEditor/Objects/MSoundAssetEditor.h"
#include "Editor/SpriteEditor/Objects/MSpriteAssetEditor.h"
#include "Editor/StyleEditor/Objects/MStyleAssetEditor.h"
#include "Editor/Thumbnails/Tools/MAssetThumbnailsTool.h"
#include "Editor/WidgetEditor/Objects/MWidgetAssetEditor.h"
#include "EditorFramework/EditorRegistries/Registries/MAssetEditorRegistry.h"
#include "GameUI/Types/FGameUIAssetTypes.h"
#include "Input/Types/FInputAssetTypes.h"
#include "Rendering/Assets/AStaticMeshAsset.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/MaterialGraphs/Types/FMaterialGraph.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "World/Flipbooks/Subsystems/SFlipbookLibrarySubsystem.h"
#include "World/Flipbooks/Types/FFlipbook.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Types/FWorldAssetTypes.h"

/** The parts of the asset type Type, whose assets EditorType shows in their tabs */
template <typename EditorType>
static FAssetEditorDesc MakeDesc(FName Type)
{
    FAssetEditorDesc Desc;
    Desc.Type = Type;
    Desc.Create = [](IEditorContext& Editor, FAssetId Asset) -> TUniquePtr<MAssetEditor>
    {
        return MakeUnique<EditorType>(static_cast<MEditor&>(Editor), Asset);
    };
    return Desc;
}

/** The pictures of Editor, which hold the textures and sounds that its lists show */
static MAssetThumbnailsTool& GetPictures(IEditorContext& Editor)
{
    return static_cast<MEditor&>(Editor).GetTool<MAssetThumbnailsTool>();
}

/** Shows the picture that the thumbnails make of the asset itself */
static void ShowItself(IEditorContext&, const FAssetEntry& Entry, FAssetThumbnailView& View)
{
    View.PictureOf = Entry.Id;
}

/** How many entities the prefab or scene Entry has */
static FString CountEntities(IEditorContext& Editor, const FAssetEntry& Entry)
{
    const FString Entities = LSceneLibrary::GetEntitiesDirectory(Editor.GetApplication().GetSubsystem<MAssetRegistry>(), Entry);
    const TResult<TArray<FString>> Files = LFileSystemLibrary::IsDirectory(Entities) ? LFileSystemLibrary::ListFiles(Entities) : TResult<TArray<FString>>(TArray<FString>());
    return FString::FormatCount(Files.IsOk() ? Files->Num() : 0, "entity", "entities");
}

/** A picture and its sprite */
static FAssetEditorDesc MakeTexture()
{
    FAssetEditorDesc Desc = MakeDesc<MSpriteAssetEditor>(FAssetsAssetTypes::Texture);
    Desc.Describe = &ShowItself;
    Desc.GetPlaced = [](IEditorContext& Editor, const FAssetEntry& Entry)
    {
        return TOptional<FPlacedEntity>(LAssetPlacementLibrary::MakeSprite(static_cast<MEditor&>(Editor), Entry, ""));
    };
    Desc.GetSummary = [](IEditorContext& Editor, const FAssetEntry& Entry)
    {
        const TSharedPtr<ATextureAsset> Picture = GetPictures(Editor).FindPicture(Entry.Id);
        return Picture.IsValid()
            ? FString::Format("{:.0f} \xC3\x97 {:.0f} px", Picture->GetSize().X, Picture->GetSize().Y)
            : FString("an image that cannot be loaded");
    };
    return Desc;
}

/** A model, which stands on the ground */
static FAssetEditorDesc MakeMesh()
{
    FAssetEditorDesc Desc = MakeDesc<MMeshAssetEditor>(FAssetsAssetTypes::Mesh);
    Desc.Describe = &ShowItself;
    Desc.GetPlaced = [](IEditorContext& Editor, const FAssetEntry& Entry)
    {
        FPlacedEntity Mesh;
        Mesh.Name = MAssetRegistry::GetDisplayName(Entry);
        Mesh.AddComponent("StaticMesh");
        Mesh.SetText("StaticMesh.Mesh", Entry.Id.ToString());
        SRenderAssetsSubsystem& Assets = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>();
        if (const TSharedPtr<AStaticMeshAsset> Loaded = Assets.FindMesh(Entry.Id); Loaded.IsValid())
        {
            Mesh.Lift = LMathLibrary::Max(-Loaded->GetBoundsMin().Z, 0.0f);
        }
        else
        {
            Assets.RequestMesh(Entry.Id);
        }
        return TOptional<FPlacedEntity>(MoveTemp(Mesh));
    };
    return Desc;
}

/** A material, whose color fills its tile, with its color image in it */
static FAssetEditorDesc MakeMaterial()
{
    FAssetEditorDesc Desc = MakeDesc<MMaterialAssetEditor>(FAssetsAssetTypes::Material);
    Desc.Describe = [](IEditorContext& Editor, const FAssetEntry& Entry, FAssetThumbnailView& View)
    {
        if (const FMaterial* const Material = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().FindMaterialValues(Entry.Id))
        {
            View.Background = FColor(Material->Color.R, Material->Color.G, Material->Color.B, 255);
            View.Icon = EUIIcon::None;
            GetPictures(Editor).ShowTexture(Material->ColorMap, View.Background, View);
        }
    };
    return Desc;
}

/** A flipbook and the sprite that plays it */
static FAssetEditorDesc MakeFlipbook()
{
    FAssetEditorDesc Desc = MakeDesc<MFlipbookAssetEditor>(FWorldAssetTypes::Flipbook);
    Desc.Describe = [](IEditorContext& Editor, const FAssetEntry& Entry, FAssetThumbnailView& View) { GetPictures(Editor).ShowFlipbook(Entry, View); };
    Desc.GetPlaced = [](IEditorContext& Editor, const FAssetEntry& Entry) -> TOptional<FPlacedEntity>
    {
        const FFlipbook* const Flipbook = Editor.GetApplication().GetSubsystem<SFlipbookLibrarySubsystem>().FindFlipbook(Entry.Id);
        if (Flipbook == nullptr)
        {
            return {};
        }

        // Frames may differ in size, and each one shows as large as it is
        FPlacedEntity Sprite;
        if (const FAssetEntry* const Sheet = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Flipbook->Texture))
        {
            Sprite = LAssetPlacementLibrary::MakeSprite(static_cast<MEditor&>(Editor), *Sheet, Flipbook->Frames.IsEmpty() ? FStringView() : FStringView(Flipbook->Frames[0].Piece));
        }
        else
        {
            Sprite.AddComponent("Sprite");
        }
        Sprite.Name = MAssetRegistry::GetDisplayName(Entry);
        Sprite.SetValue("Sprite.bSizeFromPiece", "true");
        Sprite.AddComponent("Flipbook");
        Sprite.SetText("Flipbook.Flipbook", Entry.Id.ToString());
        return Sprite;
    };
    return Desc;
}

/** A sound and its waveform */
static FAssetEditorDesc MakeSound()
{
    FAssetEditorDesc Desc = MakeDesc<MSoundAssetEditor>(FAudioAssetTypes::Sound);
    Desc.Describe = [](IEditorContext& Editor, const FAssetEntry& Entry, FAssetThumbnailView& View) { View.Waveform = GetPictures(Editor).FindWaveform(Entry); };
    Desc.GetSummary = [](IEditorContext& Editor, const FAssetEntry& Entry)
    {
        const TSharedPtr<ASoundAsset> Sound = GetPictures(Editor).FindSound(Entry.Id);
        return Sound.IsValid() ? FString::Format("{:.2f} s sound", Sound->GetDuration()) : FString("a sound that cannot be read");
    };
    return Desc;
}

void LBuiltInAssetsLibrary::Register(MAssetEditorRegistry& Types)
{
    Types.Register(MakeDesc<MInputAssetEditor>(FInputAssetTypes::InputActions));
    Types.Register(MakeDesc<MDataAssetEditor>(FAssetsAssetTypes::Data));
    Types.Register(MakeDesc<MDataAssetEditor>(FAssetsAssetTypes::DataTable));
    Types.Register(MakeDesc<MWidgetAssetEditor>(FGameUIAssetTypes::Widget));
    Types.Register(MakeDesc<MStyleAssetEditor>(FGameUIAssetTypes::Style));
    Types.Register(MakeTexture());
    Types.Register(MakeMesh());
    Types.Register(MakeMaterial());
    Types.Register(MakeDesc<MMaterialAssetEditor>(FMaterialGraph::AssetType));
    Types.Register(MakeFlipbook());
    Types.Register(MakeSound());

    // Both place an instance and open as files, which the editor does itself
    FAssetEditorDesc Prefab;
    Prefab.Type = FWorldAssetTypes::Prefab;
    Prefab.Describe = [](IEditorContext& Editor, const FAssetEntry& Entry, FAssetThumbnailView& View) { GetPictures(Editor).ShowPrefab(Entry, View); };
    Prefab.GetSummary = &CountEntities;
    Types.Register(MoveTemp(Prefab));
    FAssetEditorDesc Scene;
    Scene.Type = FWorldAssetTypes::Scene;
    Scene.GetSummary = &CountEntities;
    Types.Register(MoveTemp(Scene));
}
