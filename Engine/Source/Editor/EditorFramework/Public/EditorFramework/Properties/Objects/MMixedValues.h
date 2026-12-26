#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/FReflectionInfo.h"

// The values that differ among objects of one struct that are edited together, found when one is first asked for
class MMixedValues final
{
public: // Functions
    /** The values of InObject, an instance of InStruct, against those of the other objects, which InFindOthers gives */
    MMixedValues(const FStructInfo& InStruct, const void* InObject, TFunction<TArray<const void*>()> InFindOthers);

    /** True when another object holds another value at Path, such as "Local.Location" or "Stops[0].Wait"; not for a struct as a whole */
    [[nodiscard]] bool Contains(FStringView Path);

    /** Finds them again at the next question; for a change of the objects */
    void Forget();

    /** Gives Context what the grid asks and tells about them. Revealed keeps the paths of the values whose field shows, each after Name */
    static void SetHooks(
        struct FPropertyGridContext& Context, const TSharedPtr<MMixedValues>& Mixed, FStringView Name, TArray<FString>& Revealed);

private: // Functions
    /** True when Path leads into a list or a value of any type that differs as a whole, so that what is at Path may be equal */
    [[nodiscard]] bool IsInMixed(FStringView Path) const;

private: // Variables
    /** The struct of the objects */
    const FStructInfo& Struct;

    /** The object whose values show */
    const void* Object;

    /** Gives the other objects */
    TFunction<TArray<const void*>()> FindOthers;

    /** True when the others and the paths are found */
    bool bFound = false;

    /** The other objects */
    TArray<const void*> Others;

    /** The paths of the values that differ, without those in a list */
    TArray<FString> Paths;
};
