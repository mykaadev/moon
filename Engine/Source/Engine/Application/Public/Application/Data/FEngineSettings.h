#pragma once

#include "CoreMinimal.h"
#include "Settings/MSettings.h"

// The engine's own settings of an application, each a handle into its settings
struct FEngineSettings final
{
    /** r.VSync: wait for the display between frames */
    TSetting<bool> VSync;

    /** r.ShadowCache: keep the farthest shadow cascade over frames */
    TSetting<bool> ShadowCache;

    /** r.OcclusionCulling: skip meshes hidden behind what the camera saw last frame */
    TSetting<bool> OcclusionCulling;

    /** r.LodError: the most pixels a simpler level of detail may stray from the full mesh on screen */
    TSetting<float> LodError;

    /** p.FixedStepRate: fixed steps per second, read at start */
    TSetting<float> FixedStepRate;

    /** p.MaxStepsPerFrame: the most fixed steps in one frame */
    TSetting<int32> MaxSteps;

    /** p.TimeScale: game time for each second of real time, a cheat */
    TSetting<float> TimeScale;

    /** log.Level: the least important log messages that are written */
    TSetting<FString> LogLevel;

    /** debug.Show: the debug drawing categories that are on, separated by commas */
    TSetting<FString> DebugShow;

    /** audio.Volume: how loud every sound plays, from 0 to 1 */
    TSetting<float> Volume;

    /** audio.MusicVolume, audio.EffectsVolume and audio.UIVolume: the volumes of the standard buses */
    TArray<TSetting<float>> BusVolumes;
};
