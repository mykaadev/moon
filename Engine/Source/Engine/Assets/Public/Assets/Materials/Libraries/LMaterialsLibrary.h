#pragma once

#include "Assets/Materials/Types/FMaterial.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// Reads and writes .material files, in the form meshes' materials have
class LMaterialsLibrary final
{
public: // Functions
    LMaterialsLibrary() = delete;

    /** What holds for all materials of Kind */
    [[nodiscard]] static FMaterialKindRules GetRules(EMaterialKind Kind);

    /** The material Id with all values, base materials first; fails on a read error or a circle */
    [[nodiscard]] static TResult<FMaterial> Load(const class MAssetRegistry& Registry, FAssetId Id);

    /** Fails when the material Id cannot be based on BasedOn, because that one is based on Id, straight or through others */
    [[nodiscard]] static TResult<void> CheckBase(const class MAssetRegistry& Registry, FAssetId Id, FAssetId BasedOn);

    /** Puts the values that the .material file's Text holds over Material's */
    [[nodiscard]] static TResult<void> Read(FMaterial& Material, FStringView Text, FStringView FileName);

    /** The text of a .material file for Material, with only values that differ from Base */
    [[nodiscard]] static FString Write(const FMaterial& Material, const FMaterial& Base);

    /** Saves Material into the file of material Id and returns it as now; an error keeps the file */
    [[nodiscard]] static TResult<FMaterial> Save(
        const class MAssetRegistry& Registry, FAssetId Id, const FMaterial& Material, const FMaterial& Base);

    /** Material as a mesh's material: without images, drawn whole, on the front only */
    [[nodiscard]] static struct FMeshMaterial MakeMeshMaterial(const FMaterial& Material);
};
