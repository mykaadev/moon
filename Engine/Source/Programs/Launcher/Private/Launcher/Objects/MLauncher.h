#pragma once

#include "Application/Objects/MApplicationClient.h"
#include "Core/CoreMinimal.h"
#include "Launcher/ProjectBrowser/Types/FProjectBrowserData.h"

// The launcher program: runs the project browser and closes once a project's program started
class MLauncher final : public MApplicationClient
{
public: // Functions
    /** A launcher for the engine in InEngineDirectory, with settings in InSettingsPath */
    MLauncher(FStringView InEngineDirectory, FStringView InSettingsPath, FStringView InProjectFile);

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

    /** The .project file that the launcher was started for; empty when it shows the list */
    FString ProjectFile;

    /** The project browser's state */
    FProjectBrowserData Data;
};
