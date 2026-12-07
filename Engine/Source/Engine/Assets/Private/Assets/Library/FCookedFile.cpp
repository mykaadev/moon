#include "Assets/Library/FCookedFile.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Images/Library/FImages.h"
#include "Misc/Library/FHash.h"
#include "Misc/Library/FMemory.h"
#include "Misc/Library/FSystem.h"
#include "Templates/TypeHash.h"

#include <meta>
#include <type_traits>

// What each file holds, as its first eight bytes: "MOONMESH" and "MOONIMGS" read as a number
static constexpr uint64 MeshTag = 0x4853454D4E4F4F4Dull;
static constexpr uint64 ImagesTag = 0x53474D494E4F4F4Dull;

// The bytes before a file's data: what it holds, its key and the hash of the rest
static constexpr int32 HeaderSize = 3 * static_cast<int32>(sizeof(uint64));

struct FCookedFile::FReader final
{
    /** The file's bytes */
    TArrayView<const uint8> Bytes{};

    /** How many of them are read */
    int32 Offset = 0;

    /** How many are left to read */
    [[nodiscard]] int32 GetLeft() const { return Bytes.Num() - Offset; }

    /** Copies the next Count bytes to To; false, reading nothing, when fewer are left */
    [[nodiscard]] bool Take(void* To, int32 Count)
    {
        if (Count < 0 || Count > GetLeft())
        {
            return false;
        }
        if (Count > 0)
        {
            FMemory::Copy(To, Bytes.GetData() + Offset, static_cast<size_t>(Count));
        }
        Offset += Count;
        return true;
    }
};

template <typename Type>
void FCookedFile::Write(TArray<uint8>& Bytes, const Type& Value)
{
    if constexpr (std::is_same_v<Type, bool>)
    {
        Write(Bytes, static_cast<uint8>(Value ? 1 : 0));
    }
    else if constexpr (IsBlock<Type>())
    {
        const int32 Start = Bytes.Num();
        Bytes.SetNum(Start + static_cast<int32>(sizeof(Type)));
        FMemory::Copy(Bytes.GetData() + Start, &Value, sizeof(Type));
    }
    else if constexpr (std::is_same_v<Type, FString>)
    {
        Write(Bytes, Value.Len());
        const int32 Start = Bytes.Num();
        Bytes.SetNum(Start + Value.Len());
        FMemory::Copy(Bytes.GetData() + Start, Value.GetCStr(), static_cast<size_t>(Value.Len()));
    }
    else if constexpr (IsList<Type>())
    {
        using ElementType = std::remove_cvref_t<decltype(*Value.GetData())>;
        Write(Bytes, Value.Num());
        if constexpr (IsBlock<ElementType>())
        {
            const int32 Size = Value.Num() * static_cast<int32>(sizeof(ElementType));
            const int32 Start = Bytes.Num();
            Bytes.SetNum(Start + Size);
            if (Size > 0)
            {
                FMemory::Copy(Bytes.GetData() + Start, Value.GetData(), static_cast<size_t>(Size));
            }
        }
        else
        {
            for (const ElementType& Element : Value)
            {
                Write(Bytes, Element);
            }
        }
    }
    else if constexpr (std::is_array_v<Type>)
    {
        for (const std::remove_extent_t<Type>& Element : Value)
        {
            Write(Bytes, Element);
        }
    }
    else
    {
        static_assert(
            std::is_class_v<Type> && std::meta::bases_of(^^Type, std::meta::access_context::unchecked()).empty(),
            "Cooked files store numbers, enums, strings, lists and structs without bases");
        template for (constexpr std::meta::info Member : std::define_static_array(
                          std::meta::nonstatic_data_members_of(^^Type, std::meta::access_context::unchecked())))
        {
            Write(Bytes, Value.[:Member:]);
        }
    }
}

template <typename Type>
bool FCookedFile::Read(FReader& Reader, Type& Value)
{
    if constexpr (std::is_same_v<Type, bool>)
    {
        uint8 Byte = 0;
        if (!Read(Reader, Byte) || Byte > 1)
        {
            return false;
        }
        Value = Byte == 1;
        return true;
    }
    else if constexpr (IsBlock<Type>())
    {
        return Reader.Take(&Value, static_cast<int32>(sizeof(Type)));
    }
    else if constexpr (std::is_same_v<Type, FString>)
    {
        int32 Length = 0;
        if (!Read(Reader, Length) || Length < 0 || Length > Reader.GetLeft())
        {
            return false;
        }
        Value = FString(reinterpret_cast<const char*>(Reader.Bytes.GetData() + Reader.Offset), Length);
        Reader.Offset += Length;
        return true;
    }
    else if constexpr (IsList<Type>())
    {
        return ReadList(Reader, Value);
    }
    else if constexpr (std::is_array_v<Type>)
    {
        for (std::remove_extent_t<Type>& Element : Value)
        {
            if (!Read(Reader, Element))
            {
                return false;
            }
        }
        return true;
    }
    else
    {
        bool bRead = true;
        template for (constexpr std::meta::info Member : std::define_static_array(
                          std::meta::nonstatic_data_members_of(^^Type, std::meta::access_context::unchecked())))
        {
            bRead = bRead && Read(Reader, Value.[:Member:]);
        }
        return bRead;
    }
}

template <typename Type>
bool FCookedFile::ReadList(FReader& Reader, Type& List)
{
    using ElementType = std::remove_cvref_t<decltype(*List.GetData())>;
    int32 Count = 0;
    // Every element takes at least one byte, so a count above what is left is damage
    if (!Read(Reader, Count) || Count < 0 || Count > Reader.GetLeft())
    {
        return false;
    }
    List.SetNum(Count);
    if constexpr (IsBlock<ElementType>())
    {
        if (static_cast<int64>(Count) * static_cast<int64>(sizeof(ElementType)) > Reader.GetLeft())
        {
            return false;
        }
        return Reader.Take(List.GetData(), Count * static_cast<int32>(sizeof(ElementType)));
    }
    else
    {
        for (ElementType& Element : List)
        {
            if (!Read(Reader, Element))
            {
                return false;
            }
        }
        return true;
    }
}

template <typename Type>
consteval bool FCookedFile::IsBlock()
{
    if constexpr (std::is_same_v<Type, bool>)
    {
        return false;
    }
    else if constexpr (std::is_arithmetic_v<Type> || std::is_enum_v<Type>)
    {
        return true;
    }
    else if constexpr (std::is_array_v<Type>)
    {
        return IsBlock<std::remove_extent_t<Type>>();
    }
    else if constexpr (std::is_class_v<Type> && std::is_trivially_copyable_v<Type>)
    {
        if (!std::meta::bases_of(^^Type, std::meta::access_context::unchecked()).empty())
        {
            return false;
        }
        bool bNumbers = true;
        size_t Size = 0;
        template for (constexpr std::meta::info Member : std::define_static_array(
                          std::meta::nonstatic_data_members_of(^^Type, std::meta::access_context::unchecked())))
        {
            using MemberType = typename[:std::meta::type_of(Member):];
            bNumbers = bNumbers && IsBlock<MemberType>();
            Size += sizeof(MemberType);
        }
        return bNumbers && Size == sizeof(Type);
    }
    else
    {
        return false;
    }
}

template <typename Type>
consteval bool FCookedFile::IsList()
{
    return std::meta::has_template_arguments(std::meta::dealias(^^Type))
        && std::meta::template_of(std::meta::dealias(^^Type)) == ^^TArray;
}

template <typename Type>
consteval uint64 FCookedFile::HashLayout()
{
    if constexpr (std::is_same_v<Type, FString>)
    {
        return HashName("FString");
    }
    else if constexpr (IsList<Type>())
    {
        using ElementType = std::remove_cvref_t<decltype(*std::declval<const Type&>().GetData())>;
        return HashCombine(HashName("TArray"), HashLayout<ElementType>());
    }
    else if constexpr (std::is_enum_v<Type>)
    {
        uint64 Hash = HashCombine(HashName("enum"), sizeof(Type));
        template for (constexpr std::meta::info Enumerator :
            std::define_static_array(std::meta::enumerators_of(^^Type)))
        {
            Hash = HashCombine(Hash, HashName(std::define_static_string(std::meta::identifier_of(Enumerator))));
            Hash = HashCombine(Hash, static_cast<uint64>([:Enumerator:]));
        }
        return Hash;
    }
    else if constexpr (std::is_arithmetic_v<Type>)
    {
        return HashCombine(sizeof(Type),
            (std::is_floating_point_v<Type> ? 2u : 0u) + (std::is_signed_v<Type> ? 1u : 0u)
                + (std::is_same_v<Type, bool> ? 4u : 0u));
    }
    else if constexpr (std::is_array_v<Type>)
    {
        return HashCombine(std::extent_v<Type>, HashLayout<std::remove_extent_t<Type>>());
    }
    else
    {
        uint64 Hash = HashCombine(HashName(std::define_static_string(std::meta::identifier_of(^^Type))), sizeof(Type));
        template for (constexpr std::meta::info Member : std::define_static_array(
                          std::meta::nonstatic_data_members_of(^^Type, std::meta::access_context::unchecked())))
        {
            using MemberType = typename[:std::meta::type_of(Member):];
            Hash = HashCombine(Hash, HashName(std::define_static_string(std::meta::identifier_of(Member))));
            Hash = HashCombine(Hash, static_cast<uint64>(std::meta::offset_of(Member).bytes));
            Hash = HashCombine(Hash, HashLayout<MemberType>());
        }
        return Hash;
    }
}

consteval uint64 FCookedFile::HashName(const char* Text)
{
    // 64-bit FNV-1a
    uint64 Hash = 0xCBF29CE484222325ull;
    for (; *Text != '\0'; ++Text)
    {
        Hash = (Hash ^ static_cast<uint8>(*Text)) * 0x100000001B3ull;
    }
    return Hash;
}

uint64 FCookedFile::GetKey(TArrayView<const uint8> Source, TArrayView<const uint8> Meta)
{
    uint64 Key = FHash::Bytes(0, Source);
    Key = HashCombine(Key, FHash::Bytes(0, Meta));
    Key = HashCombine(Key, GetLayoutHash());
    Key = HashCombine(Key, Bc7Level);
    return HashCombine(Key, ImportVersion);
}

TResult<uint64> FCookedFile::ReadKey(FStringView SourcePath, TArray<uint8>* OutSource)
{
    TResult<TArray<uint8>> Source = FFileSystem::ReadBinaryFile(SourcePath);
    if (Source.IsError())
    {
        return Source.GetError();
    }
    const FString MetaPath = FString::Format("{}.meta", SourcePath);
    TArray<uint8> Meta;
    if (FFileSystem::IsFile(MetaPath))
    {
        TResult<TArray<uint8>> Read = FFileSystem::ReadBinaryFile(MetaPath);
        if (Read.IsError())
        {
            return Read.GetError();
        }
        Meta = Read.StealValue();
    }
    const uint64 Key = GetKey(Source.GetValue(), Meta);
    if (OutSource != nullptr)
    {
        *OutSource = Source.StealValue();
    }
    return Key;
}

bool FCookedFile::CanCook(FStringView SourcePath)
{
    return SourcePath.EndsWith(".glb", ECaseSensitivity::Insensitive);
}

FString FCookedFile::GetDirectory(FStringView ContentDirectory)
{
    if (const FString Shared = FSystem::GetEnvironmentValue("MOON_COOKED_DATA"); !Shared.IsEmpty())
    {
        return FPath::Normalize(Shared);
    }
    return FPath::Combine(FPath::GetDirectory(FPath::Normalize(ContentDirectory)), "Intermediate/Cooked");
}

FString FCookedFile::GetPath(FStringView Directory, uint64 Key, FStringView Extension)
{
    return FPath::Combine(Directory, FString::Format("{:02x}/{:016x}.{}", Key >> 56, Key, Extension));
}

uint64 FCookedFile::GetLayoutHash()
{
    static constexpr uint64 Hash = HashCombine(HashLayout<FMeshData>(), HashLayout<TArray<FImage>>());
    return Hash;
}

TArray<uint8> FCookedFile::WriteMesh(const FMeshData& Data, uint64 Key)
{
    TArray<uint8> Bytes;
    WriteHeader(Bytes, MeshTag, Key);
    Write(Bytes, Data);
    SealHeader(Bytes);
    return Bytes;
}

TResult<FMeshData> FCookedFile::ReadMesh(TArrayView<const uint8> Bytes, uint64 Key)
{
    FReader Reader{Bytes};
    if (TResult<void> Header = ReadHeader(Reader, MeshTag, Key, "mesh"); Header.IsError())
    {
        return Header.GetError();
    }
    FMeshData Data;
    if (!Read(Reader, Data) || Reader.GetLeft() != 0 || !IsWhole(Data))
    {
        return MakeError("The cooked mesh is cut short or damaged.");
    }
    return Data;
}

TArray<uint8> FCookedFile::WriteImages(const TArray<FImage>& Images, const TArray<FString>& Warnings, uint64 Key)
{
    TArray<uint8> Bytes;
    WriteHeader(Bytes, ImagesTag, Key);
    Write(Bytes, Images);
    Write(Bytes, Warnings);
    SealHeader(Bytes);
    return Bytes;
}

TResult<TArray<FImage>> FCookedFile::ReadImages(TArrayView<const uint8> Bytes, uint64 Key, TArray<FString>& OutWarnings)
{
    FReader Reader{Bytes};
    if (TResult<void> Header = ReadHeader(Reader, ImagesTag, Key, "images"); Header.IsError())
    {
        return Header.GetError();
    }
    TArray<FImage> Images;
    TArray<FString> Warnings;
    if (!Read(Reader, Images) || !Read(Reader, Warnings) || Reader.GetLeft() != 0 || !IsWhole(Images))
    {
        return MakeError("The cooked images are cut short or damaged.");
    }
    OutWarnings.Append(std::move(Warnings));
    return Images;
}

void FCookedFile::WriteHeader(TArray<uint8>& Bytes, uint64 Tag, uint64 Key)
{
    Write(Bytes, Tag);
    Write(Bytes, Key);
    Write(Bytes, uint64{0});
}

void FCookedFile::SealHeader(TArray<uint8>& Bytes)
{
    const uint64 Sum = FHash::Bytes(0, TArrayView<const uint8>(Bytes.GetData() + HeaderSize, Bytes.Num() - HeaderSize));
    FMemory::Copy(Bytes.GetData() + HeaderSize - sizeof(Sum), &Sum, sizeof(Sum));
}

TResult<void> FCookedFile::ReadHeader(FReader& Reader, uint64 Tag, uint64 Key, FStringView Kind)
{
    uint64 FileTag = 0;
    uint64 FileKey = 0;
    uint64 FileSum = 0;
    if (!Read(Reader, FileTag) || FileTag != Tag)
    {
        return MakeError("The file holds no cooked {}.", Kind);
    }
    if (!Read(Reader, FileKey) || FileKey != Key)
    {
        return MakeError("The cooked {} were made from another source, .meta or engine version.", Kind);
    }

    // A file of the right length can still hold a changed byte; the sum over the rest finds it
    if (!Read(Reader, FileSum)
        || FileSum
            != FHash::Bytes(0, TArrayView<const uint8>(Reader.Bytes.GetData() + Reader.Offset, Reader.GetLeft())))
    {
        return MakeError("The cooked {} are damaged.", Kind);
    }
    return {};
}

bool FCookedFile::IsWhole(const FMeshData& Data)
{
    const uint32 VertexCount = static_cast<uint32>(Data.Vertices.Num());
    for (const uint32 Index : Data.Indices)
    {
        if (Index >= VertexCount)
        {
            return false;
        }
    }
    for (const FMeshSection& Section : Data.Sections)
    {
        if (static_cast<uint64>(Section.FirstIndex) + Section.IndexCount > static_cast<uint64>(Data.Indices.Num())
            || Section.Part < -1 || Section.Part >= Data.Parts.Num())
        {
            return false;
        }
    }
    for (const FMeshNode& Node : Data.Nodes)
    {
        if (Node.Parent < -1 || Node.Parent >= Data.Nodes.Num())
        {
            return false;
        }
    }
    for (const FMeshPart& Part : Data.Parts)
    {
        if (!Data.Nodes.IsValidIndex(Part.Node) || Part.Parent < -1 || Part.Parent >= Data.Parts.Num())
        {
            return false;
        }
    }
    for (const FMeshCollision& Shape : Data.Collision)
    {
        if (Shape.Node < -1 || Shape.Node >= Data.Nodes.Num() || Shape.Part < -1 || Shape.Part >= Data.Parts.Num())
        {
            return false;
        }
    }
    const int32 TriangleCount = Data.Indices.Num() / 3;
    for (const int32 Triangle : Data.BvhTriangles)
    {
        if (Triangle < 0 || Triangle >= TriangleCount)
        {
            return false;
        }
    }
    for (const FMeshBvhNode& Node : Data.BvhNodes)
    {
        const bool bLeaf = Node.Count > 0;
        const int64 Last = static_cast<int64>(Node.FirstOrChild) + (bLeaf ? Node.Count : 2);
        if (Node.Count < 0 || Node.FirstOrChild < 0 || Last > (bLeaf ? Data.BvhTriangles.Num() : Data.BvhNodes.Num()))
        {
            return false;
        }
    }
    return true;
}

bool FCookedFile::IsWhole(const TArray<FImage>& Images)
{
    for (const FImage& Image : Images)
    {
        if (Image.Width < 0 || Image.Height < 0
            || (Image.Width > 0
                && (Image.MipCount < 1
                    || Image.Pixels.Num()
                        != FImages::GetByteCount(Image.Width, Image.Height, Image.MipCount, Image.Format))))
        {
            return false;
        }
    }
    return true;
}
