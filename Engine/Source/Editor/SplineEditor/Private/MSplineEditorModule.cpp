#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "EditorFramework/EditorRegistries/Registries/MEditorToolRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MEntityKindRegistry.h"
#include "SplineEditor/SplinePanel/Tools/MSplineTool.h"
#include "World/Objects/MWorld.h"
#include "World/Splines/Components/CSplineComponent.h"

// The handles that draw and change splines in the viewport, and the Spline panel
class MSplineEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FEntityKindDesc Spline = FEntityKindDesc::Of<CSplineComponent>("Spline", 200);
        Spline.Icon = EUIIcon::Link;
        Registries.GetRegistry<MEntityKindRegistry>().Register(MoveTemp(Spline));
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
