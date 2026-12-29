#include "Editor/Common/Libraries/LAssetPlacementLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Authoring/Transactions/Objects/MScopedTransaction.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Reflection/Libraries/LPropertyPathsLibrary.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/Thumbnails/Tools/MAssetThumbnailsTool.h"
#include "EditorFramework/EditorRegistries/Registries/MAssetEditorRegistry.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Sprites/Subsystems/SSpriteSheetsSubsystem.h"
#include "World/Types/FScenePlane.h"
#include "World/Types/FWorldAssetTypes.h"

static constexpr FLogCategory LogPlacement = FLogCategory("Editor");

bool LAssetPlacementLibrary::CanPlace(MEditor& Editor, const FAssetEntry& Entry)
{
    if (Entry.Type == FWorldAssetTypes::Prefab || Entry.Type == FWorldAssetTypes::Scene)
    {
        return !Editor.IsPlaying() && Editor.GetActiveFile().CheckCanHold(Entry.Id).IsOk();
    }
    return FindPlaced(Editor, Entry).IsSet();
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
        PlaceEntity(Editor, *Placed, Local + FVector(0.0f, 0.0f, Placed->Lift), Parent);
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
    const TOptional<FPlacedEntity> Placed = FindPlaced(Editor, Entry);
    return Location + FVector(0.0f, 0.0f, Placed.IsSet() ? Placed->Lift : 0.0f);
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
    const FAssetEditorDesc* const Desc = Editor.GetApplication().GetRegistries().GetRegistry<MAssetEditorRegistry>().FindDesc(Entry.Type);
    return Desc != nullptr && Desc->GetPlaced ? Desc->GetPlaced(Editor, Entry) : TOptional<FPlacedEntity>();
}

FPlacedEntity LAssetPlacementLibrary::MakeSprite(MEditor& Editor, const FAssetEntry& Entry, FStringView Name)
{
    SSpriteSheetsSubsystem& Sheets = Editor.GetApplication().GetSubsystem<SSpriteSheetsSubsystem>();
    const TSharedPtr<ATextureAsset> Picture = Editor.GetTool<MAssetThumbnailsTool>().FindPicture(Entry.Id);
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

TResult<FAssetId> LAssetPlacementLibrary::FindAssetOf(MEditor& Editor, FEntity Entity)
{
    if (!Entity.IsValid())
    {
        return MakeError("Select an entity first.");
    }
    if (const CPrefabLinkComponent* const Link = Entity.FindComponent<CPrefabLinkComponent>())
    {
        return Link->Prefab;
    }

    // The asset that places a component like this one. The last component says the most: an animation set more than the
    // flipbook that it plays now, and that more than its picture
    MApplication& Application = Editor.GetApplication();
    const MAssetRegistry& Registry = Application.GetSubsystem<MAssetRegistry>();
    const MAssetEditorRegistry& Editors = Application.GetRegistries().GetRegistry<MAssetEditorRegistry>();
    FAssetId Found;
    for (const FComponentPart& Part : Application.GetComponentTypes().GetParts(Entity))
    {
        for (const FPropertyInfo& Property : Part.Type->Struct->Properties)
        {
            const FAssetEditorDesc* const Desc = Property.Type == EPropertyType::AssetId && !Property.AssetType.IsEmpty() ? Editors.FindDesc(FName::FromRuntime(Property.AssetType)) : nullptr;
            const FAssetId Asset = Desc != nullptr && Desc->GetPlaced ? *static_cast<const FAssetId*>(Property.GetAddress(Part.Object)) : FAssetId();
            if (!Asset.IsValid())
            {
                continue;
            }

            // Another use of such an asset, such as the picture of a light, is not what the entity shows
            const FAssetEntry* const Entry = Registry.FindAsset(Asset);
            const TOptional<FPlacedEntity> Placed = Entry != nullptr ? Desc->GetPlaced(Editor, *Entry) : TOptional<FPlacedEntity>();
            const FString Path = FString::Format("{}.{}", MComponentRegistry::GetKey(*Part.Type->Struct), Property.Name);
            if (!Placed.IsSet() || Placed->Values.ContainsByPredicate([&Path](const FPlacedValue& Value) { return Value.Path == Path; }))
            {
                Found = Asset;
            }
        }
    }
    return Found.IsValid() ? TResult<FAssetId>(Found) : TResult<FAssetId>(MakeError("{} has no asset.", Entity.GetName()));
}
