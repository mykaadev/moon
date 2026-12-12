#include "Common/Library/FAssetPlacement.h"

#include "Application/MApplication.h"
#include "Assets/FAssetsAssetKinds.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommands.h"
#include "Components/Data/Components.h"
#include "FileSystem/Library/FPath.h"
#include "Flipbooks/Components/FlipbookComponents.h"
#include "Flipbooks/Data/FFlipbook.h"
#include "Flipbooks/MFlipbookLibrary.h"
#include "MEditor.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MStaticMesh.h"
#include "Rendering/MTexture.h"
#include "SceneEditing/MSceneDocument.h"
#include "Thumbnails/Library/FAssetThumbnails.h"
#include "Transactions/MScopedTransaction.h"
#include "World/FWorldAssetKinds.h"
#include "World/MWorld.h"

bool FAssetPlacement::CanPlace(MEditor& Editor, const FAssetEntry& Entry)
{
    if (Entry.Kind == FAssetsAssetKinds::Texture || Entry.Kind == FAssetsAssetKinds::Mesh)
    {
        return true;
    }
    if (Entry.Kind == FWorldAssetKinds::Flipbook)
    {
        return Editor.GetApplication().Get<MFlipbookLibrary>().Find(Entry.Id) != nullptr;
    }
    if (Entry.Kind == FWorldAssetKinds::Prefab)
    {
        return !Editor.IsPlaying();
    }
    if (Entry.Kind == FWorldAssetKinds::Scene)
    {
        return !Editor.IsPlaying() && FPath::Normalize(Entry.SourcePath) != FPath::Normalize(Editor.GetActiveFile().GetSceneFile());
    }
    return false;
}

bool FAssetPlacement::Place(MEditor& Editor, const FAssetEntry& Entry, const FVector& Location)
{
    if (!CanPlace(Editor, Entry))
    {
        return false;
    }
    // In a prefab, under its root, where it was put: a prefab keeps one root
    const MEntity Parent = FindPrefabRoot(Editor);
    const FVector Local = Parent.IsValid() ? FTransform{Location, FQuat::Identity(), FVector::One()}
                                                 .GetRelativeTo(Parent.Get<FTransformComponent>().World)
                                                 .Location
                                           : Location;
    const FAssetEntry* Texture = nullptr;
    const FAssetEntry* Flipbook = nullptr;
    FVector2 Size;
    if (GetSprite(Editor, Entry, Texture, Size, Flipbook))
    {
        PlaceSprite(Editor, *Texture, Local, Size, Flipbook, Parent);
        return true;
    }
    if (Entry.Kind == FAssetsAssetKinds::Mesh)
    {
        PlaceMesh(Editor, Entry, Local, Parent);
        return true;
    }

    // A prefab or a scene, as an instance
    const FString At = FString::Format("[{:.0f}, {:.0f}, {:.0f}]", Local.X, Local.Y, Local.Z);
    const MScopedTransaction Transaction(Editor.GetTransactions(),
        FString::Format("Place {}", MAssetRegistry::GetDisplayName(Entry)), EChangeSource::Editor);
    return Editor
        .RunCommand("prefab.place",
            WithParent(MCommandArguments().Set("prefab", Entry.Id.ToString()).Set("location", At), Parent))
        .IsSet();
}

FVector FAssetPlacement::GetRestingPoint(MEditor& Editor, const FAssetEntry& Entry, const FVector& Location)
{
    if (Entry.Kind != FAssetsAssetKinds::Mesh)
    {
        return Location;
    }
    MRenderAssets& Assets = Editor.GetApplication().Get<MRenderAssets>();
    const TSharedPtr<MStaticMesh> Loaded = Assets.FindMesh(Entry.Id);
    if (!Loaded.IsValid())
    {
        Assets.RequestMesh(Entry.Id);
        return Location;
    }
    return Location - FVector{0.0f, 0.0f, FMath::Min(Loaded->GetBoundsMin().Z, 0.0f)};
}

MEntity FAssetPlacement::FindPrefabRoot(MEditor& Editor)
{
    if (Editor.IsPlaying() || !Editor.GetActiveFile().IsPrefab())
    {
        return {};
    }
    MEntity Root;
    Editor.GetShownWorld().Each<FTransformComponent>(
        [&Root](MEntity Entity, const FTransformComponent&)
    {
        if (!Root.IsValid() && !Entity.GetParent().IsValid())
        {
            Root = Entity;
        }
    });
    return Root;
}

MEntity FAssetPlacement::BuildPreview(MEditor& Editor, const FAssetEntry& Entry, MWorld& World)
{
    const FAssetEntry* Texture = nullptr;
    const FAssetEntry* Flipbook = nullptr;
    FVector2 Size;
    if (GetSprite(Editor, Entry, Texture, Size, Flipbook))
    {
        const MEntity Sprite = World.CreateEntity(MAssetRegistry::GetDisplayName(Entry));
        Sprite.Add<FTransformComponent>({});
        Sprite.Add<FSpriteComponent>({.Texture = Texture->Id, .Size = Size});
        if (Flipbook != nullptr)
        {
            Sprite.Add<FFlipbookComponent>({.Flipbook = Flipbook->Id});
        }
        return Sprite;
    }
    if (Entry.Kind == FAssetsAssetKinds::Mesh)
    {
        Editor.GetApplication().Get<MRenderAssets>().RequestMesh(Entry.Id);
        const MEntity Mesh = World.CreateEntity(MAssetRegistry::GetDisplayName(Entry));
        Mesh.Add<FTransformComponent>({});
        Mesh.Add<FStaticMeshComponent>({.Mesh = Entry.Id});
        return Mesh;
    }
    if (Entry.Kind != FWorldAssetKinds::Prefab && Entry.Kind != FWorldAssetKinds::Scene)
    {
        return {};
    }
    const TResult<MEntity> Instance = Editor.GetApplication().Get<MPrefabLibrary>().Instantiate(World, Entry.Id);
    return Instance.IsOk() ? Instance.GetValue() : MEntity();
}

bool FAssetPlacement::GetSprite(MEditor& Editor, const FAssetEntry& Entry, const FAssetEntry*& OutTexture,
    FVector2& OutSize, const FAssetEntry*& OutFlipbook)
{
    if (Entry.Kind == FAssetsAssetKinds::Texture)
    {
        // As large as the texture, a centimeter for each pixel
        const TSharedPtr<MTexture> Picture = FAssetThumbnails::FindPicture(Editor, Entry.Id);
        OutTexture = &Entry;
        OutSize = Picture.IsValid() ? Picture->GetSize() : FVector2{100.0f, 100.0f};
        OutFlipbook = nullptr;
        return true;
    }
    const FFlipbook* const Flipbook = Entry.Kind == FWorldAssetKinds::Flipbook ? Editor.GetApplication().Get<MFlipbookLibrary>().Find(Entry.Id) : nullptr;
    if (Flipbook == nullptr)
    {
        return false;
    }

    // A sprite of the flipbook's sheet, as large as one frame, that plays it
    const FAssetEntry* const Sheet = Editor.GetApplication().Get<MAssetRegistry>().Find(Flipbook->Texture);
    OutTexture = Sheet != nullptr ? Sheet : &Entry;
    OutSize = Flipbook->FrameSize;
    OutFlipbook = &Entry;
    return true;
}

const FAssetEntry* FAssetPlacement::FindDragged(MEditor& Editor, FStringView Payload)
{
    const TOptional<FAssetId> Id = FAssetId::Parse(Payload);
    return Id.IsSet() ? Editor.GetApplication().Get<MAssetRegistry>().Find(Id.GetValue()) : nullptr;
}

void FAssetPlacement::PlaceSprite(MEditor& Editor, const FAssetEntry& Entry, const FVector& Location, FVector2 Size,
    const FAssetEntry* Flipbook, MEntity Parent)
{
    // Named after the asset placed: the flipbook, or the texture
    const FString Name = MAssetRegistry::GetDisplayName(Flipbook != nullptr ? *Flipbook : Entry);
    if (Editor.IsPlaying())
    {
        // The play world keeps no history: the components go straight on
        const MEntity Sprite = Editor.AddEntity(Location);
        Sprite.SetName(Name);
        Sprite.Add<FSpriteComponent>({.Texture = Entry.Id, .Size = Size});
        if (Flipbook != nullptr)
        {
            Sprite.Add<FFlipbookComponent>({.Flipbook = Flipbook->Id});
        }
        return;
    }
    const MScopedTransaction Transaction(Editor.GetTransactions(), FString::Format("Place {}", Name), EChangeSource::Editor);
    const TOptional<FString> Reference = CreateEntity(Editor, Name, Location, Parent);
    if (!Reference.IsSet())
    {
        return;
    }
    AddComponent(Editor, *Reference, "Sprite");
    SetProperty(Editor, *Reference, "Sprite.Texture", FString::Format("\"{}\"", Entry.Id.ToString()));
    SetProperty(Editor, *Reference, "Sprite.Size", FString::Format("[{}, {}]", Size.X, Size.Y));
    if (Flipbook != nullptr)
    {
        AddComponent(Editor, *Reference, "Flipbook");
        SetProperty(Editor, *Reference, "Flipbook.Flipbook", FString::Format("\"{}\"", Flipbook->Id.ToString()));
    }
}

void FAssetPlacement::PlaceMesh(MEditor& Editor, const FAssetEntry& Entry, const FVector& Location, MEntity Parent)
{
    const FVector Place = GetRestingPoint(Editor, Entry, Location);
    const FString Name = MAssetRegistry::GetDisplayName(Entry);
    if (Editor.IsPlaying())
    {
        // The play world keeps no history: the component goes straight on
        const MEntity Mesh = Editor.AddEntity(Place);
        Mesh.SetName(Name);
        Mesh.Add<FStaticMeshComponent>({.Mesh = Entry.Id});
        return;
    }
    const MScopedTransaction Transaction(Editor.GetTransactions(), FString::Format("Place {}", Name), EChangeSource::Editor);
    const TOptional<FString> Reference = CreateEntity(Editor, Name, Place, Parent);
    if (!Reference.IsSet())
    {
        return;
    }
    AddComponent(Editor, *Reference, "StaticMesh");
    SetProperty(Editor, *Reference, "StaticMesh.Mesh", FString::Format("\"{}\"", Entry.Id.ToString()));
}

MCommandArguments FAssetPlacement::WithParent(MCommandArguments Arguments, MEntity Parent)
{
    if (Parent.IsValid())
    {
        Arguments.Set("parent", FWorldCommands::GetReference(Parent));
    }
    return Arguments;
}

TOptional<FString> FAssetPlacement::CreateEntity(MEditor& Editor, FStringView Name, const FVector& Location, MEntity Parent)
{
    const FString At = FString::Format("[{}, {}, {}]", Location.X, Location.Y, Location.Z);
    const TOptional<FCommandResult> Created = Editor.RunCommand(
        "entity.create", WithParent(MCommandArguments().Set("name", Name).Set("location", At), Parent));
    return Created.IsSet() ? TOptional<FString>(FWorldCommands::GetReference(FWorldCommands::GetResultEntity(Editor.GetTransactions().GetWorld(), *Created))) : TOptional<FString>();
}

void FAssetPlacement::AddComponent(MEditor& Editor, FStringView Reference, FStringView Component)
{
    (void)Editor.RunCommand("component.add", MCommandArguments().Set("entity", Reference).Set("component", Component));
}

void FAssetPlacement::SetProperty(MEditor& Editor, FStringView Reference, FStringView Path, FStringView Value)
{
    (void)Editor.RunCommand("property.set", MCommandArguments().Set("entity", Reference).Set("path", Path).Set("value", Value));
}

TResult<FAssetId> FAssetPlacement::FindAssetOf(MEntity Entity)
{
    if (!Entity.IsValid())
    {
        return MakeError("Select an entity first.");
    }
    if (const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>())
    {
        return Link->Prefab;
    }
    if (const FStaticMeshComponent* const Mesh = Entity.Find<FStaticMeshComponent>())
    {
        return Mesh->Mesh;
    }
    if (const FSpriteComponent* const Sprite = Entity.Find<FSpriteComponent>())
    {
        return Sprite->Texture;
    }
    if (const FFlipbookComponent* const Flipbook = Entity.Find<FFlipbookComponent>())
    {
        return Flipbook->Flipbook;
    }
    return MakeError("{} has no asset.", Entity.GetName());
}
