#pragma once

#include "Commands/CommandsTypes.h"
#include "CoreMinimal.h"

// An undo history for undoable commands
class MCommandHistory
{
public: // Functions
    /** Destructor */
    virtual ~MCommandHistory() = default;

    /** Opens a change titled Title, made by Source, or joins the one open already */
    virtual void Begin(FStringView Title, EChangeSource Source) = 0;

    /** Records Line, the command that made the open change */
    virtual void AddCommand(FStringView Line) = 0;

    /** Closes the change that the matching Begin opened */
    virtual void End() = 0;
};
