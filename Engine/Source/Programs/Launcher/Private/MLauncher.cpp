#include "MLauncher.h"

#include "Application/MApplication.h"
#include "Assets/MAssetKinds.h"
#include "ProjectBrowser/Library/FProjectBrowser.h"
#include "ProjectBrowser/UI/SProjectBrowser.h"

MLauncher::MLauncher(FStringView InEngineDirectory, FStringView InSettingsPath)
    : EngineDirectory(InEngineDirectory), SettingsPath(InSettingsPath)
{
}

void MLauncher::OnStart(MApplication& Application)
{
    FProjectBrowser::Start(Data, EngineDirectory, SettingsPath, Application.GetRegistries().Get<MAssetKinds>());
}

void MLauncher::OnUpdate(MApplication& Application, float /*DeltaTime*/)
{
    if (FProjectBrowser::Update(Data))
    {
        Application.RequestExit();
    }
    SProjectBrowser::Draw(Data, Application);
}

void MLauncher::OnShutdown(MApplication& /*Application*/)
{
    FProjectBrowser::CancelBuild(Data);
}
