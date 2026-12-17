#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FImage.h"
#include "Meshes/Data/FMeshData.h"

// Reads glTF 2.0 models (.gltf with its files, or .glb) into one mesh: every mesh of the default
// scene, placed as its nodes place it, in the engine's axes (X forward, Y right, Z up) and in
// centimeters, with the tree of nodes kept by name. Names give nodes a role, matched without regard
// to case, and nodes under a node keep its role unless their own name gives another:
//   COL_Box_, COL_Sphere_, COL_Capsule_, COL_Hull_   a shape for collision, never drawn
//   <Name>_LOD1 to <Name>_LOD7                       a simpler level of detail
//   PART_<Name>                                      a piece that moves on its own, such as a dish
//                                                    that turns; an entity whose mesh component
//                                                    names the part draws it, the mesh alone does not
//   a node with no mesh and no children              a socket, a point to attach things to
// Materials keep the full metal-roughness set of glTF: base color, metal-roughness, normal,
// occlusion and emissive images with their scales, the coverage cutoff (see-through surfaces cut
// out at half), whether both sides draw, and a split into cells from the extras "Cells": [4, 2].
// Images are PNG or JPEG, listed by Load and decoded separately by LoadImages, once for each color
// space they are used in
//
//     TResult<FMeshData> Rover = FGltfFile::Load("Content/Rover.glb");
//     TArray<FString> ImageWarnings;
//     TResult<TArray<FImage>> RoverImages = FGltfFile::LoadImages("Content/Rover.glb", Rover->Images, ImageWarnings);
class FGltfFile final
{
public: // Functions
    FGltfFile() = delete;

    /** Reads the model at FilePath without its images, Scale times larger than the file says, with its box and tree of
     *  boxes made, and what it left out or could not do well in its warnings */
    [[nodiscard]] static TResult<FMeshData> Load(FStringView FilePath, float Scale = 1.0f);

    /** Decodes MeshImages, the image list Load gave for the model at FilePath, in that order and with all their sizes.
     *  Those that cannot be read stay empty, each with a sentence in OutWarnings */
    [[nodiscard]] static TResult<TArray<FImage>> LoadImages(
        FStringView FilePath, const TArray<FMeshImage>& MeshImages, TArray<FString>& OutWarnings);
};
