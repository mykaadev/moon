#pragma once

#include "CoreMinimal.h"

// What a module's Startup gets: the application's registries and services. The application
// owns each of them, and they outlive every module
//
//     void Startup(const FModuleContext& Context) override
//     {
//         MTerrain::RegisterSubsystem(Context.Types, &Context.Jobs, &Context.Loader, Context.Debug);
//     }
struct FModuleContext final
{
    /** The component, behavior and scene subsystem types, owned by the application */
    class MComponentRegistry& Types;

    /** The subsystems that live across the whole session, owned by the application */
    class MSession& Session;

    /** The worker threads, owned by the application */
    class MJobSystem& Jobs;

    /** The settings, owned by the application */
    class MSettings& Settings;

    /** The assets of the project's content, owned by the application */
    const class MAssetRegistry& AssetRegistry;

    /** Loads meshes and their data on worker threads, owned by the application's GPU assets */
    class MAssetLoader& Loader;

    /** The flipbook animations of the project's content, owned by the application */
    class MFlipbookLibrary& Flipbooks;

    /** The sound output, owned by the application */
    class MAudio& Audio;

    /** The debug drawing, owned by the application's session; null in Shipping builds */
    class MDebugDraw* Debug = nullptr;
};
