#pragma once

#include "Core/Commands/Types/CommandsTypes.h"
#include "Core/CoreMinimal.h"

// An undo history for undoable commands
class ICommandHistory
{
public: // Functions
    /** Destructor */
    virtual ~ICommandHistory() = default;

    /** Opens a change titled Title, made by Source, or joins the one open already */
    virtual void Begin(FStringView Title, EChangeSource Source) = 0;

    /** Records Line, the command that made the open change */
    virtual void AddCommand(FStringView Line) = 0;

    /** Closes the change that the matching Begin opened */
    virtual void End() = 0;

    /** Takes back everything since the outermost Begin, and closes the change that the matching Begin opened. An error tells
     * what stayed */
    virtual TResult<void> Cancel() = 0;

    /** True between Begin and its End */
    [[nodiscard]] virtual bool IsOpen() const = 0;
};
