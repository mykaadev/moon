#include "Application/DeveloperTools/Widgets/WDeveloperToolsWidget.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/Objects/MApplication.h"
    #include "Application/Widgets/WViewMenuWidget.h"
    #include "Application/DeveloperTools/Libraries/LDeveloperToolsLibrary.h"
    #include "Input/Subsystems/SInputSubsystem.h"
    #include "UI/Objects/MUIContext.h"
    #include "UI/Libraries/LUILibrary.h"
    #include "UI/Widgets/WUICanvasWidget.h"

WDeveloperToolsWidget::WDeveloperToolsWidget(MApplication& InApplication, TOptional<EKey> InToggleKey, TOptional<EKey> InBarKey)
    : Application(InApplication), CommandBar(InApplication, InBarKey)
{
    Data.ToggleKey = InToggleKey;
}

TUniquePtr<WDeveloperToolsWidget> WDeveloperToolsWidget::Create(MApplication& Application, const FApplicationDesc& Desc)
{
    if (Desc.DeveloperTools == EDeveloperTools::None)
    {
        return nullptr;
    }

    // The overlay toggles with its key and draws its menu bar; docked panels always show
    const bool bOverlay = Desc.DeveloperTools == EDeveloperTools::Overlay;
    TUniquePtr<WDeveloperToolsWidget> Tools = MakeUnique<WDeveloperToolsWidget>(Application, bOverlay ? Desc.DeveloperKey : TOptional<EKey>(), Desc.CommandBarKey);
    Application.GetUI().SetPanelsVisible(!bOverlay);
    return Tools;
}

void WDeveloperToolsWidget::Update()
{
    LDeveloperToolsLibrary::Update(Data, Application);
    if (LDeveloperToolsLibrary::IsMenuBarShown(Data, Application))
    {
        DrawMenuBar();
    }
    CommandBar.Update();
}

void WDeveloperToolsWidget::DrawMenuBar()
{
    if (!LUILibrary::BeginMainMenuBar())
    {
        return;
    }

    LUILibrary::MenuBarBrand("Moon");
    if (LUILibrary::BeginMenu("Window"))
    {
        LUILibrary::PanelMenuItems();
        LUILibrary::Separator();
        if (LUILibrary::BeginMenu("Layout"))
        {
            LUILibrary::LayoutMenuItems();
            LUILibrary::EndMenu();
        }
        LUILibrary::EndMenu();
    }
    if (LUILibrary::BeginMenu("View"))
    {
        WViewMenuWidget::DrawItems(Application);
        LUILibrary::EndMenu();
    }
    LUILibrary::Text(FString::Format("{} hides this", SInputSubsystem::GetKeyName(Data.ToggleKey.GetValue())), EUITone::Faint);
    LUILibrary::EndMainMenuBar();
}

#endif
