#include "DeveloperTools/UI/SDeveloperTools.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/MApplication.h"
    #include "Application/UI/SViewMenu.h"
    #include "DeveloperTools/Library/FDeveloperTools.h"
    #include "Input/MInput.h"
    #include "UI/MUIContext.h"
    #include "UI/Widgets/SUI.h"
    #include "UI/Widgets/SUICanvas.h"

SDeveloperTools::SDeveloperTools(MApplication& InApplication, TOptional<EKey> InToggleKey, TOptional<EKey> InBarKey)
    : Application(InApplication), CommandBar(InApplication, InBarKey), Console(InApplication), Insights(InApplication)
{
    Data.ToggleKey = InToggleKey;
}

TUniquePtr<SDeveloperTools> SDeveloperTools::Create(MApplication& Application, const FApplicationDesc& Desc)
{
    if (Desc.DeveloperTools == EDeveloperTools::None)
    {
        return nullptr;
    }

    // The overlay toggles with its key and draws its menu bar; docked panels always show
    const bool bOverlay = Desc.DeveloperTools == EDeveloperTools::Overlay;
    TUniquePtr<SDeveloperTools> Tools = MakeUnique<SDeveloperTools>(Application, bOverlay ? Desc.DeveloperKey : TOptional<EKey>(), Desc.CommandBarKey);
    Tools->Start();
    Application.GetUI().SetPanelsVisible(!bOverlay);
    return Tools;
}

void SDeveloperTools::Start()
{
    Console.Start();
    Insights.Start();
}

SDeveloperTools::~SDeveloperTools()
{
    Console.Stop();
    Insights.Stop();
}

void SDeveloperTools::Update()
{
    FDeveloperTools::Update(Data, Application);
    if (FDeveloperTools::IsMenuBarShown(Data, Application))
    {
        DrawMenuBar();
    }
    CommandBar.Update();
    Console.Update();
    Insights.Update();
}

void SDeveloperTools::DrawMenuBar()
{
    if (!SUI::BeginMainMenuBar())
    {
        return;
    }

    SUI::MenuBarBrand("Moon");
    if (SUI::BeginMenu("Window"))
    {
        SUI::PanelMenuItems();
        SUI::Separator();
        if (SUI::BeginMenu("Layout"))
        {
            SUI::LayoutMenuItems();
            SUI::EndMenu();
        }
        SUI::EndMenu();
    }
    if (SUI::BeginMenu("View"))
    {
        SViewMenu::DrawItems(Application);
        SUI::EndMenu();
    }
    SUI::Text(FString::Format("{} hides this", MInput::GetKeyName(Data.ToggleKey.GetValue())), EUITone::Faint);
    SUI::EndMainMenuBar();
}

#endif
