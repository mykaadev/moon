#pragma once

#include "Assets/AssetsTypes.h"
#include "CoreMinimal.h"
#include "Modules/TKeyedRegistry.h"

// The kinds of asset that modules own. Assets makes it; each module registers the kinds it loads
// and keeps their names as constants. A name or an extension belongs to one kind: a second one is
// a check failure
//
//     void Register(MRegistries& Registries) override
//     {
//         FAudioAssetKinds::Register(Registries.Get<MAssetKinds>());
//     }
//     const FAssetKindDesc* Kind = Kinds.FindByExtension("png");
class MAssetKinds final : public TKeyedRegistry<FAssetKindDesc, &FAssetKindDesc::Name>
{
public: // Functions
    /** The kind whose source files have the extension Extension (without the dot), compared without regard to case; null
     *  for files that are not assets */
    [[nodiscard]] const FAssetKindDesc* FindByExtension(FStringView Extension) const;

    /** Every kind, in their list order */
    [[nodiscard]] TArray<const FAssetKindDesc*> GetSorted() const;

    /** Checks that no two kinds share an extension */
    void Validate(const MRegistries& Registries) const override;
};
