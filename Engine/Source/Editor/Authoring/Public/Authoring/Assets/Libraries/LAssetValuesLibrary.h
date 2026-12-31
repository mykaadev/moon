#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Objects/MStructObject.h"

// Reads and changes the values of asset files that hold one struct, such as data files
class LAssetValuesLibrary final
{
public: // Functions
    LAssetValuesLibrary() = delete;

    /** The values that the file of Asset holds now; fails for an asset of another form */
    [[nodiscard]] static TResult<MStructObject> Read(
        const class MAssetRegistry& Assets, const class MComponentRegistry& Types, FAssetId Asset);

    /**
     * Runs Edit on the values that the file of Asset holds now, and saves them as a change that undo takes back.
     * Title names it, or is empty for "Change" and the asset's name. Nothing changes when Edit fails
     */
    [[nodiscard]] static TResult<void> Change(class MHistory& History, class MAssetRegistry& Assets,
        const class MComponentRegistry& Types, FStringView Title, FAssetId Asset, const TFunction<TResult<void>(const MStructObject& Values)>& Edit);

    /** The struct that Text holds, the data of an asset of Type called Name; fails for an asset of another form */
    [[nodiscard]] static TResult<const struct FStructInfo*> FindStruct(const class MAssetRegistry& Assets, const class MComponentRegistry& Types,
        FName Type, FStringView Text, FStringView Name);

private: // Functions
    /** The values in Text, the data of the asset Entry */
    [[nodiscard]] static TResult<MStructObject> Parse(const class MAssetRegistry& Assets, const class MComponentRegistry& Types,
        const struct FAssetEntry& Entry, FStringView Text);
};
