#include "Application/Widgets/WViewMenuWidget.h"

#include "Application/Objects/MApplication.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"

void WViewMenuWidget::DrawItems(MApplication& Application)
{
    // The scales, and the one in use; the UI context applies and keeps a new one
    MUIContext& UI = Application.GetUI();
    for (const float Scale : LUIStylesLibrary::GetScales())
    {
        if (LUILibrary::MenuItem(FString::Format("UI Scale {:.0f}%", Scale * 100.0f), "", LMathLibrary::IsNearlyEqual(UI.GetStyle().Scale, Scale)))
        {
            UI.SetScale(Scale);
        }
    }
}
