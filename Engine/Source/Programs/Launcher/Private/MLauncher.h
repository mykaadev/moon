#pragma once

#include "Application/MApplicationClient.h"
#include "CoreMinimal.h"
#include "ProjectBrowser/Data/FProjectBrowserData.h"

// The launcher program: the application client that runs the project browser, and closes once a project's program started
class MLauncher final : public MApplicationClient
{
public: // Functions
    /** A launcher for the engine in InEngineDirectory, with its settings in InSettingsPath (empty: kept in memory only) */
    MLauncher(FStringView InEngineDirectory, FStringView InSettingsPath);

    //~ Begin MApplicationClient
    void OnStart(class MApplication& Application) override;
    void OnUpdate(class MApplication& Application, float DeltaTime) override;
    void OnShutdown(class MApplication& Application) override;
    //~ End MApplicationClient

private: // Variables
    /** The engine's folder */
    FString EngineDirectory;

    /** The settings file */
    FString SettingsPath;

    /** The project browser's state */
    FProjectBrowserData Data;
};
