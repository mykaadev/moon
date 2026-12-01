#include "ViewportPanel.h"

#include "Application/Application.h"
#include "Application/Game.h"
#include "Editor.h"
#include "Rendering/Renderer.h"
#include "Rendering/Texture.h"
#include "UI/UI.h"
#include "UI/UICanvas.h"
#include "UI/UIContext.h"
#include "World/Components.h"
#include "World/TopDownPlane.h"
#include "World/WorldRenderer.h"

#include <cmath>

// The id of the Viewport panel
static constexpr FStringView ViewportPanelId = "Level.Viewport";

// Zoom limits, in pixels of the picture per centimeter
static constexpr float MinZoom = 0.005f;
static constexpr float MaxZoom = 20.0f;

SViewportPanel::SViewportPanel(MEditor& InEditor)
    : Editor(InEditor)
{
    // A start that shows about 20 meters across a full-HD picture
    Camera.PixelsPerCentimeter = 0.1f;
}

SViewportPanel::~SViewportPanel() = default;

void SViewportPanel::Start()
{
    WorldRenderer = MakeUnique<MWorldRenderer>(Editor.GetApplication().GetAssets());
    Editor.GetApplication().GetUI().GetPanels().Register({
        .Id = FString(ViewportPanelId),
        .Title = "Viewport",
        .Group = "Level",
        .Icon = EUIIcon::Scene,
        .DefaultDock = EUIDock::Center,
        .bOpenByDefault = true,
        .bCanClose = false,
        .bPassesKeys = true,
        .Draw = [this]()
        {
            Draw();
        },
    });
}

void SViewportPanel::Stop()
{
    Editor.GetApplication().GetUI().GetPanels().Unregister(ViewportPanelId);
    Picture.Reset();
    WorldRenderer.Reset();
}

void SViewportPanel::Draw()
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Density = SUI::GetPixelDensity();
    const SUICanvas Canvas("Picture", SUI::GetAvailableSize());
    const FVector2 Size = Canvas.GetSize();
    WantedPictureSize = Size * Density;
    bDrawn = true;
    if (Picture.IsValid())
    {
        Canvas.Image(Picture->GetUITextureId(), FVector2::Zero(), Size);
    }

    // While stopped, the mouse moves the editor's camera: the picture is in pixels, the canvas in UI pixels
    const FVector2 Mouse = Canvas.GetMousePosition() * Density;
    if (!Editor.IsPlaying())
    {
        if (Canvas.IsDragging(EUIMouseButton::Right) || Canvas.IsDragging(EUIMouseButton::Middle))
        {
            const FVector2 Delta = Canvas.GetMouseDelta() * Density;
            Camera.Center += FVector2{-Delta.X, Delta.Y} / Camera.PixelsPerCentimeter;
        }
        if (const float Wheel = Canvas.GetWheel(); Wheel != 0.0f)
        {
            // The point under the mouse stays under the mouse
            const FVector2 Before = Camera.ScreenToWorld(Mouse, WantedPictureSize);
            Camera.PixelsPerCentimeter = FMath::Clamp(Camera.PixelsPerCentimeter * std::pow(1.15f, Wheel), MinZoom, MaxZoom);
            const FVector2 After = Camera.ScreenToWorld(Mouse, WantedPictureSize);
            Camera.Center += Before - After;
        }
    }
    if (Canvas.WasClicked())
    {
        Editor.Select(PickEntity(Editor.GetShownWorld(), LastCamera.ScreenToWorld(Mouse, WantedPictureSize)));
    }

    // Playing shows in an amber frame, and the corner says which world this is
    if (Editor.IsPlaying())
    {
        Canvas.StrokeRect({1.0f, 1.0f}, Size - FVector2{1.0f, 1.0f}, Colors.Warning, SUI::Scaled(2.0f));
    }
    const FString Label = Editor.IsPlaying() ? FString(Editor.IsPaused() ? "Paused \xC2\xB7 play world" : "Playing \xC2\xB7 play world")
                                             : FString::Format("Top \xC2\xB7 edit world \xC2\xB7 {} entities", Editor.GetShownWorld().GetEntityCount());
    const SUIFontScope Small(EUIFont::Small);
    Canvas.Text({SUI::Scaled(8.0f), Size.Y - SUI::GetLineHeight(EUIFont::Small) - SUI::Scaled(6.0f)}, Label, Editor.IsPlaying() ? Colors.Warning : Colors.TextFaint);
}

void SViewportPanel::Render(MRenderer& Renderer)
{
    if (!bDrawn || WantedPictureSize.X < 1.0f || WantedPictureSize.Y < 1.0f)
    {
        return;
    }
    bDrawn = false;

    // The picture follows the panel's size
    const FVector2 PictureSize{FMath::Floor(WantedPictureSize.X), FMath::Floor(WantedPictureSize.Y)};
    if (!Picture.IsValid() || Picture->GetSize().X != PictureSize.X || Picture->GetSize().Y != PictureSize.Y)
    {
        TResult<TUniquePtr<MTexture>> Created = Renderer.CreateRenderTarget(PictureSize);
        if (Created.IsError())
        {
            return;
        }
        Picture = Created.StealValue();
    }

    MApplication& Application = Editor.GetApplication();
    MWorld& World = Editor.GetShownWorld();
    Renderer.SetRenderTarget(Picture.Get());
    if (MGame* const Game = Editor.GetGame())
    {
        // The game as it draws itself: its camera, its backdrop, the sprites and its overlay.
        // While paused, edits in Details show at once
        if (Editor.IsPaused())
        {
            World.RefreshTransforms();
        }
        const float Alpha = Editor.IsPaused() ? 1.0f : Application.GetFixedStepAlpha();
        Renderer.Clear(Renderer.GetClearColor());
        Renderer.SetCamera(FCamera2D());
        WorldRenderer->ApplyCamera(World, Renderer, Alpha);
        Game->OnRenderBackground(Renderer);
        WorldRenderer->DrawSprites(World, Renderer, Alpha);
        Game->OnRender(Renderer);
        DrawMarkers(Renderer, World, true);
    }
    else
    {
        // The edit world from above, with a grid and a marker on every entity
        World.RefreshTransforms();
        Renderer.Clear(SUI::GetStyle().Colors.Base);
        Renderer.SetCamera(Camera);
        DrawGrid(Renderer);
        WorldRenderer->DrawSprites(World, Renderer, 1.0f);
        DrawMarkers(Renderer, World, false);
    }
    LastCamera = Renderer.GetCamera();
    Renderer.SetRenderTarget(nullptr);
}

FVector SViewportPanel::GetViewCenter() const
{
    return FTopDownPlane::FromPlane(Camera.Center);
}

void SViewportPanel::DrawGrid(MRenderer& Renderer) const
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FVector2 Size = Renderer.GetOutputSize();
    const FVector2 TopLeft = Camera.ScreenToWorld(FVector2::Zero(), Size);
    const FVector2 BottomRight = Camera.ScreenToWorld(Size, Size);

    // A meter apart, or ten meters when meters would be closer than 12 pixels
    const float Spacing = Camera.PixelsPerCentimeter * 100.0f >= 12.0f ? 100.0f : 1000.0f;
    for (float X = FMath::Floor(TopLeft.X / Spacing) * Spacing; X <= BottomRight.X; X += Spacing)
    {
        const float ScreenX = Camera.WorldToScreen({X, 0.0f}, Size).X;
        Renderer.FillRect({ScreenX, 0.0f}, {1.0f, Size.Y}, X == 0.0f ? Colors.Line : Colors.LineSoft);
    }
    for (float Y = FMath::Floor(BottomRight.Y / Spacing) * Spacing; Y <= TopLeft.Y; Y += Spacing)
    {
        const float ScreenY = Camera.WorldToScreen({0.0f, Y}, Size).Y;
        Renderer.FillRect({0.0f, ScreenY}, {Size.X, 1.0f}, Y == 0.0f ? Colors.Line : Colors.LineSoft);
    }
}

void SViewportPanel::DrawMarkers(MRenderer& Renderer, MWorld& World, bool bOnlySelected) const
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FEntity Selection = Editor.GetSelection();
    const float PixelsPerCentimeter = Renderer.GetCamera().PixelsPerCentimeter;
    World.Each<FTransformComponent>([&](FEntity Entity, FTransformComponent& Transform)
        {
        const bool bSelected = Entity == Selection;
        if (bOnlySelected && !bSelected)
        {
            return;
        }
        const FVector2 Center = FTopDownPlane::ToPlane(Transform.World.Location);
        const float Radius = (bSelected ? 9.0f : 5.0f) * SUI::GetPixelDensity() / PixelsPerCentimeter;
        Renderer.DrawWorldCircle(Center, Radius, bSelected ? Colors.Accent : Colors.TextFaint);

        // A selected sprite also shows its size
        if (const FSpriteComponent* const Sprite = Entity.Find<FSpriteComponent>(); bSelected && Sprite != nullptr)
        {
            const FVector Scale = Transform.World.Scale;
            Renderer.DrawWorldCircle(Center, FMath::Max(Sprite->Size.X * Scale.X, Sprite->Size.Y * Scale.Y) * 0.5f, Colors.Accent);
        } });
}

FEntity SViewportPanel::PickEntity(MWorld& World, FVector2 PlanePoint) const
{
    // The nearest entity whose sprite, or marker when it has none, holds the point
    const float MarkerRadius = 9.0f * SUI::GetPixelDensity() / LastCamera.PixelsPerCentimeter;
    FEntity Best;
    float BestDistance = 0.0f;
    World.Each<FTransformComponent>([&](FEntity Entity, FTransformComponent& Transform)
        {
        const FVector2 Center = FTopDownPlane::ToPlane(Transform.World.Location);
        float Radius = MarkerRadius;
        if (const FSpriteComponent* const Sprite = Entity.Find<FSpriteComponent>(); Sprite != nullptr && Sprite->bVisible)
        {
            const FVector Scale = Transform.World.Scale;
            Radius = FMath::Max(Radius, FMath::Max(Sprite->Size.X * Scale.X, Sprite->Size.Y * Scale.Y) * 0.5f);
        }
        const float Distance = (PlanePoint - Center).Length();
        if (Distance <= Radius && (!Best.IsValid() || Distance < BestDistance))
        {
            Best = Entity;
            BestDistance = Distance;
        } });
    return Best;
}
