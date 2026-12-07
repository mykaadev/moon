#include "Game/MMoonMinerGame.h"

#include "GameUI/GameUITypes.h"
#include "GameUI/Library/FWidgetKeys.h"
#include "GameUI/MWidgetScreen.h"
#include "Input/MInput.h"
#include "Records/MMoonMinerRecords.h"
#include "Rendering/FCameraView.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MTexture.h"
#include "Run/MMiningRun.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUIPainter.h"

void MMoonMinerGame::OnRenderBackground(MRenderer& Renderer)
{
    if (Content.IsSet())
    {
        ENGINE_TRACE_SCOPE("MoonMiner.DrawStars");
        DrawStars(Renderer, Renderer.GetOutputSize());
    }
}

void MMoonMinerGame::OnRender(MRenderer& Renderer)
{
    // The engine drew the world's sprites with the camera; the rings go on top
    if (Content.IsSet())
    {
        ENGINE_TRACE_SCOPE("MoonMiner.DrawWorld");
        DrawRings(Renderer);
    }
}

void MMoonMinerGame::OnDrawUI(SUIPainter& Painter, const TOptional<FCameraView>& CameraView)
{
    if (!Content.IsSet())
    {
        return;
    }
    ENGINE_TRACE_SCOPE("MoonMiner.DrawScreen");
    switch (State)
    {
    case EMoonMinerState::Title:    DrawTitle(Painter); break;
    case EMoonMinerState::Playing:  DrawHud(Painter, CameraView); break;
    case EMoonMinerState::GameOver: DrawGameOver(Painter); break;
    }
}

FVector2 MMoonMinerGame::Blend(FVector2 Previous, FVector2 Current) const
{
    return Previous + (Current - Previous) * FixedStepAlpha;
}

void MMoonMinerGame::DrawStars(MRenderer& Renderer, FVector2 Viewport) const
{
    const FVector2 Center = Renderer.GetCamera().GetPlaneCenter() * StarParallax;
    const float Scale = Renderer.GetCamera().PixelsPerCentimeter;
    for (int32 Index = 0; Index < StarCount; ++Index)
    {
        // Each star's place and brightness come from its index, so the sky never changes
        MRandomStream Star(static_cast<uint64>(Index) + 7777);
        const FVector2 Position{Star.FloatInRange(-StarFieldHalfSize, StarFieldHalfSize), Star.FloatInRange(-StarFieldHalfSize, StarFieldHalfSize)};
        const FVector2 Screen{
            (Position.X - Center.X) * Scale + Viewport.X * 0.5f,
            (Center.Y - Position.Y) * Scale + Viewport.Y * 0.5f,
        };
        if (Screen.X < 0.0f || Screen.Y < 0.0f || Screen.X > Viewport.X || Screen.Y > Viewport.Y)
        {
            continue;
        }
        const uint8 Brightness = static_cast<uint8>(Star.IntInRange(90, 220));
        const float Size = Star.Chance(0.15f) ? 3.0f : 2.0f;
        Renderer.FillRect(Screen, {Size, Size}, FColor{Brightness, Brightness, static_cast<uint8>(FMath::Min(255, Brightness + 20)), 255});
    }
}

void MMoonMinerGame::DrawRings(MRenderer& Renderer) const
{
    Renderer.DrawWorldCircle(FVector2::Zero(), Run->GetSettings().BaseRadius, GetColor("BaseRing"));
    if (const TOptional<FOreRock> Target = Run->GetMiningTarget(); Target.IsSet())
    {
        const float Pulse = 0.5f + 0.5f * FMath::Sin(ElapsedTime * 12.0f);
        Renderer.DrawWorldCircle(Blend(Target->PreviousPosition, Target->Position), Target->Radius + 12.0f + Pulse * 6.0f, GetColor("Ore"));
    }
}

void MMoonMinerGame::DrawHud(SUIPainter& Painter, const TOptional<FCameraView>& CameraView) const
{
    // The HUD's look is in its .widget file; the game tells it the numbers and which colors show
    FWidgetBindings Bindings;
    const float OxygenFraction = Run->GetOxygen() / Run->GetSettings().MaxOxygen;
    const bool bLowOxygen = OxygenFraction < 0.25f;
    const bool bBlinkOff = bLowOxygen && FMath::Sin(ElapsedTime * 10.0f) < 0.0f;
    const int32 Seconds = static_cast<int32>(FMath::Floor(Run->GetTimeLeft() + 0.999f));
    Bindings.Numbers.Add("Oxygen", OxygenFraction);
    Bindings.Numbers.Add("Full", 1.0f);
    Bindings.Colors.Add("OxygenLabel", bBlinkOff ? GetColor("Danger") : GetColor("MutedText"));
    Bindings.Colors.Add("OxygenFill", bLowOxygen ? GetColor("Danger") : GetColor("Oxygen"));
    Bindings.Texts.Add("Ore", FString::Format("{}", Run->GetCarriedOre()));
    Bindings.Colors.Add("OreColor", Run->GetCarriedOre() > 0 ? GetColor("Ore") : GetColor("Text"));
    Bindings.Texts.Add("Score", FString::Format("{}", Run->GetScore()));
    Bindings.Texts.Add("Time", FString::Format("{}:{:02}", Seconds / 60, Seconds % 60));
    Bindings.Colors.Add("TimeColor", Seconds <= 30 ? GetColor("Warning") : GetColor("MutedText"));
    Bindings.Flags.Add("Hit", Run->GetHitFlashTime() > 0.0f);
    FColor HitFlash = GetColor("HitFlash");
    HitFlash.A = static_cast<uint8>(static_cast<float>(HitFlash.A) * Run->GetHitFlashTime() / Run->GetSettings().HitFlashLength);
    Bindings.Colors.Add("HitFlash", HitFlash);
    AddHudMessage(Bindings);
    Screens.Hud->Draw(Painter, Bindings);
    DrawBaseArrow(Painter, CameraView);
}

void MMoonMinerGame::AddHudMessage(FWidgetBindings& Bindings) const
{
    FString Message;
    FColor MessageColor = GetColor("Text");
    if (Run->GetBankFlashTime() > 0.0f)
    {
        Message = FString::Format("+{} ORE BANKED", Run->GetLastBankedOre());
        MessageColor = GetColor("Ok");
    }
    else if (Run->IsShipInBase())
    {
        Message = Run->GetOxygen() < Run->GetSettings().MaxOxygen ? "REFILLING OXYGEN" : "AT BASE";
        MessageColor = GetColor("Oxygen");
    }
    else if (Run->GetMiningTarget().IsSet())
    {
        Message = "MINING";
        MessageColor = GetColor("Ore");
    }
    else if (Run->GetRockInRange().IsSet())
    {
        Message = FString::Format("HOLD {} TO MINE", PlayerInput->GetActionKeys(PlayerInput->FindAction("Mine")).ToUpper());
    }
    Bindings.Texts.Add("Message", Message);
    Bindings.Colors.Add("MessageColor", MessageColor);
    Bindings.Flags.Add("HasMessage", !Message.IsEmpty());
}

void MMoonMinerGame::DrawBaseArrow(SUIPainter& Painter, const TOptional<FCameraView>& CameraView) const
{
    if (!CameraView.IsSet())
    {
        return;
    }

    // The base's place on the picture, in the painter's points
    const FVector2 Picture = Painter.GetSize();
    const FVector2 BaseOnScreen = CameraView->PlaneToScreen(FVector2::Zero(), Picture);
    const float Reach = Run->GetSettings().BaseRadius * CameraView->PixelsPerCentimeter;
    if (BaseOnScreen.X > -Reach && BaseOnScreen.Y > -Reach && BaseOnScreen.X < Picture.X + Reach && BaseOnScreen.Y < Picture.Y + Reach)
    {
        return;
    }

    // Screen Y points down, so the screen angle uses -Y
    const float Scale = Screens.Hud->GetScale(Picture.Y);
    const FVector2 Half = Picture * 0.5f;
    const FVector2 Direction = (BaseOnScreen - Half).GetSafeNormal();
    const float EdgeX = (Half.X - ArrowInset * Scale) / FMath::Max(FMath::Abs(Direction.X), FMath::SmallNumber);
    const float EdgeY = (Half.Y - ArrowInset * Scale) / FMath::Max(FMath::Abs(Direction.Y), FMath::SmallNumber);
    const FVector2 ArrowCenter = Half + Direction * FMath::Min(EdgeX, EdgeY);
    const float ScreenAngle = FMath::Atan2(-Direction.Y, Direction.X);
    Painter.Image(Content->Arrow->GetUITextureId(), ArrowCenter, FVector2{ArrowSize, ArrowSize} * Scale, ScreenAngle, GetColor("Oxygen"));

    const int32 Meters = static_cast<int32>(Run->GetShip().Position.Length() / 100.0f);
    const FString Label = FString::Format("BASE {} m", Meters);
    const FUIFont Font = Screens.Hud->GetStyleFont("Small");
    const float FontSize = Screens.Hud->GetStyleFontSize("Small", Picture.Y);
    const FVector2 LabelSize = SUIPainter::MeasureText(Font, FontSize, Label);
    const FVector2 LabelCenter = ArrowCenter - Direction * (ArrowLabelGap * Scale);
    Painter.Text(Font, FontSize, {FMath::Floor(LabelCenter.X - LabelSize.X * 0.5f), FMath::Floor(LabelCenter.Y - LabelSize.Y * 0.5f)}, Label, GetColor("Oxygen"));
}

void MMoonMinerGame::DrawTitle(SUIPainter& Painter) const
{
    FWidgetBindings Bindings;
    FWidgetKeys::Add(Bindings, *PlayerInput);
    Screens.Title->Draw(Painter, Bindings);
}

void MMoonMinerGame::DrawGameOver(SUIPainter& Painter) const
{
    FWidgetBindings Bindings;
    const bool bOutOfOxygen = Run->GetEnd() == ERunEnd::OutOfOxygen;
    Bindings.Texts.Add("Reason", FString(bOutOfOxygen ? FStringView("OUT OF OXYGEN") : FStringView("TIME UP")));
    Bindings.Colors.Add("ReasonColor", bOutOfOxygen ? GetColor("Danger") : GetColor("Warning"));
    Bindings.Texts.Add("Banked", FString::Format("{}", Run->GetBankedOre()));
    Bindings.Texts.Add("Score", FString::Format("{}", Run->GetScore()));
    Bindings.Texts.Add("Best", FString::Format("{}", Records->GetBestScore()));
    Screens.GameOver->Draw(Painter, Bindings);
}

FColor MMoonMinerGame::GetColor(FStringView Name) const
{
    return Screens.Hud->GetStyleColor(FString::Format("Color.{}", Name));
}

#if !ENGINE_BUILD_SHIPPING
void MMoonMinerGame::DrawDebugPanel()
{
    if (!SUI::BeginProperties("Run"))
    {
        return;
    }
    const FShip Ship = Run->GetShip();
    SUI::Property("Next seed");
    SUI::TextMono(FString::Format("{}", NextSeed));
    SUI::Property("Ship");
    SUI::TextMono(FString::Format("{:.0f}, {:.0f} cm", Ship.Position.X, Ship.Position.Y));
    SUI::Property("Speed");
    SUI::Text(FString::Format("{:.0f} cm/s", Ship.Velocity.Length()));
    SUI::Property("Oxygen");
    SUI::Text(FString::Format("{:.1f}", Run->GetOxygen()), Run->GetOxygen() < 25.0f ? EUITone::Warning : EUITone::Normal);
    SUI::Property("Rocks left");
    SUI::Text(FString::Format("{}", Run->GetRocks().Num()));
    SUI::Property("Ore carried / banked");
    SUI::Text(FString::Format("{} / {}", Run->GetCarriedOre(), Run->GetBankedOre()));
    SUI::EndProperties();
}
#endif
