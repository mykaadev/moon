#include "Common/MAssetThumbnailsTool.h"

#include "Application/MApplication.h"
#include "MEditor.h"
#include "UI/MUIContext.h"

MAssetThumbnailsTool::MAssetThumbnailsTool(MEditor& InEditor)
    : MEditorTool(InEditor.GetApplication().GetUI().GetPanels())
{
}
