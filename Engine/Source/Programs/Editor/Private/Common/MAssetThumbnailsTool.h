#pragma once

#include "Common/Data/FAssetThumbnailData.h"
#include "CoreMinimal.h"
#include "Panels/MEditorTool.h"

// What the editor loaded to picture assets, as a tool: the panels share it, and it lets go of
// the textures and sounds when it goes, before the renderer does
class MAssetThumbnailsTool final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId{"Editor.Thumbnails"};

    /** The asset pictures of InEditor */
    explicit MAssetThumbnailsTool(class MEditor& InEditor);

    /** What was loaded to picture assets, written only by their library */
    [[nodiscard]] FAssetThumbnailData& GetData() { return Data; }

private: // Variables
    /** What was loaded to picture assets */
    FAssetThumbnailData Data;
};
