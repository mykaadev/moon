#pragma once

#include "Assets/Images/Types/FImage.h"
#include "Assets/Meshes/Types/FMeshData.h"
#include "Core/CoreMinimal.h"

// Writes and reads cooked data, stored so a load copies it back instead of importing again
class LCookedFileLibrary final
{
public: // Constants
    /** Raised by hand when the file format or the cooked data changes, so old cooks stop matching */
    static constexpr uint32 ImportVersion = 18;

    /** How hard cooking searches for each image block's best encoding, 0 (fastest) to 4 */
    static constexpr uint32 Bc7Level = 0;

public: // Functions
    LCookedFileLibrary() = delete;

    /** The key of the data cooked from the model file Source and Meta */
    [[nodiscard]] static uint64 GetKey(TArrayView<const uint8> Source, TArrayView<const uint8> Meta);

    /** The key of the model at SourcePath, an asset file or a model file */
    [[nodiscard]] static TResult<uint64> ReadKey(FStringView SourcePath, TArray<uint8>* OutSource = nullptr);

    /** True for a model that can be cooked: a .glb, which holds all its data in one file */
    [[nodiscard]] static bool CanCook(FStringView SourcePath);

    /** The folder cooked data goes to; MOON_COOKED_DATA wins if set */
    [[nodiscard]] static FString GetDirectory(FStringView ContentDirectory);

    /** The file in Directory for the data cooked for Key, with Extension "mesh" or "images" */
    [[nodiscard]] static FString GetPath(FStringView Directory, uint64 Key, FStringView Extension);

    /** The bytes of a .mesh file holding Data, cooked for Key */
    [[nodiscard]] static TArray<uint8> WriteMesh(const FMeshData& Data, uint64 Key);

    /** The mesh data in Bytes, a .mesh file; fails when stale or damaged */
    [[nodiscard]] static TResult<FMeshData> ReadMesh(TArrayView<const uint8> Bytes, uint64 Key);

    /** The bytes of an .images file holding a mesh's Images and read Warnings, cooked for Key */
    [[nodiscard]] static TArray<uint8> WriteImages(
        const TArray<FImage>& Images, const TArray<FString>& Warnings, uint64 Key);

    /** Reads the images in an .images file Bytes */
    [[nodiscard]] static TResult<TArray<FImage>> ReadImages(
        TArrayView<const uint8> Bytes, uint64 Key, TArray<FString>& OutWarnings);

private: // Functions
    /** A hash of every stored type's layout, so a changed type gives other keys */
    [[nodiscard]] static uint64 GetLayoutHash();

    /** Starts Bytes with Tag, what the file holds, Key and room for the hash of the rest */
    static void WriteHeader(TArray<uint8>& Bytes, uint64 Tag, uint64 Key);

    /** Puts the hash of everything after the header into the header of Bytes, a whole file */
    static void SealHeader(TArray<uint8>& Bytes);

    /** Checks the file in Bytes holds Tag, Type and Key, and its hash matches */
    [[nodiscard]] static TResult<void> CheckHeader(
        TArrayView<const uint8> Bytes, uint64 Tag, uint64 Key, FStringView Type);

    /** True when Data's clusters fill the sections that have any, and name groups and triangles it has */
    [[nodiscard]] static bool AreClustersWhole(const FMeshData& Data);

    /** True when Data's corners name bones and its bones and clips name nodes that it has, and each key has its time */
    [[nodiscard]] static bool AreBonesWhole(const FMeshData& Data);

    /** True when every index Data holds names a vertex, index, node, part or triangle it has */
    [[nodiscard]] static bool IsWhole(const FMeshData& Data);

    /** True when every image's bytes are as many as its size, smaller sizes and format take */
    [[nodiscard]] static bool IsWhole(const TArray<FImage>& Images);
};
