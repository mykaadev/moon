#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Materials/Data/FMaterial.h"

// Reads and writes .material files, and gives them the form that meshes' materials have
//
//     const TResult<FMaterial> Danger = FMaterials::Load(Registry, DangerId);
//     const FMeshMaterial Surface = FMaterials::MakeMeshMaterial(Danger.GetValue());
class FMaterials final
{
public: // Functions
    FMaterials() = delete;

    /** The material Id with all its values: those of the materials it is based on, then its own over them. Fails when one
     *  of them cannot be read, and when they are based on each other in a circle */
    [[nodiscard]] static TResult<FMaterial> Load(const class MAssetRegistry& Registry, FAssetId Id);

    /** Puts the values that the .material file's Text holds over those of Material; FileName names it in errors */
    [[nodiscard]] static TResult<void> Read(FMaterial& Material, FStringView Text, FStringView FileName);

    /** The text of a .material file for Material, with only the values that differ from Base, the one it is based on, or a
     *  new FMaterial without one */
    [[nodiscard]] static FString Write(const FMaterial& Material, const FMaterial& Base);

    /** Writes Material, whose values were loaded over those of Base, into the file of the material Id, and returns the
     *  material as it is now: after a change of BasedOn, the values that it does not change come from the new one. On an
     *  error the file keeps its text, such as for a circle, a missing material or one that belongs to a module */
    [[nodiscard]] static TResult<FMaterial> Save(
        const class MAssetRegistry& Registry, FAssetId Id, const FMaterial& Material, const FMaterial& Base);

    /** Material as a mesh's material: without images, drawn whole, on the front only */
    [[nodiscard]] static struct FMeshMaterial MakeMeshMaterial(const FMaterial& Material);
};
