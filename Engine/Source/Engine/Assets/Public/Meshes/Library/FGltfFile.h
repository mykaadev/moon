#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FImage.h"
#include "Meshes/Data/FMeshData.h"

// Reads glTF 2.0 models into one mesh in the engine's axes and centimeters
class FGltfFile final
{
public: // Functions
    FGltfFile() = delete;

    /** Reads the model at FilePath without its images, Scale times larger */
    [[nodiscard]] static TResult<FMeshData> Load(FStringView FilePath, float Scale = 1.0f);

    /** Decodes the model's MeshImages in order; unreadable ones stay empty, with a warning */
    [[nodiscard]] static TResult<TArray<FImage>> LoadImages(
        FStringView FilePath, const TArray<FMeshImage>& MeshImages, TArray<FString>& OutWarnings);
};
