#pragma once

#include "Application/CommandBar/Types/CommandBarTypes.h"
#include "Core/CoreMinimal.h"

// Adds rows to the command bar and runs the ones it added
class MCommandBarSource
{
public: // Functions
    virtual ~MCommandBarSource() = default;

    /** Adds the rows that match the search */
    virtual void Find(class FCommandBarSearch& Search) = 0;

    /** Adds the rows shown before anything is typed */
    virtual void FindEmpty(class FCommandBarSearch& /*Search*/) {}

    /** Adds the rows that go first after the matches are sorted, such as the typed line */
    virtual void FindFirst(class FCommandBarSearch& /*Search*/) {}

    /** Runs Item when this source made it; its message, or its error */
    [[nodiscard]] virtual TOptional<TResult<FString>> Run(const FCommandBarItem& /*Item*/) { return TOptional<TResult<FString>>(); }

    /** Shows Item where it is kept, such as in the Content Browser; false when it cannot */
    [[nodiscard]] virtual bool Browse(const FCommandBarItem& /*Item*/) { return false; }

    /** What a search after Sign looks through, such as "Assets"; empty when this source has none */
    [[nodiscard]] virtual FString GetScope(FStringView /*Sign*/) const { return FString(); }
};
