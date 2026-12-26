#pragma once

#include "Conditions/Types/FCondition.h"
#include "Core/CoreMinimal.h"
#include "World/Types/ComponentsTypes.h"

// Tests and describes lists of conditions
class LConditionsLibrary final
{
public: // Functions
    LConditionsLibrary() = delete;

    /** True when each of Conditions holds, and so for none. A place in the list without a condition never holds */
    [[nodiscard]] static bool AreTrue(TArrayView<const TAnyOf<FCondition>> Conditions, const FConditionRun& Run);

    /** Conditions in a few words, with Between between them, such as "Speed > 5 and Aiming" */
    [[nodiscard]] static FString GetText(TArrayView<const TAnyOf<FCondition>> Conditions, FStringView Between = " and ");

    /** The first problem of Conditions, or an empty text */
    [[nodiscard]] static FString FindProblem(TArrayView<const TAnyOf<FCondition>> Conditions);

    /** Adds to Out the names of the values of the graph that Conditions look at */
    static void AddValueNames(TArrayView<const TAnyOf<FCondition>> Conditions, TArray<FString>& Out);

    /** The conditions that do not hold, each with what it looks at now, such as "Speed > 5 (2.5 now)" */
    [[nodiscard]] static FString Explain(TArrayView<const TAnyOf<FCondition>> Conditions, const FConditionRun& Run);

    /** What, How and With in a few words: "Speed > 5", or only "Aiming" when it has to be true */
    [[nodiscard]] static FString GetComparisonText(FStringView What, EComparison How, FStringView With);
};
