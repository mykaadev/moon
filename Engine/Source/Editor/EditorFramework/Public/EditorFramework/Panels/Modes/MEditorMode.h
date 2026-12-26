#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Types/FToolViewInput.h"

// What a mode of the editor, such as Terrain, does with the viewport while it is on. The tool with its panel owns it
class MEditorMode
{
public: // Functions
    /** Virtual, so a tool can own any mode */
    virtual ~MEditorMode() = default;

    MEditorMode(const MEditorMode&) = delete;
    MEditorMode& operator=(const MEditorMode&) = delete;

    /** The mode's id, that of its FEditorModeDesc */
    [[nodiscard]] FName GetId() const { return Id; }

    /** The mode begins, after the one before it ended; nothing by default */
    virtual void Enter() {}

    /** The mode ends: forgets what was half done; nothing by default */
    virtual void Leave() {}

    /** Advances the mode by a frame, right after its tool; nothing by default */
    virtual void Update() {}

    /** Uses the mouse over the viewport, each frame, as MEditorTool::HandleViewInput does; false by default */
    virtual bool HandleViewInput(const FToolViewInput& /*Input*/) { return false; }

    /** Adds what the mode shows in the viewport's scene, such as the ring of a brush; nothing by default */
    virtual void AddViewShapes(TArray<struct FDebugShape>& /*Out*/) const {}

protected:
    /** The mode InId of the editor InEditor */
    MEditorMode(class IEditorContext& InEditor, FName InId) : Editor(InEditor), Id(InId) {}

    /** The editor */
    class IEditorContext& Editor;

private: // Variables
    /** The mode's id */
    FName Id;
};
