#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"

// Carries a change of one object's property over to other objects that are edited with it
class LPropertyChangesLibrary final
{
public: // Functions
    LPropertyChangesLibrary() = delete;

    /** The numbers of Target's value as the grid shows them; empty for other values */
    [[nodiscard]] static TArray<float> GetNumbers(const struct FPropertyTarget& Target);

    /** Notes in Changes that Edit is about to change Target, the value at Path, with the numbers it has now; each path once */
    static void Keep(
        TArray<FPropertyChange>& Changes, FStringView Path, const FPropertyEdit& Edit, const TResult<struct FPropertyTarget>& Target);

    /** Gives To what Change changed in From: the whole value, or only the numbers that differ or that Enter set */
    static void Copy(const FPropertyChange& Change, const struct FPropertyTarget& From, const struct FPropertyTarget& To);

    /** True when Object and Other differ in Property itself, and not only in values inside it that have rows of their own */
    [[nodiscard]] static bool IsMixed(const FPropertyInfo& Property, const void* Object, const void* Other);

    /** The paths of the values in which an object of Others differs from Object, all of them of Struct */
    [[nodiscard]] static TArray<FString> FindMixed(const FStructInfo& Struct, const void* Object, TArrayView<const void* const> Others);

private: // Functions
    /** Writes numbers that GetNumbers gave back into Target's value */
    static void SetNumbers(const struct FPropertyTarget& Target, const TArray<float>& Numbers);

    /** Adds to Paths those of FindMixed, each after Prefix */
    static void AddMixed(TArray<FString>& Paths, FStringView Prefix, const FStructInfo& Struct, const void* Object, TArrayView<const void* const> Others);

private: // Variables
    /** The least a number must change by to count as changed */
    static constexpr float NumberTolerance = 1.0e-3f;
};
