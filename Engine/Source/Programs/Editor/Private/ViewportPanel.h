#pragma once

#include "CoreMinimal.h"
#include "Rendering/Camera2D.h"
#include "World/World.h"

// The Viewport panel (Level.Viewport): the shown world drawn into a picture. While stopped,
// it shows the world from above through the editor's camera: drag with the right or middle
// button to pan, turn the wheel to zoom toward the mouse. While the game plays, it shows the
// world through the world's own camera, with the game's own drawing. A click selects the
// entity under the mouse
//
// Owner of:   the picture it draws into, the editor's camera, the world renderer it draws with
// Writes:     Start, Stop, Render
// Reads:      GetViewCenter
// Events:     none
// Uses:       the editor, the renderer, the asset manager, the UI layer
// Saved:      nothing
class SViewportPanel final
{
public: // Functions
    /** The viewport of InEditor */
    explicit SViewportPanel(class MEditor& InEditor);

    /** Releases the picture and the world renderer */
    ~SViewportPanel();

    SViewportPanel(const SViewportPanel&) = delete;
    SViewportPanel& operator=(const SViewportPanel&) = delete;

    /** Registers the panel */
    void Start();

    /** Removes the panel */
    void Stop();

    /** Draws the shown world into the picture. The editor calls it once per frame, after the panels were laid out */
    void Render(class MRenderer& Renderer);

    /** The world point at the middle of the view, on the ground */
    [[nodiscard]] FVector GetViewCenter() const;

private:
    /** Draws the panel: the picture, and the mouse's pan, zoom and selection */
    void Draw();

    /** Draws a line every meter, or every ten when meters would be too close, and the two axes */
    void DrawGrid(class MRenderer& Renderer) const;

    /** Draws a small circle at each entity, larger and in the accent color for the selected one */
    void DrawMarkers(class MRenderer& Renderer, MWorld& World, bool bOnlySelected) const;

    /** The entity drawn nearest to PlanePoint, a point of the 2D plane in centimeters, or an invalid handle */
    [[nodiscard]] FEntity PickEntity(MWorld& World, FVector2 PlanePoint) const;

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** Draws the world's sprites into the picture */
    TUniquePtr<class MWorldRenderer> WorldRenderer;

    /** The picture the world is drawn into */
    TUniquePtr<class MTexture> Picture;

    /** The size the picture must have, in pixels, from the last time the panel was drawn */
    FVector2 WantedPictureSize;

    /** The editor's camera, in centimeters of the 2D plane and pixels of the picture */
    FCamera2D Camera;

    /** The camera of the last picture: the editor's, or the world's while playing */
    FCamera2D LastCamera;

    /** True when the panel was drawn in this frame, so the picture is seen */
    bool bDrawn = false;
};
