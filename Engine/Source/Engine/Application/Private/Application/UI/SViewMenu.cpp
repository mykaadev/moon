#include "Application/UI/SViewMenu.h"

#include "Application/MApplication.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"

void SViewMenu::DrawItems(MApplication& Application)
{
    // The scales, and the one in use; the UI context applies and keeps a new one
    MUIContext& UI = Application.GetUI();
    for (const float Scale : FUIStyles::GetScales())
    {
        if (SUI::MenuItem(FString::Format("UI Scale {:.0f}%", Scale * 100.0f), "", FMath::IsNearlyEqual(UI.GetStyle().Scale, Scale)))
        {
            UI.SetScale(Scale);
        }
    }
}
