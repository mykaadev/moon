#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"

// The ids of the editor's own panels. Layout files save them, so they never change
struct FEditorPanels final
{
    /** The viewport, which shows the open scene */
    static constexpr FName Viewport = FName("Scene.Viewport");

    /** The Outliner, the entities of the open scene */
    static constexpr FName Outliner = FName("Scene.Outliner");

    /** The Scenes panel, the scenes of the project */
    static constexpr FName Scenes = FName("Scene.Scenes");

    /** The Details panel, the selection's properties */
    static constexpr FName Details = FName("Scene.Details");

    /** The History panel, the undo history */
    static constexpr FName History = FName("Scene.History");

    /** The Prefab Instances panel, the instances of the open prefab */
    static constexpr FName PrefabInstances = FName("Scene.PrefabInstances");

    /** The Lights panel, every light of the scene */
    static constexpr FName Lights = FName("Scene.Lights");

    /** The Problems panel, the content checks' findings */
    static constexpr FName Problems = FName("Debug.Problems");

    /** The Audio Mixer, the volumes and the sounds that play */
    static constexpr FName AudioMixer = FName("Debug.AudioMixer");

    /** The Physics panel, the bodies and what touches */
    static constexpr FName Physics = FName("Debug.Physics");

    /** The Debug Draw panel, the kinds of debug drawing */
    static constexpr FName DebugDraw = FName("Debug.DebugDraw");

    /** The Reference Viewer, the links between assets */
    static constexpr FName References = FName("Editor.References");

    /** The Shared Properties window, the values that several assets share */
    static constexpr FName SharedProperties = FName("Editor.SharedProperties");

    /** The Tests panel, the tests of the game and of the engine */
    static constexpr FName Tests = FName("Debug.Tests");

    /** The Content Browser, the project's assets */
    static constexpr FName ContentBrowser = FName("Assets.ContentBrowser");

    /** The Zip Project window, the steps that make the game ready for others */
    static constexpr FName ShareGame = FName("Editor.ShareGame");

    /** The Project Settings window */
    static constexpr FName ProjectSettings = FName("Editor.ProjectSettings");
};
