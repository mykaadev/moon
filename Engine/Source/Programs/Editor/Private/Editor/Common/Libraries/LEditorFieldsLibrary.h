#pragma once

#include "Core/CoreMinimal.h"

// What every property grid of the editor needs to show assets: pictures, parts and Browse
class LEditorFieldsLibrary final
{
public: // Functions
    LEditorFieldsLibrary() = delete;

    /** The context of a grid in Editor, with everything about assets filled in */
    [[nodiscard]] static struct FPropertyGridContext MakeContext(class MEditor& Editor);

    /** Registers the engine's lists that Options(...) markers name */
    static void RegisterOptions(class MRegistries& Registries);

    /** The names of the pieces that Texture is cut into */
    [[nodiscard]] static TArray<FString> GetPieceNames(class SSpriteSheetsSubsystem& Sheets, const struct FAssetId& Texture);

private:
    /** What Row picks from by its Options marker; unset without one */
    [[nodiscard]] static TOptional<TArray<FString>> GetChoices(class IEditorContext& Editor, const struct FPropertyRowView& Row);

    /** The texts that the property Path, such as "Collider3D.Layer", has on the entities of the world, each once */
    [[nodiscard]] static TArray<FString> GetUsedTexts(class IEditorContext& Editor, FStringView Path);

    /** The names of the actions, or else of the contexts, in the project's input file */
    [[nodiscard]] static TOptional<TArray<FString>> GetInputNames(class IEditorContext& Editor, bool bActions);

    /** The pieces of the texture that lies beside Row in the property Texture */
    [[nodiscard]] static TOptional<TArray<FString>> GetSpritePieces(class IEditorContext& Editor, const struct FPropertyRowView& Row);

    /** The clips of the mesh that the selected entity has; unset without one, and while it is read */
    [[nodiscard]] static TOptional<TArray<FString>> GetMeshClips(class IEditorContext& Editor, const struct FPropertyRowView& Row);

    /** The bones and sockets of the mesh of the selected entity's parent; unset without one, or while it is read */
    [[nodiscard]] static TOptional<TArray<FString>> GetParentBones(IEditorContext& Editor, const FPropertyRowView& Row);

    /** The mesh of Entity when it is read, or null; asks for it otherwise */
    [[nodiscard]] static TSharedPtr<const struct FMeshData> FindMeshData(IEditorContext& Editor, class FEntity Entity);

    /** The part names of the mesh Mesh, read in the background; unset while reading */
    [[nodiscard]] static TOptional<TArray<FString>> GetMeshParts(class MAssetLoader& Loader, const struct FAssetId& Mesh);
};
