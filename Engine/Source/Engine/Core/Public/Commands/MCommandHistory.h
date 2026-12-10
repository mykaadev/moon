#pragma once

#include "Commands/CommandsTypes.h"
#include "CoreMinimal.h"

// An undo history that undoable commands run inside. Each run opens a change titled after the
// command, records the command's line when it worked, and closes the change
//
//     History.Begin("Rename Entity", EChangeSource::Console);
//     History.AddCommand("entity.rename --entity=Ship --name=Hero");
//     History.End();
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
