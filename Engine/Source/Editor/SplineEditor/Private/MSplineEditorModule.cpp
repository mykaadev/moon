#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "EditorFramework/EditorRegistries/Registries/MEditorToolRegistry.h"
#include "SplineEditor/SplinePanel/Tools/MSplineTool.h"

// The handles that draw and change splines in the viewport, and the Spline panel
class MSplineEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FEditorToolDesc Desc;
        Desc.Id = MSplineTool::ToolId;
        Desc.Create = [](IEditorContext& Editor) -> TUniquePtr<MEditorTool>
        {
            return MakeUnique<MSplineTool>(Editor);
        };
        Registries.GetRegistry<MEditorToolRegistry>().Register(MoveTemp(Desc));
    }
};

IMPLEMENT_MODULE(MSplineEditorModule)
