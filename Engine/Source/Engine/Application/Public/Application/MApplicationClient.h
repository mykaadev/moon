#pragma once

#include "CoreMinimal.h"

// What an application runs: a game, a tool, or the launcher. Override the callbacks that
// you need; the others do nothing.
//
// Order of calls:
//   OnStart                once, before the first frame
//   each frame:
//     OnFixedUpdate        zero or more times, each one advancing a fixed amount of time
//     OnUpdate             once, with the real time since the previous frame
//     OnRender             once, to draw the frame
//   OnShutdown             once, after the last frame
//
// Simulation that must behave the same at each frame rate (movement, physics) belongs in
// OnFixedUpdate. Tool panels can be built in OnUpdate or OnRender; a game draws its screens in OnDrawUI
class MApplicationClient
{
public: // Functions
    /** Destroys the client */
    virtual ~MApplicationClient() = default;

    /** Called once, before the first frame */
    virtual void OnStart(class MApplication& /*Application*/) {}

    /** Called zero or more times per frame, each call advancing FixedDeltaTime seconds */
    virtual void OnFixedUpdate(class MApplication& /*Application*/, float /*FixedDeltaTime*/) {}

    /** Called once per frame, with the real seconds since the previous frame */
    virtual void OnUpdate(class MApplication& /*Application*/, float /*DeltaTime*/) {}

    /** Called once per frame before the world is drawn, with the world's camera set, for backdrops such as a starfield. Does not change state */
    virtual void OnRenderBackground(class MRenderer& /*Renderer*/) {}

    /** Called once per frame after the world is drawn, for what goes on top in the world, such as rings around things. Does not change state */
    virtual void OnRender(class MRenderer& /*Renderer*/) {}

    /** Draws the game's screens, such as its HUD and menus, over the game's picture. View is how the picture was seen, in the canvas's points (its PixelsPerCentimeter counts points), so a world point projects onto it with View->Project(Point, Canvas.GetSize()); unset when the world has no camera */
    virtual void OnDrawUI(const class SUICanvas& /*Canvas*/, const TOptional<struct FCameraView>& /*View*/) {}

    /** Called before the game's world is replaced, while its entities still exist. A client that keeps some of them, such as an editor its selection, lets go of them here */
    virtual void OnWorldReset() {}

    /** Called when the user closes the window. Returns true to quit; false keeps running, such as to ask about unsaved work first. RequestExit does not call it */
    virtual bool OnCloseRequested(class MApplication& /*Application*/) { return true; }

    /** Called once, after the last frame */
    virtual void OnShutdown(class MApplication& /*Application*/) {}

    /** True while a world of its own, such as a tool's, still makes something its picture will show */
    [[nodiscard]] virtual bool IsLoading() const { return false; }
};
