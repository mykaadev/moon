#pragma once

#include "Core/CoreMinimal.h"

// Asks the open editor of a project over a local pipe, with a connection of its own for each question
class MEditorLink final
{
public: // Functions
    /** Asks the editor of the project with the content folder ContentDirectory */
    explicit MEditorLink(FStringView ContentDirectory);

    /** The editor's answer to Request, one line of JSON. An error tells why there is none. IsCancelled is asked while it waits */
    [[nodiscard]] TResult<FString> Ask(FStringView Request, const TFunction<bool()>& IsCancelled);

private: // Functions
    /** The connection, once the editor listens and nobody else asks it */
    [[nodiscard]] TResult<TUniquePtr<class MLocalPipe>> Connect(const TFunction<bool()>& IsCancelled) const;

private: // Variables
    /** The most seconds that an editor may take to begin. One that is minimized does not begin */
    static constexpr double BeginSeconds = 5.0;

    /** The most seconds to wait for an editor that answered before: it may start again after a build */
    static constexpr double RestartSeconds = 60.0;

    /** The seconds between two looks */
    static constexpr double LookSeconds = 0.005;

    /** The name of the editor's pipe */
    FString PipeName;

    /** Whether an editor answered before */
    bool bAnswered = false;
};
