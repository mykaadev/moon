#include "Application/UI/SViewMenu.h"

#include "Application/MApplication.h"
#include "UI/Widgets/SUI.h"
#include "UI/MUIContext.h"

void SViewMenu::DrawItems(MApplication& Application)
{
    const FUIStyle& Style = Application.GetUI().GetStyle();
    if (SUI::MenuItem("Compact", "", Style.Density == EUIDensity::Compact))
    {
        Application.SetUserSetting("ui.Density", "Compact");
    }
    if (SUI::MenuItem("Comfortable", "", Style.Density == EUIDensity::Comfortable))
    {
        Application.SetUserSetting("ui.Density", "Comfortable");
    }
    SUI::Separator();
    static constexpr float Scales[] = {1.0f, 1.25f, 1.5f};
    for (const float Scale : Scales)
    {
        if (SUI::MenuItem(FString::Format("UI scale {:.0f}%", Scale * 100.0f), "", FMath::IsNearlyEqual(Style.Scale, Scale)))
        {
            Application.SetUserSetting("ui.Scale", FString::Format("{}", Scale));
        }
    }
}
