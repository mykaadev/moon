#include "Launcher/Objects/MLauncher.h"

#include "Application/Objects/MApplication.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Launcher/ProjectBrowser/Libraries/LProjectBrowserLibrary.h"
#include "Launcher/ProjectBrowser/Widgets/WProjectBrowserWidget.h"
#include "Rendering/Objects/MRenderer.h"

MLauncher::MLauncher(FStringView InEngineDirectory, FStringView InSettingsPath, FStringView InProjectFile)
    : EngineDirectory(InEngineDirectory), SettingsPath(InSettingsPath), ProjectFile(InProjectFile)
{
}

void MLauncher::OnStart(MApplication& /*Application*/)
{
    LProjectBrowserLibrary::Start(Data, EngineDirectory, SettingsPath, ProjectFile);
}

void MLauncher::OnUpdate(MApplication& Application, float /*DeltaTime*/)
{
    if (LProjectBrowserLibrary::Update(Data, Application.GetSubsystem<MSettingRegistry>()))
    {
        Application.RequestExit();
    }
    LProjectBrowserLibrary::LoadPictures(Data, Application.GetSubsystem<MRenderer>());
    WProjectBrowserWidget::Draw(Data, Application);
}

void MLauncher::OnShutdown(MApplication& /*Application*/)
{
    LProjectBrowserLibrary::CancelBuild(Data);

    // The renderer stops after this, and the pictures are its textures
    Data.Pictures.Clear();
}
