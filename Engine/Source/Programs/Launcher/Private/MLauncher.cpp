#include "MLauncher.h"

#include "Application/MApplication.h"
#include "Settings/MSettings.h"
#include "ProjectBrowser/Library/FProjectBrowser.h"
#include "ProjectBrowser/UI/SProjectBrowser.h"
#include "Rendering/MRenderer.h"

MLauncher::MLauncher(FStringView InEngineDirectory, FStringView InSettingsPath, FStringView InProjectFile)
    : EngineDirectory(InEngineDirectory), SettingsPath(InSettingsPath), ProjectFile(InProjectFile)
{
}

void MLauncher::OnStart(MApplication& /*Application*/)
{
    FProjectBrowser::Start(Data, EngineDirectory, SettingsPath, ProjectFile);
}

void MLauncher::OnUpdate(MApplication& Application, float /*DeltaTime*/)
{
    if (FProjectBrowser::Update(Data, Application.GetSubsystem<MSettings>()))
    {
        Application.RequestExit();
    }
    FProjectBrowser::LoadPictures(Data, Application.GetSubsystem<MRenderer>());
    SProjectBrowser::Draw(Data, Application);
}

void MLauncher::OnShutdown(MApplication& /*Application*/)
{
    FProjectBrowser::CancelBuild(Data);

    // The renderer stops after this, and the pictures are its textures
    Data.Pictures.Clear();
}
