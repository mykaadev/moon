#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/OutlineHandles/Types/FOutlineHandlesData.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

// The handles in the viewport of every property with the marker Outline, such as the corners of a 2D polygon
class MOutlineHandlesTool final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.OutlineHandles");

    /** The handles of InEditor */
    explicit MOutlineHandlesTool(class MEditor& InEditor);

    bool HandleViewInput(const FToolViewInput& Input) override;
    void AddViewShapes(TArray<struct FDebugShape>& Out) const override;

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** What is selected and dragged */
    FOutlineHandlesData Data;
};
