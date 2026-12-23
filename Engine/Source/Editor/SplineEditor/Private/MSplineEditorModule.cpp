#include "EditorRegistries/MEditorTools.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "SplinePanel/UI/SSplinePanel.h"

// The handles that draw and change splines in the viewport, and the Spline panel
class MSplineEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FEditorToolDesc Desc;
        Desc.Id = SSplinePanel::ToolId;
        Desc.Create = [](MEditorContext& Editor) -> TUniquePtr<MEditorTool>
        {
            return MakeUnique<SSplinePanel>(Editor);
        };
        Registries.GetRegistry<MEditorTools>().Register(MoveTemp(Desc));
    }
};

IMPLEMENT_MODULE(MSplineEditorModule)
