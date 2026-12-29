#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Types/FToolViewInput.h"

// What a tool does while the left button is held in the viewport, such as moving a point. A tool starts it with IEditorContext::BeginDrag, and
// the editor runs it: all that it does to the scene is one step to undo, and Esc takes it back. It also ends when Play, another mode, another
// document or a hidden viewport takes the mouse away; what was done so far stays then, as when the button is let go
class MViewDrag
{
public: // Functions
    virtual ~MViewDrag() = default;

    MViewDrag(const MViewDrag&) = delete;
    MViewDrag& operator=(const MViewDrag&) = delete;

    /** Follows the mouse: in the frame that starts it, and then each frame while the button is held */
    virtual void Move(const FToolViewInput& Input) = 0;

    /** The button was let go. False takes everything back, such as when things are where they were */
    [[nodiscard]] virtual bool Finish() { return true; }

    /** Puts back what is not in the scene, which the editor does itself; nothing by default */
    virtual void TakeBack() {}

protected: // Functions
    MViewDrag() = default;
};
