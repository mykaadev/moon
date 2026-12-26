#pragma once

#include "Core/Commands/Types/CommandsTypes.h"
#include "Core/CoreMinimal.h"

// Finds what the editor drew by its name, so that the lines of a command file do not have to say where it is
class LScriptWidgetsLibrary final
{
public: // Functions
    LScriptWidgetsLibrary() = delete;

    /** Runs Run once the widgets of a frame are known, and gives its result */
    [[nodiscard]] static FCommandResult RunLater(class MEditor& Editor, TFunction<TResult<FCommandResult>()> Run);

    /** The corners on the screen of the widget Name in the last frame, in front of all others with that name. Name is the id of
     * the widget, or its type and its id, such as Button/Tidy */
    [[nodiscard]] static TResult<void> Find(MEditor& Editor, FStringView Name, FVector2& OutMin, FVector2& OutMax);

    /** The corners of the area that holds every widget of Names, with commas between them, and Margin around it */
    [[nodiscard]] static TResult<void> FindAround(MEditor& Editor, FStringView Names, float Margin, FVector2& OutMin, FVector2& OutMax);
};
