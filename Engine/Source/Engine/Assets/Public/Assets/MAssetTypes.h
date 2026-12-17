#pragma once

#include "Assets/AssetsTypes.h"
#include "CoreMinimal.h"
#include "Modules/TKeyedRegistry.h"

// The types of asset that modules own; a repeated name or extension is a check failure
class MAssetTypes final : public TKeyedRegistry<FAssetTypeDesc, &FAssetTypeDesc::Name>
{
public: // Functions
    /** The type whose source files have Extension, compared ignoring case */
    [[nodiscard]] const FAssetTypeDesc* FindByExtension(FStringView Extension) const;

    /** Every type, in their list order */
    [[nodiscard]] TArray<const FAssetTypeDesc*> GetSorted() const;

    /** The extensions, without dots, of every type whose asset is one file, so that can be imported */
    [[nodiscard]] TArray<FString> GetFileExtensions() const;

    /** Checks that no two types share an extension */
    void Validate(const MRegistries& Registries) const override;
};
