#pragma once

#include "CoreMinimal.h"
#include "Panels/MEditorTool.h"
#include "Thumbnails/Data/FAssetThumbnailData.h"

// What the editor loaded to picture assets, as a tool: the panels share it, and it lets go of
// the textures and sounds when it goes, before the renderer does
class MAssetThumbnailsTool final : public MEditorTool
{
    friend class FAssetThumbnails;

public: // Functions
    /** The tool's id */
    static constexpr FName ToolId{"Editor.Thumbnails"};

    /** The asset pictures of InEditor */
    explicit MAssetThumbnailsTool(class MEditor& InEditor);

private: // Variables
    /** What was loaded to picture assets */
    FAssetThumbnailData Data;
};
