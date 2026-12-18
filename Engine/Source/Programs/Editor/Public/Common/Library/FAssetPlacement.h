#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "World/MEntity.h"

// Places assets in the shown world, each as one undo step made of the same commands
class FAssetPlacement final
{
public: // Functions
    FAssetPlacement() = delete;

    /** True when Entry can be placed in the shown world now */
    [[nodiscard]] static bool CanPlace(class MEditor& Editor, const struct FAssetEntry& Entry);

    /** Places Entry at Location in the shown world; false when it cannot be placed */
    static bool Place(class MEditor& Editor, const struct FAssetEntry& Entry, const FVector& Location);

    /** Places a sprite of the piece Name of the texture Entry at Location */
    static void PlacePiece(class MEditor& Editor, const struct FAssetEntry& Entry, FStringView Name, const FVector& Location);

    /** Adds to World what placing Entry adds, outside undo; returns its root */
    static MEntity BuildPreview(class MEditor& Editor, const struct FAssetEntry& Entry, class MWorld& World);

    /** The asset a drag carries, by the id it carries; null when no asset has it */
    [[nodiscard]] static const struct FAssetEntry* FindDragged(class MEditor& Editor, FStringView Payload);

    /** The asset Entity shows with Show in Content Browser, or the reason when there is none */
    [[nodiscard]] static TResult<FAssetId> FindAssetOf(MEntity Entity);

    /** The root of the prefab open in the editor, which placed things go under */
    [[nodiscard]] static MEntity FindPrefabRoot(class MEditor& Editor);

    /** Where Entry rests when placed at Location; a loaded mesh is lifted by its depth */
    [[nodiscard]] static FVector GetRestingPoint(class MEditor& Editor, const struct FAssetEntry& Entry, const FVector& Location);

private: // Types
    /** What a placed sprite shows */
    struct FSpriteLook final
    {
        /** What the entity is named after */
        FString Name;

        /** The texture */
        FAssetId Texture;

        /** The piece of the texture; empty for all of it */
        FString Piece;

        /** The size, in centimeters */
        FVector2 Size;

        /** The flipbook that plays on it, if any */
        FAssetId Flipbook;
    };

private: // Functions
    /** The sprite that a texture or flipbook Entry places; unset for other assets */
    [[nodiscard]] static TOptional<FSpriteLook> FindSprite(class MEditor& Editor, const struct FAssetEntry& Entry);

    /** The sprite of the piece Name of the texture Entry, or of all of it without one */
    [[nodiscard]] static FSpriteLook MakeSprite(class MEditor& Editor, const struct FAssetEntry& Entry, FStringView Name);

    /** Adds the components that show Look to Entity, outside undo */
    static void ShowSprite(MEntity Entity, const FSpriteLook& Look);

    /** Places a sprite with Look at Location under Parent */
    static void PlaceSprite(class MEditor& Editor, const FSpriteLook& Look, const FVector& Location, MEntity Parent);

    /** Location in the world as the place under Parent */
    [[nodiscard]] static FVector ToLocal(const FVector& Location, MEntity Parent);

    /** Adds an entity with the mesh Entry at Location, resting on it, under Parent when it is valid */
    static void PlaceMesh(class MEditor& Editor, const struct FAssetEntry& Entry, const FVector& Location, MEntity Parent);

    /** Arguments with Parent's reference as the parent, when Parent is valid */
    [[nodiscard]] static class MCommandArguments WithParent(class MCommandArguments Arguments, MEntity Parent);

    /** Runs the command that creates an entity named Name at Location; unset on failure */
    [[nodiscard]] static TOptional<FString> CreateEntity(class MEditor& Editor, FStringView Name, const FVector& Location, MEntity Parent);

    /** Runs the command that adds the component named Component to the entity Reference */
    static void AddComponent(class MEditor& Editor, FStringView Reference, FStringView Component);

    /** Runs the command that sets the property at Path of the entity Reference to Value, as saved text */
    static void SetProperty(class MEditor& Editor, FStringView Reference, FStringView Path, FStringView Value);
};
