#pragma once

#include "Core/CoreMinimal.h"
#include "McpEditor/Assistants/Types/EAssistantAccess.h"

// What the person allows AI programs in a project. It is kept on this computer for the project's own folder, so a copy of the
// project, or a project of somebody else with the same name, begins with Off
class LAssistantAccessLibrary final
{
public: // Functions
    LAssistantAccessLibrary() = delete;

    /** The names of the levels, in the order of EAssistantAccess */
    static constexpr FStringView Names[] = {"Off", "Read", "Full"};

    /** The level called Name, in any case, or unset */
    [[nodiscard]] static TOptional<EAssistantAccess> Find(FStringView Name);

    /** What the person chose for the project with the content folder ContentDirectory; Off when they never chose */
    [[nodiscard]] static EAssistantAccess Load(FStringView ContentDirectory);

    /** Keeps Access for the project with the content folder ContentDirectory */
    static TResult<void> Save(FStringView ContentDirectory, EAssistantAccess Access);

private: // Functions
    /** The file that keeps the choice for the project with the content folder ContentDirectory */
    [[nodiscard]] static TResult<FString> GetFile(FStringView ContentDirectory);
};
