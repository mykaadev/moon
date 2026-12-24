#include "Common/Library/FAssetPlacement.h"

#include "Application/MApplication.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommands.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "EditorRegistries/MAssetEditors.h"
#include "Flipbooks/Components/FlipbookComponents.h"
#include "Flipbooks/Data/FFlipbook.h"
#include "Flipbooks/MFlipbookLibrary.h"
#include "MEditor.h"
#include "Modules/MRegistries.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Reflection/Library/FPropertyPaths.h"
#include "Reflection/Library/FPropertyText.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MStaticMesh.h"
#include "Rendering/MTexture.h"
#include "SceneEditing/MSceneDocument.h"
#include "Sprites/MSpriteSheets.h"
#include "Thumbnails/Library/FAssetThumbnails.h"
#include "Transactions/MScopedTransaction.h"
#include "World/FScenePlane.h"
#include "World/FWorldAssetTypes.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogPlacement = FLogCategory("Editor");

bool FAssetPlacement::CanPlace(MEditor& Editor, const FAssetEntry& Entry)
{
    if (Entry.Type == FAssetsAssetTypes::Texture || Entry.Type == FAssetsAssetTypes::Mesh)
    {
        return true;
    }
    if (Entry.Type == FWorldAssetTypes::Flipbook)
    {
        return Editor.GetApplication().GetSubsystem<MFlipbookLibrary>().FindFlipbook(Entry.Id) != nullptr;
    }
    if (Entry.Type == FWorldAssetTypes::Prefab || Entry.Type == FWorldAssetTypes::Scene)
    {
        return !Editor.IsPlaying() && Editor.GetActiveFile().CheckCanHold(Entry.Id).IsOk();
    }
    const FAssetEditorDesc* const Desc = Editor.GetApplication().GetRegistries().GetRegistry<MAssetEditors>().FindDesc(Entry.Type);
    return Desc != nullptr && Desc->GetPlaced.IsSet() && Desc->GetPlaced(Editor, Entry).IsSet();
}

bool FAssetPlacement::Place(MEditor& Editor, const FAssetEntry& Entry, const FVector& Location)
{
    if (!CanPlace(Editor, Entry))
    {
        return false;
    }
    // In a prefab, under its root, where it was put: a prefab keeps one root
    const MEntity Parent = FindPrefabRoot(Editor);
    const FVector Local = ToLocal(Location, Parent);
    if (TOptional<FPlacedEntity> Placed = FindPlaced(Editor, Entry); Placed.IsSet())
    {
        SetUpright(Editor, *Placed);
        PlaceEntity(Editor, *Placed, GetRestingPoint(Editor, Entry, Local), Parent);
        return true;
    }

    // A prefab or a scene, as an instance
    const FString At = FString::Format("[{:.0f}, {:.0f}, {:.0f}]", Local.X, Local.Y, Local.Z);
    MCommandArguments Arguments;
    Arguments.SetArgument("prefab", Entry.Id.ToString()).SetArgument("location", At);
    if (Parent.IsValid())
    {
        Arguments.SetArgument("parent", FWorldCommands::GetReference(Parent));
    }
    const MScopedTransaction Transaction(Editor.GetTransactions(),
        FString::Format("Place {}", MAssetRegistry::GetDisplayName(Entry)), EChangeSource::Editor);
    return Editor.RunCommand("prefab.place", Arguments).IsSet();
}

void FAssetPlacement::PlacePiece(MEditor& Editor, const FAssetEntry& Entry, FStringView Name, const FVector& Location)
{
    const MEntity Parent = FindPrefabRoot(Editor);
    FPlacedEntity Sprite = MakeSprite(Editor, Entry, Name);
    SetUpright(Editor, Sprite);
    PlaceEntity(Editor, Sprite, ToLocal(Location, Parent), Parent);
}

FVector FAssetPlacement::ToLocal(const FVector& Location, MEntity Parent)
{
    if (!Parent.IsValid())
    {
        return Location;
    }
    return FTransform(Location, FQuat::Identity(), FVector::One()).GetRelativeTo(Parent.GetComponent<FTransformComponent>().World).Location;
}

FVector FAssetPlacement::GetRestingPoint(MEditor& Editor, const FAssetEntry& Entry, const FVector& Location)
{
    if (Entry.Type != FAssetsAssetTypes::Mesh)
    {
        return Location;
    }
    MRenderAssets& Assets = Editor.GetApplication().GetSubsystem<MRenderAssets>();
    const TSharedPtr<MStaticMesh> Loaded = Assets.FindMesh(Entry.Id);
    if (!Loaded.IsValid())
    {
        Assets.RequestMesh(Entry.Id);
        return Location;
    }
    return Location - FVector(0.0f, 0.0f, FMath::Min(Loaded->GetBoundsMin().Z, 0.0f));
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
    if (TOptional<FPlacedEntity> Placed = FindPlaced(Editor, Entry); Placed.IsSet())
    {
        SetUpright(Editor, *Placed);
        if (Entry.Type == FAssetsAssetTypes::Mesh)
        {
            Editor.GetApplication().GetSubsystem<MRenderAssets>().RequestMesh(Entry.Id);
        }
        const MEntity Entity = World.CreateEntity(Placed->Name);
        Entity.AddComponent<FTransformComponent>({});
        Fill(Entity, *Placed, Editor.GetApplication().GetComponentTypes());
        World.RefreshTransforms();
        return Entity;
    }
    if (Entry.Type != FWorldAssetTypes::Prefab && Entry.Type != FWorldAssetTypes::Scene)
    {
        return {};
    }
    const TResult<MEntity> Instance = Editor.GetApplication().GetSubsystem<MPrefabLibrary>().Instantiate(World, Entry.Id);

    // No update runs in the preview's world
    World.RefreshTransforms();
    return Instance.IsOk() ? Instance.GetValue() : MEntity();
}

TOptional<FPlacedEntity> FAssetPlacement::FindPlaced(MEditor& Editor, const FAssetEntry& Entry)
{
    if (Entry.Type == FAssetsAssetTypes::Texture)
    {
        return MakeSprite(Editor, Entry, "");
    }
    if (Entry.Type == FAssetsAssetTypes::Mesh)
    {
        FPlacedEntity Mesh;
        Mesh.Name = MAssetRegistry::GetDisplayName(Entry);
        Mesh.AddComponent("StaticMesh");
        Mesh.SetText("StaticMesh.Mesh", Entry.Id.ToString());
        return Mesh;
    }
    if (const FFlipbook* const Flipbook = Entry.Type == FWorldAssetTypes::Flipbook ? Editor.GetApplication().GetSubsystem<MFlipbookLibrary>().FindFlipbook(Entry.Id) : nullptr)
    {
        // A sprite that plays the flipbook. Frames may differ in size, and each one shows as large as it is
        FPlacedEntity Sprite;
        if (const FAssetEntry* const Sheet = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Flipbook->Texture))
        {
            Sprite = MakeSprite(Editor, *Sheet, Flipbook->Frames.IsEmpty() ? FStringView() : FStringView(Flipbook->Frames[0].Piece));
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
    }
    const FAssetEditorDesc* const Desc = Editor.GetApplication().GetRegistries().GetRegistry<MAssetEditors>().FindDesc(Entry.Type);
    return Desc != nullptr && Desc->GetPlaced.IsSet() ? Desc->GetPlaced(Editor, Entry) : TOptional<FPlacedEntity>();
}

FPlacedEntity FAssetPlacement::MakeSprite(MEditor& Editor, const FAssetEntry& Entry, FStringView Name)
{
    MSpriteSheets& Sheets = Editor.GetApplication().GetSubsystem<MSpriteSheets>();
    const TSharedPtr<MTexture> Picture = FAssetThumbnails::FindPicture(Editor, Entry.Id);
    const FSpritePiece* const Piece = Sheets.FindPiece(Entry.Id, FString(Name));
    const FVector2 Whole = Picture.IsValid() ? Picture->GetSize() : FVector2(100.0f, 100.0f);
    const FVector2 Size = (Piece != nullptr ? Piece->Size : Whole) * Sheets.FindSheet(Entry.Id).PixelSize;
    FPlacedEntity Sprite;
    Sprite.Name = Piece != nullptr ? Piece->Name : MAssetRegistry::GetDisplayName(Entry);
    Sprite.AddComponent("Sprite");
    Sprite.SetText("Sprite.Texture", Entry.Id.ToString());
    Sprite.SetValue("Sprite.Size", FString::Format("[{}, {}]", Size.X, Size.Y));
    if (Piece != nullptr)
    {
        Sprite.SetText("Sprite.Piece", Piece->Name);
    }
    return Sprite;
}

void FAssetPlacement::SetUpright(MEditor& Editor, FPlacedEntity& Placed)
{
    // The width of a picture goes along the way that its entity looks, which is up in a top-down scene. In a prefab the root decides
    const FQuat Upright = FScenePlane::Of(Editor.GetShownWorld()).FromPlaneAngle(0.0f);
    if (!Placed.Components.Contains("Sprite") || Upright.Equals(FQuat::Identity()) || FindPrefabRoot(Editor).IsValid())
    {
        return;
    }
    Placed.SetValue("Transform.Local.Rotation", FString::Format("[{}, {}, {}, {}]", Upright.X, Upright.Y, Upright.Z, Upright.W));
}

void FAssetPlacement::Fill(MEntity Entity, const FPlacedEntity& Placed, const MComponentRegistry& Types)
{
    for (const FString& Component : Placed.Components)
    {
        (void)Types.FindOrAddPart(Entity, Component);
    }
    for (const FPlacedValue& Value : Placed.Values)
    {
        // The component, then the path in it
        const int32 Dot = Value.Path.Find(".");
        const TOptional<FComponentPart> Part = Types.FindPart(Entity, Value.Path.Left(Dot));
        const TResult<FPropertyTarget> Target = Part.IsSet() ? FPropertyPaths::Find(*Part->Type->Struct, Part->Object, Value.Path.Mid(Dot + 1)) : MakeError("no component");
        if (Target.IsError() || FPropertyText::ReadValue(*Target->Property, Target->Property->GetAddress(Target->Object), Value.Value).IsError())
        {
            FLog::Warning(LogPlacement, "'{}' cannot be set to {}.", Value.Path, Value.Value);
        }
    }
    Entity.MarkChanged();
    for (const FPlacedEntity& Each : Placed.Children)
    {
        const MEntity Child = Entity.GetWorld()->CreateEntity(Each.Name);
        Child.AddComponent<FTransformComponent>({});
        (void)Child.SetParent(Entity);
        Fill(Child, Each, Types);
    }
}

const FAssetEntry* FAssetPlacement::FindDragged(MEditor& Editor, FStringView Payload)
{
    const TOptional<FAssetId> Id = FAssetId::Parse(Payload);
    return Id.IsSet() ? Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Id.GetValue()) : nullptr;
}

void FAssetPlacement::PlaceEntity(MEditor& Editor, const FPlacedEntity& Placed, const FVector& Location, MEntity Parent)
{
    if (Editor.IsPlaying())
    {
        // The play world keeps no history: the components go straight on
        const MEntity Entity = Editor.AddEntity(Location);
        Entity.SetName(Placed.Name);
        Fill(Entity, Placed, Editor.GetApplication().GetComponentTypes());
        return;
    }
    const MScopedTransaction Transaction(Editor.GetTransactions(), FString::Format("Place {}", Placed.Name), EChangeSource::Editor);
    if (const MEntity Entity = Create(Editor, Placed, Location, Parent.IsValid() ? FWorldCommands::GetReference(Parent) : FString()); Entity.IsValid())
    {
        // Not the last of its parts, which was made after it
        Editor.Select(Entity);
    }
}

MEntity FAssetPlacement::Create(MEditor& Editor, const FPlacedEntity& Placed, const FVector& Location, FStringView Parent)
{
    MCommandArguments Arguments;
    Arguments.SetArgument("name", Placed.Name).SetArgument("location", FString::Format("[{}, {}, {}]", Location.X, Location.Y, Location.Z));
    if (!Parent.IsEmpty())
    {
        Arguments.SetArgument("parent", Parent);
    }
    const TOptional<FCommandResult> Created = Editor.RunCommand("entity.create", Arguments);
    if (!Created.IsSet())
    {
        return {};
    }
    const MEntity Entity = FWorldCommands::GetResultEntity(Editor.GetTransactions().GetWorld(), *Created);
    const FString Reference = FWorldCommands::GetReference(Entity);
    for (const FString& Component : Placed.Components)
    {
        (void)Editor.RunCommand("component.add", MCommandArguments().SetArgument("entity", Reference).SetArgument("component", Component));
    }
    for (const FPlacedValue& Value : Placed.Values)
    {
        (void)Editor.RunCommand("property.set", MCommandArguments().SetArgument("entity", Reference).SetArgument("path", Value.Path).SetArgument("value", Value.Value));
    }
    for (const FPlacedEntity& Child : Placed.Children)
    {
        (void)Create(Editor, Child, FVector(), Reference);
    }
    return Entity;
}

TResult<FAssetId> FAssetPlacement::FindAssetOf(MApplication& Application, MEntity Entity)
{
    if (!Entity.IsValid())
    {
        return MakeError("Select an entity first.");
    }
    if (const FPrefabLinkComponent* const Link = Entity.FindComponent<FPrefabLinkComponent>())
    {
        return Link->Prefab;
    }

    // What a module places as an entity, such as an animation set, says more than the picture that it shows now
    const MAssetEditors& Editors = Application.GetRegistries().GetRegistry<MAssetEditors>();
    for (const FComponentPart& Part : Application.GetComponentTypes().GetParts(Entity))
    {
        for (const FPropertyInfo& Property : Part.Type->Struct->Properties)
        {
            const FAssetEditorDesc* const Desc = Property.Type == EPropertyType::AssetId && !Property.AssetType.IsEmpty() ? Editors.FindDesc(FName::FromRuntime(Property.AssetType)) : nullptr;
            if (Desc != nullptr && Desc->GetPlaced)
            {
                if (const FAssetId Asset = *static_cast<const FAssetId*>(Property.GetAddress(Part.Object)); Asset.IsValid())
                {
                    return Asset;
                }
            }
        }
    }
    if (const FStaticMeshComponent* const Mesh = Entity.FindComponent<FStaticMeshComponent>())
    {
        return Mesh->Mesh;
    }
    if (const FFlipbookComponent* const Flipbook = Entity.FindComponent<FFlipbookComponent>())
    {
        return Flipbook->Flipbook;
    }
    if (const FSpriteComponent* const Sprite = Entity.FindComponent<FSpriteComponent>())
    {
        return Sprite->Texture;
    }
    return MakeError("{} has no asset.", Entity.GetName());
}
