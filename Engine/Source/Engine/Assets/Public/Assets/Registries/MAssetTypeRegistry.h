#pragma once

#include "Assets/Types/AssetsTypes.h"
#include "Core/CoreMinimal.h"
#include "Core/Modules/Types/TKeyedRegistry.h"

// The types of asset that modules own; a repeated name or extension is a check failure
class MAssetTypeRegistry final : public TKeyedRegistry<FAssetTypeDesc, &FAssetTypeDesc::Name>
{
public: // Functions
    /** The type whose source files have Extension, compared ignoring case */
    [[nodiscard]] const FAssetTypeDesc* FindByExtension(FStringView Extension) const;

    /** True when Type is Base, or a kind of it */
    [[nodiscard]] bool IsA(FName Type, FName Base) const;

    /** Every type, in their list order */
    [[nodiscard]] TArray<const FAssetTypeDesc*> GetSorted() const;

    /** The extensions, without dots, of every type whose asset is one file, so that can be imported */
    [[nodiscard]] TArray<FString> GetFileExtensions() const;

    /** Checks that no two types share an extension, and that each is a kind of a type that there is */
    void Validate(const MRegistries& Registries) const override;
};
