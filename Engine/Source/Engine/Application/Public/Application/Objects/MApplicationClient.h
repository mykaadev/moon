#pragma once

#include "Core/CoreMinimal.h"

// What an application runs: a game, a tool or the launcher; override the callbacks you need
class MApplicationClient
{
public: // Functions
    /** Destroys the client */
    virtual ~MApplicationClient() = default;

    /** Called once, before the first frame */
    virtual void OnStart(class MApplication& /*Application*/) {}

    /** Called zero or more times per frame, each call advancing FixedDeltaTime seconds */
    virtual void OnFixedUpdate(class MApplication& /*Application*/, float /*FixedDeltaTime*/) {}

    /** Called once per frame, with the seconds of the game since the previous frame, which p.TimeScale changes */
    virtual void OnUpdate(class MApplication& /*Application*/, float /*DeltaTime*/) {}

    /** Called once per frame before the world is drawn, for backdrops such as a starfield */
    virtual void OnRenderBackground(class MRenderer& /*Renderer*/) {}

    /** Called once per frame after the world is drawn, for overlays such as rings */
    virtual void OnRender(class MRenderer& /*Renderer*/) {}

    /** Draws the game's screens, such as HUD and menus, over the picture */
    virtual void OnDrawUI(const class WUICanvasWidget& /*Canvas*/, const TOptional<struct FCameraView>& /*View*/) {}

    /** Called before the game's world is replaced, while its entities exist */
    virtual void OnWorldReset() {}

    /** Called when the program goes away, such as a minimized window or a game in the background of a phone, and when it is back. No frame runs in
     * between, and a phone may end the program there, so a game saves here */
    virtual void OnAway(class MApplication& /*Application*/, bool /*bAway*/) {}

    /** Called after an update in which the game called QuitGame; the default exits */
    virtual void OnQuitGame(class MApplication& Application, int32 ExitCode);

    /** Called when the user closes the window; return true to quit; RequestExit does not call it */
    virtual bool OnCloseRequested(class MApplication& /*Application*/) { return true; }

    /** Called once, after the last frame */
    virtual void OnShutdown(class MApplication& /*Application*/) {}

    /** True while a world of its own, such as a tool's, still makes something its picture will show */
    [[nodiscard]] virtual bool IsLoading() const { return false; }
};
