#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FImage.h"
#include "Meshes/Data/FMeshData.h"

// Writes and reads cooked data: a mesh's data, or its images, as reading its source made them,
// stored so that a load copies them back instead of importing again. A file starts with what it
// holds and the key it was cooked for; reading checks both and every length, and fails on any
// mismatch, so a bad or stale file is never taken. The key hashes the source and its .meta, the
// layout of every stored type and ImportVersion, so a change to any of them makes a new key
//
//     const uint64 Key = FCookedFile::GetKey(GlbBytes, MetaBytes);
//     FFileSystem::WriteBinaryFile(Path, FCookedFile::WriteMesh(Data, Key));
//     TResult<FMeshData> Cooked = FCookedFile::ReadMesh(FileBytes, Key);
class FCookedFile final
{
public: // Constants
    /** Raised by hand whenever reading a source makes other data than before, so that earlier cooks no longer match */
    static constexpr uint32 ImportVersion = 1;

public: // Functions
    FCookedFile() = delete;

    /** The key of the data cooked from Source, a model's file, with Meta, its .meta file's bytes (empty when it has none) */
    [[nodiscard]] static uint64 GetKey(TArrayView<const uint8> Source, TArrayView<const uint8> Meta);

    /** A hash of the names, types and places of the members of every type the files store, so a changed type gives other keys */
    [[nodiscard]] static uint64 GetLayoutHash();

    /** The bytes of a .mesh file holding Data, cooked for Key */
    [[nodiscard]] static TArray<uint8> WriteMesh(const FMeshData& Data, uint64 Key);

    /** The mesh data in Bytes, a .mesh file; fails when it was cooked for another key, or is cut short or damaged */
    [[nodiscard]] static TResult<FMeshData> ReadMesh(TArrayView<const uint8> Bytes, uint64 Key);

    /** The bytes of an .images file holding a mesh's Images, by their place among the mesh's, and the Warnings reading them gave, cooked for Key */
    [[nodiscard]] static TArray<uint8> WriteImages(const TArray<FImage>& Images, const TArray<FString>& Warnings, uint64 Key);

    /** The images in Bytes, an .images file, with the warnings reading them gave added to OutWarnings; fails when it was cooked for another key, or is cut short or damaged */
    [[nodiscard]] static TResult<TArray<FImage>> ReadImages(TArrayView<const uint8> Bytes, uint64 Key, TArray<FString>& OutWarnings);

private: // Types
    /** A place in a file's bytes that reads move forward */
    struct FReader;

private: // Functions
    /** Starts Bytes with Tag, what the file holds, and Key */
    static void WriteHeader(TArray<uint8>& Bytes, uint64 Tag, uint64 Key);

    /** Reads the start of a file and checks that it holds Tag, Kind by name, cooked for Key */
    [[nodiscard]] static TResult<void> ReadHeader(FReader& Reader, uint64 Tag, uint64 Key, FStringView Kind);

    /** Adds Value to Bytes: plain numbers and runs of them as they are in memory, everything else member by member */
    template <typename Type>
    static void Write(TArray<uint8>& Bytes, const Type& Value);

    /** Reads Value as Write wrote it; false when the bytes end first or a length cannot be right */
    template <typename Type>
    [[nodiscard]] static bool Read(FReader& Reader, Type& Value);

    /** True when Type is numbers only, with no gaps between them, so its bytes can be copied as they are */
    template <typename Type>
    [[nodiscard]] static consteval bool IsBlock();

    /** True when Type is a TArray */
    template <typename Type>
    [[nodiscard]] static consteval bool IsList();

    /** The hash of Type's layout: its members' names, types and places, through every type it holds */
    template <typename Type>
    [[nodiscard]] static consteval uint64 HashLayout();

    /** A hash of Text, a name, that works at compile time */
    [[nodiscard]] static consteval uint64 HashName(const char* Text);
};
