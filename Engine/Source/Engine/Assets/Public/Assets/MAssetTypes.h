#pragma once

#include "Assets/AssetsTypes.h"
#include "CoreMinimal.h"
#include "Modules/TKeyedRegistry.h"

// The types of asset that modules own. Assets makes it; each module registers the types it loads
// and keeps their names as constants. A name or an extension belongs to one type: a second one is
// a check failure
//
//     void Register(MRegistries& Registries) override
//     {
//         FAudioAssetTypes::Register(Registries.GetRegistry<MAssetTypes>());
//     }
//     const FAssetTypeDesc* Type = AssetTypes.FindByExtension("png");
class MAssetTypes final : public TKeyedRegistry<FAssetTypeDesc, &FAssetTypeDesc::Name>
{
public: // Functions
    /** The type whose source files have the extension Extension (without the dot), compared without regard to case; null
     *  for files that are not assets */
    [[nodiscard]] const FAssetTypeDesc* FindByExtension(FStringView Extension) const;

    /** Every type, in their list order */
    [[nodiscard]] TArray<const FAssetTypeDesc*> GetSorted() const;

    /** The extensions, without dots, of every type whose asset is one file, so that can be imported */
    [[nodiscard]] TArray<FString> GetFileExtensions() const;

    /** Checks that no two types share an extension */
    void Validate(const MRegistries& Registries) const override;
};
