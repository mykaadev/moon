#include "MLauncher.h"

#include "Application/MApplication.h"
#include "ProjectBrowser/Library/FProjectBrowser.h"
#include "ProjectBrowser/UI/SProjectBrowser.h"
#include "Rendering/MRenderer.h"

MLauncher::MLauncher(FStringView InEngineDirectory, FStringView InSettingsPath)
    : EngineDirectory(InEngineDirectory), SettingsPath(InSettingsPath)
{
}

void MLauncher::OnStart(MApplication& /*Application*/)
{
    FProjectBrowser::Start(Data, EngineDirectory, SettingsPath);
}

void MLauncher::OnUpdate(MApplication& Application, float /*DeltaTime*/)
{
    if (FProjectBrowser::Update(Data))
    {
        Application.RequestExit();
    }
    FProjectBrowser::LoadTemplatePictures(Data, Application.GetSubsystem<MRenderer>());
    SProjectBrowser::Draw(Data, Application);
}

void MLauncher::OnShutdown(MApplication& /*Application*/)
{
    FProjectBrowser::CancelBuild(Data);

    // The renderer stops after this, and the pictures are its textures
    Data.TemplatePictures.Clear();
}
