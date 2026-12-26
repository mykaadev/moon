#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/EditorRegistries/Types/FPlacedEntity.h"
#include "World/Types/FEntity.h"

// Places assets in the shown world, each as one undo step made of the same commands
class LAssetPlacementLibrary final
{
public: // Functions
    LAssetPlacementLibrary() = delete;

    /** True when Entry can be placed in the shown world now */
    [[nodiscard]] static bool CanPlace(class MEditor& Editor, const struct FAssetEntry& Entry);

    /** Places Entry at Location in the shown world; false when it cannot be placed */
    static bool Place(class MEditor& Editor, const struct FAssetEntry& Entry, const FVector& Location);

    /** Places a sprite of the piece Name of the texture Entry at Location */
    static void PlacePiece(class MEditor& Editor, const struct FAssetEntry& Entry, FStringView Name, const FVector& Location);

    /** Adds to World what placing Entry adds, outside undo; returns its root */
    static FEntity BuildPreview(class MEditor& Editor, const struct FAssetEntry& Entry, class MWorld& World);

    /** The asset a drag carries, by the id it carries; null when no asset has it */
    [[nodiscard]] static const struct FAssetEntry* FindDragged(class MEditor& Editor, FStringView Payload);

    /** The asset Entity shows with Show in Content Browser, or the reason when there is none */
    [[nodiscard]] static TResult<FAssetId> FindAssetOf(class MApplication& Application, FEntity Entity);

    /** The root of the prefab open in the editor, which placed things go under */
    [[nodiscard]] static FEntity FindPrefabRoot(class MEditor& Editor);

    /** Where Entry rests when placed at Location; a loaded mesh is lifted by its depth */
    [[nodiscard]] static FVector GetRestingPoint(class MEditor& Editor, const struct FAssetEntry& Entry, const FVector& Location);

private: // Functions
    /** The entities that Entry places; unset for a prefab or a scene, which places an instance, and for an asset that places nothing */
    [[nodiscard]] static TOptional<FPlacedEntity> FindPlaced(class MEditor& Editor, const struct FAssetEntry& Entry);

    /** The sprite of the piece Name of the texture Entry, or of all of it without one */
    [[nodiscard]] static FPlacedEntity MakeSprite(class MEditor& Editor, const struct FAssetEntry& Entry, FStringView Name);

    /** Turns a sprite so that its picture stands in the scene as it does in its file */
    static void SetUpright(class MEditor& Editor, FPlacedEntity& Placed);

    /** Gives Entity the components and the children of Placed, outside undo */
    static void Fill(FEntity Entity, const FPlacedEntity& Placed, const class MComponentRegistry& Types);

    /** Places Placed at Location under Parent, as one undo step while the game does not play */
    static void PlaceEntity(class MEditor& Editor, const FPlacedEntity& Placed, const FVector& Location, FEntity Parent);

    /** Runs the commands that create Placed at Location under the entity with the reference Parent, which may be empty; the entity, or one that is not valid */
    static FEntity Create(class MEditor& Editor, const FPlacedEntity& Placed, const FVector& Location, FStringView Parent);

    /** Location in the world as the place under Parent */
    [[nodiscard]] static FVector ToLocal(const FVector& Location, FEntity Parent);
};
