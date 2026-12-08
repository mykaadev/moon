#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FImage.h"
#include "Meshes/Data/FMeshData.h"

// Writes and reads cooked data: a mesh's data, or its images, as reading its source made them,
// stored so that a load copies them back instead of importing again. A file starts with what it
// holds, the key it was cooked for and a hash of the rest; reading checks all three, every
// length and every index the data holds, and fails on any mismatch, so a stale or damaged file is
// never taken. The key hashes the source and its .meta, the layout of every stored type,
// Bc7Level and ImportVersion, so a change to any of them makes a new key.
// Files are named by their key, so a folder of them can be shared and never goes stale
//
//     const uint64 Key = FCookedFile::ReadKey("Content/Rover.glb").GetValue();
//     const FString Path = FCookedFile::GetPath(FCookedFile::GetDirectory("Content"), Key, "mesh");
//     FFileSystem::WriteBinaryFile(Path, FCookedFile::WriteMesh(Data, Key));
//     TResult<FMeshData> Cooked = FCookedFile::ReadMesh(FileBytes, Key);
class FCookedFile final
{
public: // Constants
    /** Raised by hand whenever the files' format changes, or reading a source, making an image's smaller sizes or the
     *  pinned block encoder gives other data than before, so that earlier cooks no longer match */
    static constexpr uint32 ImportVersion = 5;

    /** How hard cooking searches for each image block's best encoding, 0 (fastest) to 4 */
    static constexpr uint32 Bc7Level = 0;

public: // Functions
    FCookedFile() = delete;

    /** The key of the data cooked from Source, a model's file, with Meta, its .meta file's bytes (empty when it has
     *  none) */
    [[nodiscard]] static uint64 GetKey(TArrayView<const uint8> Source, TArrayView<const uint8> Meta);

    /** The key of the model at SourcePath, read with its .meta file; OutSource, when given, receives the model's bytes.
     *  Fails when the model cannot be read */
    [[nodiscard]] static TResult<uint64> ReadKey(FStringView SourcePath, TArray<uint8>* OutSource = nullptr);

    /** True for a model that can be cooked: a .glb, which holds all its data in one file */
    [[nodiscard]] static bool CanCook(FStringView SourcePath);

    /** The folder cooked data goes to for the content in ContentDirectory: MOON_COOKED_DATA when it is set, else
     *  Intermediate/Cooked beside the content folder */
    [[nodiscard]] static FString GetDirectory(FStringView ContentDirectory);

    /** The file in Directory of the data cooked for Key, with Extension "mesh" or "images", such as
     *  6d/6da38a889844922e.mesh */
    [[nodiscard]] static FString GetPath(FStringView Directory, uint64 Key, FStringView Extension);

    /** The bytes of a .mesh file holding Data, cooked for Key */
    [[nodiscard]] static TArray<uint8> WriteMesh(const FMeshData& Data, uint64 Key);

    /** The mesh data in Bytes, a .mesh file; fails when it was cooked for another key, or is cut short or damaged */
    [[nodiscard]] static TResult<FMeshData> ReadMesh(TArrayView<const uint8> Bytes, uint64 Key);

    /** The bytes of an .images file holding a mesh's Images, by their place among the mesh's, and the Warnings reading
     *  them gave, cooked for Key */
    [[nodiscard]] static TArray<uint8> WriteImages(
        const TArray<FImage>& Images, const TArray<FString>& Warnings, uint64 Key);

    /** The images in Bytes, an .images file, with the warnings reading them gave added to OutWarnings; fails when it
     *  was cooked for another key, or is cut short or damaged */
    [[nodiscard]] static TResult<TArray<FImage>> ReadImages(
        TArrayView<const uint8> Bytes, uint64 Key, TArray<FString>& OutWarnings);

private: // Types
    /** A place in a file's bytes that reads move forward */
    struct FReader;

private: // Functions
    /** A hash of the names, types and places of the members of every type the files store, so a changed type gives
     *  other keys */
    [[nodiscard]] static uint64 GetLayoutHash();

    /** Starts Bytes with Tag, what the file holds, Key and room for the hash of the rest */
    static void WriteHeader(TArray<uint8>& Bytes, uint64 Tag, uint64 Key);

    /** Puts the hash of everything after the header into the header of Bytes, a whole file */
    static void SealHeader(TArray<uint8>& Bytes);

    /** Reads the start of a file and checks that it holds Tag, Kind by name, cooked for Key, and that the rest matches
     *  its hash */
    [[nodiscard]] static TResult<void> ReadHeader(FReader& Reader, uint64 Tag, uint64 Key, FStringView Kind);

    /** True when every index Data holds names a vertex, index, node, part or triangle it has */
    [[nodiscard]] static bool IsWhole(const FMeshData& Data);

    /** True when every image's bytes are as many as its size, smaller sizes and format take */
    [[nodiscard]] static bool IsWhole(const TArray<FImage>& Images);

    /** Adds Value to Bytes: plain numbers and runs of them as they are in memory, everything else member by member */
    template <typename Type>
    static void Write(TArray<uint8>& Bytes, const Type& Value);

    /** Reads Value as Write wrote it; false when the bytes end first or a length cannot be right */
    template <typename Type>
    [[nodiscard]] static bool Read(FReader& Reader, Type& Value);

    /** Reads a list as Write wrote it, its count first; false when the count cannot be right */
    template <typename Type>
    [[nodiscard]] static bool ReadList(FReader& Reader, Type& List);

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
