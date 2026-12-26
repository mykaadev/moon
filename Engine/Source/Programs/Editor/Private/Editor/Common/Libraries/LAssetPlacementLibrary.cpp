#include "Editor/Common/Libraries/LAssetPlacementLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Authoring/Transactions/Objects/MScopedTransaction.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Reflection/Libraries/LPropertyPathsLibrary.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/Thumbnails/Libraries/LAssetThumbnailsLibrary.h"
#include "EditorFramework/EditorRegistries/Registries/MAssetEditorRegistry.h"
#include "Rendering/Assets/AStaticMeshAsset.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Flipbooks/Components/CFlipbookComponent.h"
#include "World/Flipbooks/Subsystems/SFlipbookLibrarySubsystem.h"
#include "World/Flipbooks/Types/FFlipbook.h"
#include "World/Objects/MWorld.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Sprites/Subsystems/SSpriteSheetsSubsystem.h"
#include "World/Types/FScenePlane.h"
#include "World/Types/FWorldAssetTypes.h"

static constexpr FLogCategory LogPlacement = FLogCategory("Editor");

bool LAssetPlacementLibrary::CanPlace(MEditor& Editor, const FAssetEntry& Entry)
{
    if (Entry.Type == FAssetsAssetTypes::Texture || Entry.Type == FAssetsAssetTypes::Mesh)
    {
        return true;
    }
    if (Entry.Type == FWorldAssetTypes::Flipbook)
    {
        return Editor.GetApplication().GetSubsystem<SFlipbookLibrarySubsystem>().FindFlipbook(Entry.Id) != nullptr;
    }
    if (Entry.Type == FWorldAssetTypes::Prefab || Entry.Type == FWorldAssetTypes::Scene)
    {
        return !Editor.IsPlaying() && Editor.GetActiveFile().CheckCanHold(Entry.Id).IsOk();
    }
    const FAssetEditorDesc* const Desc = Editor.GetApplication().GetRegistries().GetRegistry<MAssetEditorRegistry>().FindDesc(Entry.Type);
    return Desc != nullptr && Desc->GetPlaced.IsSet() && Desc->GetPlaced(Editor, Entry).IsSet();
}

bool LAssetPlacementLibrary::Place(MEditor& Editor, const FAssetEntry& Entry, const FVector& Location)
{
    if (!CanPlace(Editor, Entry))
    {
        return false;
    }
    // In a prefab, under its root, where it was put: a prefab keeps one root
    const FEntity Parent = FindPrefabRoot(Editor);
    const FVector Local = ToLocal(Location, Parent);
    if (TOptional<FPlacedEntity> Placed = FindPlaced(Editor, Entry); Placed.IsSet())
    {
        SetUpright(Editor, *Placed);
        PlaceEntity(Editor, *Placed, GetRestingPoint(Editor, Entry, Local), Parent);
        return true;
    }

    // A prefab or a scene, as an instance
    const FString At = FString::Format("[{:.0f}, {:.0f}, {:.0f}]", Local.X, Local.Y, Local.Z);
    FCommandArguments Arguments;
    Arguments.SetArgument("prefab", Entry.Id.ToString()).SetArgument("location", At);
    if (Parent.IsValid())
    {
        Arguments.SetArgument("parent", LWorldCommandsLibrary::GetReference(Parent));
    }
    const MScopedTransaction Transaction(Editor.GetTransactions(),
        FString::Format("Place {}", MAssetRegistry::GetDisplayName(Entry)), EChangeSource::Editor);
    return Editor.RunCommand("prefab.place", Arguments).IsSet();
}

void LAssetPlacementLibrary::PlacePiece(MEditor& Editor, const FAssetEntry& Entry, FStringView Name, const FVector& Location)
{
    const FEntity Parent = FindPrefabRoot(Editor);
    FPlacedEntity Sprite = MakeSprite(Editor, Entry, Name);
    SetUpright(Editor, Sprite);
    PlaceEntity(Editor, Sprite, ToLocal(Location, Parent), Parent);
}

FVector LAssetPlacementLibrary::ToLocal(const FVector& Location, FEntity Parent)
{
    if (!Parent.IsValid())
    {
        return Location;
    }
    return FTransform(Location, FQuat::Identity(), FVector::One()).GetRelativeTo(Parent.GetComponent<CTransformComponent>().World).Location;
}

FVector LAssetPlacementLibrary::GetRestingPoint(MEditor& Editor, const FAssetEntry& Entry, const FVector& Location)
{
    if (Entry.Type != FAssetsAssetTypes::Mesh)
    {
        return Location;
    }
    SRenderAssetsSubsystem& Assets = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>();
    const TSharedPtr<AStaticMeshAsset> Loaded = Assets.FindMesh(Entry.Id);
    if (!Loaded.IsValid())
    {
        Assets.RequestMesh(Entry.Id);
        return Location;
    }
    return Location - FVector(0.0f, 0.0f, LMathLibrary::Min(Loaded->GetBoundsMin().Z, 0.0f));
}

FEntity LAssetPlacementLibrary::FindPrefabRoot(MEditor& Editor)
{
    if (Editor.IsPlaying() || !Editor.GetActiveFile().IsPrefab())
    {
        return {};
    }
    FEntity Root;
    Editor.GetShownWorld().Each<CTransformComponent>(
        [&Root](FEntity Entity, const CTransformComponent&)
    {
        if (!Root.IsValid() && !Entity.GetParent().IsValid())
        {
            Root = Entity;
        }
    });
    return Root;
}

FEntity LAssetPlacementLibrary::BuildPreview(MEditor& Editor, const FAssetEntry& Entry, MWorld& World)
{
    if (TOptional<FPlacedEntity> Placed = FindPlaced(Editor, Entry); Placed.IsSet())
    {
        SetUpright(Editor, *Placed);
        if (Entry.Type == FAssetsAssetTypes::Mesh)
        {
            Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>().RequestMesh(Entry.Id);
        }
        const FEntity Entity = World.CreateEntity(Placed->Name);
        Entity.AddComponent<CTransformComponent>({});
        Fill(Entity, *Placed, Editor.GetApplication().GetComponentTypes());
        World.RefreshTransforms();
        return Entity;
    }
    if (Entry.Type != FWorldAssetTypes::Prefab && Entry.Type != FWorldAssetTypes::Scene)
    {
        return {};
    }
    const TResult<FEntity> Instance = Editor.GetApplication().GetSubsystem<SPrefabLibrarySubsystem>().Instantiate(World, Entry.Id);

    // No update runs in the preview's world
    World.RefreshTransforms();
    return Instance.IsOk() ? Instance.GetValue() : FEntity();
}

TOptional<FPlacedEntity> LAssetPlacementLibrary::FindPlaced(MEditor& Editor, const FAssetEntry& Entry)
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
    if (const FFlipbook* const Flipbook = Entry.Type == FWorldAssetTypes::Flipbook ? Editor.GetApplication().GetSubsystem<SFlipbookLibrarySubsystem>().FindFlipbook(Entry.Id) : nullptr)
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
    const FAssetEditorDesc* const Desc = Editor.GetApplication().GetRegistries().GetRegistry<MAssetEditorRegistry>().FindDesc(Entry.Type);
    return Desc != nullptr && Desc->GetPlaced.IsSet() ? Desc->GetPlaced(Editor, Entry) : TOptional<FPlacedEntity>();
}

FPlacedEntity LAssetPlacementLibrary::MakeSprite(MEditor& Editor, const FAssetEntry& Entry, FStringView Name)
{
    SSpriteSheetsSubsystem& Sheets = Editor.GetApplication().GetSubsystem<SSpriteSheetsSubsystem>();
    const TSharedPtr<ATextureAsset> Picture = LAssetThumbnailsLibrary::FindPicture(Editor, Entry.Id);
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

void LAssetPlacementLibrary::SetUpright(MEditor& Editor, FPlacedEntity& Placed)
{
    // The width of a picture goes along the way that its entity looks, which is up in a top-down scene. In a prefab the root decides
    const FQuat Upright = FScenePlane::Of(Editor.GetShownWorld()).FromPlaneAngle(0.0f);
    if (!Placed.Components.Contains("Sprite") || Upright.Equals(FQuat::Identity()) || FindPrefabRoot(Editor).IsValid())
    {
        return;
    }
    Placed.SetValue("Transform.Local.Rotation", FString::Format("[{}, {}, {}, {}]", Upright.X, Upright.Y, Upright.Z, Upright.W));
}

void LAssetPlacementLibrary::Fill(FEntity Entity, const FPlacedEntity& Placed, const MComponentRegistry& Types)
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
        const TResult<FPropertyTarget> Target = Part.IsSet() ? LPropertyPathsLibrary::Find(*Part->Type->Struct, Part->Object, Value.Path.Mid(Dot + 1)) : MakeError("no component");
        if (Target.IsError() || LPropertyTextLibrary::ReadValue(*Target->Property, Target->Property->GetAddress(Target->Object), Value.Value).IsError())
        {
            LLogLibrary::Warning(LogPlacement, "'{}' cannot be set to {}.", Value.Path, Value.Value);
        }
    }
    Entity.MarkChanged();
    for (const FPlacedEntity& Each : Placed.Children)
    {
        const FEntity Child = Entity.GetWorld()->CreateEntity(Each.Name);
        Child.AddComponent<CTransformComponent>({});
        (void)Child.SetParent(Entity);
        Fill(Child, Each, Types);
    }
}

const FAssetEntry* LAssetPlacementLibrary::FindDragged(MEditor& Editor, FStringView Payload)
{
    const TOptional<FAssetId> Id = FAssetId::Parse(Payload);
    return Id.IsSet() ? Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Id.GetValue()) : nullptr;
}

void LAssetPlacementLibrary::PlaceEntity(MEditor& Editor, const FPlacedEntity& Placed, const FVector& Location, FEntity Parent)
{
    if (Editor.IsPlaying())
    {
        // The play world keeps no history: the components go straight on
        const FEntity Entity = Editor.AddEntity(Location);
        Entity.SetName(Placed.Name);
        Fill(Entity, Placed, Editor.GetApplication().GetComponentTypes());
        return;
    }
    const MScopedTransaction Transaction(Editor.GetTransactions(), FString::Format("Place {}", Placed.Name), EChangeSource::Editor);
    if (const FEntity Entity = Create(Editor, Placed, Location, Parent.IsValid() ? LWorldCommandsLibrary::GetReference(Parent) : FString()); Entity.IsValid())
    {
        // Not the last of its parts, which was made after it
        Editor.Select(Entity);
    }
}

FEntity LAssetPlacementLibrary::Create(MEditor& Editor, const FPlacedEntity& Placed, const FVector& Location, FStringView Parent)
{
    FCommandArguments Arguments;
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
    const FEntity Entity = LWorldCommandsLibrary::GetResultEntity(Editor.GetTransactions().GetWorld(), *Created);
    const FString Reference = LWorldCommandsLibrary::GetReference(Entity);
    for (const FString& Component : Placed.Components)
    {
        (void)Editor.RunCommand("component.add", FCommandArguments().SetArgument("entity", Reference).SetArgument("component", Component));
    }
    for (const FPlacedValue& Value : Placed.Values)
    {
        (void)Editor.RunCommand("property.set", FCommandArguments().SetArgument("entity", Reference).SetArgument("path", Value.Path).SetArgument("value", Value.Value));
    }
    for (const FPlacedEntity& Child : Placed.Children)
    {
        (void)Create(Editor, Child, FVector(), Reference);
    }
    return Entity;
}

TResult<FAssetId> LAssetPlacementLibrary::FindAssetOf(MApplication& Application, FEntity Entity)
{
    if (!Entity.IsValid())
    {
        return MakeError("Select an entity first.");
    }
    if (const CPrefabLinkComponent* const Link = Entity.FindComponent<CPrefabLinkComponent>())
    {
        return Link->Prefab;
    }

    // What a module places as an entity, such as an animation set, says more than the picture that it shows now
    const MAssetEditorRegistry& Editors = Application.GetRegistries().GetRegistry<MAssetEditorRegistry>();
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
    if (const CStaticMeshComponent* const Mesh = Entity.FindComponent<CStaticMeshComponent>())
    {
        return Mesh->Mesh;
    }
    if (const CFlipbookComponent* const Flipbook = Entity.FindComponent<CFlipbookComponent>())
    {
        return Flipbook->Flipbook;
    }
    if (const CSpriteComponent* const Sprite = Entity.FindComponent<CSpriteComponent>())
    {
        return Sprite->Texture;
    }
    return MakeError("{} has no asset.", Entity.GetName());
}
