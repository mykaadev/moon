#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"

// The identity of an asset: a GUID that stays the same when it is renamed or moved
struct FAssetId final
{
public: // Functions
    /** A new, unique asset id */
    [[nodiscard]] static FAssetId New() { return FAssetId(FGuid::NewGuid()); }

    /** An asset id made from Hash alone, never the empty id: content named by its hash keeps its id */
    [[nodiscard]] static FAssetId FromHash(uint64 Hash) { return FAssetId(FGuid::FromHash(Hash)); }

    /** Reads the text form of a GUID. Empty when Text is not one */
    [[nodiscard]] static TOptional<FAssetId> Parse(FStringView Text)
    {
        const TOptional<FGuid> Guid = FGuid::Parse(Text);
        return Guid.IsSet() ? TOptional<FAssetId>(FAssetId(Guid.GetValue())) : TOptional<FAssetId>();
    }

    /** Reads the asset id at Key of Table into OutId */
    [[nodiscard]] static TResult<void> Read(const class FTomlNode& Table, FStringView Key, FStringView Where, FAssetId& OutId);

    /** Reads the list of asset ids at Key of Table into OutIds */
    [[nodiscard]] static TResult<void> ReadList(const class FTomlNode& Table, FStringView Key, FStringView Where, TArray<FAssetId>& OutIds);

    /** False for the default, all-zero id */
    [[nodiscard]] constexpr bool IsValid() const { return Guid.IsValid(); }

    /** The text form */
    [[nodiscard]] FString ToString() const { return Guid.ToString(); }

    /** A hash of the id, for hashed containers */
    [[nodiscard]] constexpr uint64 GetTypeHash() const { return Guid.GetTypeHash(); }

    /** True when both ids are the same */
    [[nodiscard]] constexpr bool operator==(const FAssetId& Other) const = default;

public: // Variables
    /** The GUID */
    FGuid Guid;
};

// Lets reflected properties hold an asset id; tools show the asset, files hold its GUID
template <>
struct TPropertyType<FAssetId>
{
    static constexpr EPropertyType Type = EPropertyType::AssetId;

    /** The GUID text */
    [[nodiscard]] static FString ToText(const FAssetId& Value) { return Value.ToString(); }

    /** The id from its GUID text, or nothing */
    [[nodiscard]] static TOptional<FAssetId> FromText(FStringView Text) { return FAssetId::Parse(Text); }
};

// Lets FAssetId values appear in format strings, in the GUID text form
template <>
struct std::formatter<FAssetId> : std::formatter<FGuid>
{
    /** Writes the text form */
    template <typename FormatContextType>
    typename FormatContextType::iterator format(const FAssetId& Value, FormatContextType& Context) const
    {
        return std::formatter<FGuid>::format(Value.Guid, Context);
    }
};
