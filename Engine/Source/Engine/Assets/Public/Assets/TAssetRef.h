#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"

#include <type_traits>

// The kind of asset, as .meta files name it, that a class loads from; each loadable class gives its own
template <typename AssetClass>
struct TAssetTypeName;

// A reference to an asset of one kind, saved as the asset's id. The editor offers only assets of that kind
//
//     MPROPERTY(EditAnywhere)
//     TAssetRef<MSound> HitSound;
template <typename AssetClass>
struct TAssetRef final
{
    /** The asset's id; invalid for an empty reference */
    FAssetId Id{};

    /** True when the reference names an asset */
    [[nodiscard]] bool IsSet() const { return Id.IsValid(); }

    /** True when both name the same asset */
    [[nodiscard]] bool operator==(const TAssetRef& Other) const = default;
};

// A reference is shown and saved as its asset's id, limited to its kind of asset
template <typename AssetClass>
struct TPropertyKind<TAssetRef<AssetClass>>
{
    static_assert(
        std::is_standard_layout_v<TAssetRef<AssetClass>>, "Tools read a reference as the asset id it starts with.");

    static constexpr EPropertyKind Kind = EPropertyKind::AssetId;

    /** The kind of asset it may hold */
    static constexpr FStringView AssetType = TAssetTypeName<AssetClass>::Name;

    /** The asset id's text */
    [[nodiscard]] static FString ToText(const TAssetRef<AssetClass>& Value) { return Value.Id.ToString(); }

    /** The reference from an asset id's text, or nothing */
    [[nodiscard]] static TOptional<TAssetRef<AssetClass>> FromText(FStringView Text)
    {
        const TOptional<FAssetId> Id = FAssetId::Parse(Text);
        return Id.IsSet() ? TOptional<TAssetRef<AssetClass>>(TAssetRef<AssetClass>{Id.GetValue()})
                          : TOptional<TAssetRef<AssetClass>>();
    }
};
