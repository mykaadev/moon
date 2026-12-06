#include "Common/Library/FAssetPlacement.h"

#include "Application/MApplication.h"
#include "Rendering/MRenderAssets.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommands.h"
#include "Common/Library/FAssetThumbnails.h"
#include "Components/Data/Components.h"
#include "FileSystem/Library/FPath.h"
#include "Flipbooks/Components/FlipbookComponents.h"
#include "Flipbooks/Data/FFlipbook.h"
#include "Flipbooks/MFlipbookLibrary.h"
#include "MEditor.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Rendering/MStaticMesh.h"
#include "World/MWorld.h"
#include "Rendering/MTexture.h"
#include "SceneEditing/MSceneDocument.h"
#include "Transactions/MScopedTransaction.h"

bool FAssetPlacement::CanPlace(MEditor& Editor, const FAssetEntry& Entry)
{
    switch (Entry.Type)
    {
    case EAssetType::Texture:
    case EAssetType::Mesh:
        return true;
    case EAssetType::Flipbook:
        return Editor.GetApplication().GetFlipbooks().Find(Entry.Id) != nullptr;
    case EAssetType::Prefab:
        return !Editor.IsPlaying();
    case EAssetType::Scene:
        return !Editor.IsPlaying() && FPath::Normalize(Entry.SourcePath) != FPath::Normalize(Editor.GetScene().GetSceneFile());
    default:
        return false;
    }
}

bool FAssetPlacement::Place(MEditor& Editor, const FAssetEntry& Entry, const FVector& Location)
{
    if (!CanPlace(Editor, Entry))
    {
        return false;
    }
    // In a prefab, under its root, where it was put: a prefab keeps one root
    const MEntity Parent = FindPrefabRoot(Editor);
    const FVector Local = Parent.IsValid() ? FTransform{Location, FQuat::Identity(), FVector::One()}.GetRelativeTo(Parent.Get<FTransformComponent>().World).Location : Location;
    const FAssetEntry* Texture = nullptr;
    const FAssetEntry* Flipbook = nullptr;
    FVector2 Size;
    if (GetSprite(Editor, Entry, Texture, Size, Flipbook))
    {
        PlaceSprite(Editor, *Texture, Local, Size, Flipbook, Parent);
        return true;
    }
    if (Entry.Type == EAssetType::Mesh)
    {
        PlaceMesh(Editor, Entry, Local, Parent);
        return true;
    }

    // A prefab or a scene, as an instance
    const FString At = FString::Format("[{:.0f}, {:.0f}, {:.0f}]", Local.X, Local.Y, Local.Z);
    const MScopedTransaction Transaction(Editor.GetTransactions(), FString::Format("Place {}", FPath::GetBaseFileName(Entry.SourcePath)), EChangeSource::Editor);
    MCommandArguments Arguments = MCommandArguments().Set("prefab", Entry.Id.ToString()).Set("location", At);
    if (Parent.IsValid())
    {
        Arguments.Set("parent", FWorldCommands::GetReference(Parent));
    }
    return Editor.RunCommand("prefab.place", Arguments).IsSet();
}

FVector FAssetPlacement::GetRestingPoint(MEditor& Editor, const FAssetEntry& Entry, const FVector& Location)
{
    if (Entry.Type != EAssetType::Mesh)
    {
        return Location;
    }
    MRenderAssets& Assets = Editor.GetApplication().GetRenderAssets();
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
    if (Editor.IsPlaying() || !Editor.GetScene().IsPrefab())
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
        const MEntity Sprite = World.CreateEntity(FPath::GetBaseFileName(Entry.SourcePath));
        Sprite.Add<FTransformComponent>({});
        Sprite.Add<FSpriteComponent>({.Texture = Texture->Id, .Size = Size});
        if (Flipbook != nullptr)
        {
            Sprite.Add<FFlipbookComponent>({.Flipbook = Flipbook->Id});
        }
        return Sprite;
    }
    if (Entry.Type == EAssetType::Mesh)
    {
        Editor.GetApplication().GetRenderAssets().RequestMesh(Entry.Id);
        const MEntity Mesh = World.CreateEntity(FPath::GetBaseFileName(Entry.SourcePath));
        Mesh.Add<FTransformComponent>({});
        Mesh.Add<FStaticMeshComponent>({.Mesh = Entry.Id});
        return Mesh;
    }
    if (Entry.Type != EAssetType::Prefab && Entry.Type != EAssetType::Scene)
    {
        return {};
    }
    const TResult<MEntity> Instance = Editor.GetApplication().GetPrefabs().Instantiate(World, Entry.Id);
    return Instance.IsOk() ? Instance.GetValue() : MEntity();
}

bool FAssetPlacement::GetSprite(MEditor& Editor, const FAssetEntry& Entry, const FAssetEntry*& OutTexture, FVector2& OutSize, const FAssetEntry*& OutFlipbook)
{
    if (Entry.Type == EAssetType::Texture)
    {
        // As large as the texture, a centimeter for each pixel
        const TSharedPtr<MTexture> Picture = FAssetThumbnails::FindPicture(Editor.GetThumbnails(), Editor, Entry.Id);
        OutTexture = &Entry;
        OutSize = Picture.IsValid() ? Picture->GetSize() : FVector2{100.0f, 100.0f};
        OutFlipbook = nullptr;
        return true;
    }
    const FFlipbook* const Flipbook = Entry.Type == EAssetType::Flipbook ? Editor.GetApplication().GetFlipbooks().Find(Entry.Id) : nullptr;
    if (Flipbook == nullptr)
    {
        return false;
    }

    // A sprite of the flipbook's sheet, as large as one frame, that plays it
    const FAssetEntry* const Sheet = Editor.GetApplication().GetAssetRegistry().Find(Flipbook->Texture);
    OutTexture = Sheet != nullptr ? Sheet : &Entry;
    OutSize = Flipbook->FrameSize;
    OutFlipbook = &Entry;
    return true;
}

const FAssetEntry* FAssetPlacement::FindDragged(MEditor& Editor, FStringView Payload)
{
    const TOptional<FAssetId> Id = FAssetId::Parse(Payload);
    return Id.IsSet() ? Editor.GetApplication().GetAssetRegistry().Find(Id.GetValue()) : nullptr;
}

void FAssetPlacement::PlaceSprite(MEditor& Editor, const FAssetEntry& Entry, const FVector& Location, FVector2 Size, const FAssetEntry* Flipbook, MEntity Parent)
{
    // Named after the asset placed: the flipbook, or the texture
    const FString Name = FPath::GetBaseFileName(Flipbook != nullptr ? Flipbook->SourcePath : Entry.SourcePath);
    if (Editor.IsPlaying())
    {
        // The play world keeps no history: the components go straight on
        const MEntity Sprite = Editor.AddEntity(Location);
        Sprite.Edit<FNameComponent>().Name = Name;
        Sprite.Add<FSpriteComponent>({.Texture = Entry.Id, .Size = Size});
        if (Flipbook != nullptr)
        {
            Sprite.Add<FFlipbookComponent>({.Flipbook = Flipbook->Id});
        }
        return;
    }
    const MScopedTransaction Transaction(Editor.GetTransactions(), FString::Format("Place {}", Name), EChangeSource::Editor);
    MCommandArguments Arguments = MCommandArguments().Set("name", Name).Set("location", FString::Format("[{}, {}, {}]", Location.X, Location.Y, Location.Z));
    if (Parent.IsValid())
    {
        Arguments.Set("parent", FWorldCommands::GetReference(Parent));
    }
    const TOptional<FCommandResult> Created = Editor.RunCommand("entity.create", Arguments);
    if (!Created.IsSet())
    {
        return;
    }
    const FString Reference = FWorldCommands::GetReference(Created->Entity);
    (void)Editor.RunCommand("component.add", MCommandArguments().Set("entity", Reference).Set("component", "Sprite"));
    (void)Editor.RunCommand("property.set", MCommandArguments().Set("entity", Reference).Set("path", "Sprite.Texture").Set("value", FString::Format("\"{}\"", Entry.Id.ToString())));
    (void)Editor.RunCommand("property.set", MCommandArguments().Set("entity", Reference).Set("path", "Sprite.Size").Set("value", FString::Format("[{}, {}]", Size.X, Size.Y)));
    if (Flipbook != nullptr)
    {
        (void)Editor.RunCommand("component.add", MCommandArguments().Set("entity", Reference).Set("component", "Flipbook"));
        (void)Editor.RunCommand("property.set", MCommandArguments().Set("entity", Reference).Set("path", "Flipbook.Flipbook").Set("value", FString::Format("\"{}\"", Flipbook->Id.ToString())));
    }
}

void FAssetPlacement::PlaceMesh(MEditor& Editor, const FAssetEntry& Entry, const FVector& Location, MEntity Parent)
{
    const FVector Place = GetRestingPoint(Editor, Entry, Location);
    const FString Name = FPath::GetBaseFileName(Entry.SourcePath);
    if (Editor.IsPlaying())
    {
        // The play world keeps no history: the component goes straight on
        const MEntity Mesh = Editor.AddEntity(Place);
        Mesh.Edit<FNameComponent>().Name = Name;
        Mesh.Add<FStaticMeshComponent>({.Mesh = Entry.Id});
        return;
    }
    const MScopedTransaction Transaction(Editor.GetTransactions(), FString::Format("Place {}", Name), EChangeSource::Editor);
    MCommandArguments Arguments = MCommandArguments().Set("name", Name).Set("location", FString::Format("[{}, {}, {}]", Place.X, Place.Y, Place.Z));
    if (Parent.IsValid())
    {
        Arguments.Set("parent", FWorldCommands::GetReference(Parent));
    }
    const TOptional<FCommandResult> Created = Editor.RunCommand("entity.create", Arguments);
    if (!Created.IsSet())
    {
        return;
    }
    const FString Reference = FWorldCommands::GetReference(Created->Entity);
    (void)Editor.RunCommand("component.add", MCommandArguments().Set("entity", Reference).Set("component", "StaticMesh"));
    (void)Editor.RunCommand("property.set", MCommandArguments().Set("entity", Reference).Set("path", "StaticMesh.Mesh").Set("value", FString::Format("\"{}\"", Entry.Id.ToString())));
}
