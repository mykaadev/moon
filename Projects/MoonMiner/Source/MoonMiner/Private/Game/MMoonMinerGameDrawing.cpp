#include "Game/MMoonMinerGame.h"

#include "Hud/Data/FMoonMinerHudState.h"
#include "Hud/UI/SMoonMinerHud.h"
#include "Input/MInput.h"
#include "Records/MMoonMinerRecords.h"
#include "Rendering/FCameraView.h"
#include "Rendering/MRenderer.h"
#include "Run/MMiningRun.h"
#include "UI/Widgets/SUI.h"

void MMoonMinerGame::OnRenderBackground(MRenderer& Renderer)
{
    if (Run != nullptr)
    {
        ENGINE_TRACE_SCOPE("MoonMiner.DrawStars");
        DrawStars(Renderer, Renderer.GetOutputSize());
    }
}

void MMoonMinerGame::OnRender(MRenderer& Renderer)
{
    // The engine drew the world's sprites with the camera; the rings go on top
    if (Run != nullptr)
    {
        ENGINE_TRACE_SCOPE("MoonMiner.DrawWorld");
        DrawRings(Renderer);
    }
}

void MMoonMinerGame::OnDrawUI(const SUICanvas& Canvas, const TOptional<FCameraView>& CameraView)
{
    if (Run == nullptr)
    {
        return;
    }
    ENGINE_TRACE_SCOPE("MoonMiner.DrawScreen");
    Hud->Draw(Canvas, MakeHudState(), *PlayerInput, CameraView);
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
        const float X = Star.FloatInRange(-StarFieldHalfSize, StarFieldHalfSize);
        const float Y = Star.FloatInRange(-StarFieldHalfSize, StarFieldHalfSize);
        const FVector2 Position{X, Y};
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
        const uint8 Blue = static_cast<uint8>(FMath::Min(255, Brightness + 20));
        Renderer.FillRect(Screen, {Size, Size}, FColor{Brightness, Brightness, Blue, 255});
    }
}

void MMoonMinerGame::DrawRings(MRenderer& Renderer) const
{
    Renderer.DrawWorldCircle(FVector2::Zero(), Run->GetSettings().BaseRadius, Hud->GetColor("BaseRing"));
    if (const TOptional<FOreRock> Target = Run->GetMiningTarget(); Target.IsSet())
    {
        const float Pulse = 0.5f + 0.5f * FMath::Sin(ElapsedTime * 12.0f);
        const float Radius = Target->Radius + 12.0f + Pulse * 6.0f;
        Renderer.DrawWorldCircle(Blend(Target->PreviousPosition, Target->Position), Radius, Hud->GetColor("Ore"));
    }
}

FMoonMinerHudState MMoonMinerGame::MakeHudState() const
{
    const FMiningRunSettings& Settings = Run->GetSettings();
    FMoonMinerHudState HudState;
    HudState.Screen = State;
    HudState.OxygenFraction = Run->GetOxygen() / Settings.MaxOxygen;
    HudState.TimeLeft = Run->GetTimeLeft();
    HudState.HitFlashFraction = Run->GetHitFlashTime() / Settings.HitFlashLength;
    HudState.ElapsedTime = ElapsedTime;
    HudState.CarriedOre = Run->GetCarriedOre();
    HudState.BankedOre = Run->GetBankedOre();
    HudState.LastBankedOre = Run->GetLastBankedOre();
    HudState.Score = Run->GetScore();
    HudState.BestScore = Records->GetBestScore();
    HudState.End = Run->GetEnd();
    HudState.bJustBanked = Run->GetBankFlashTime() > 0.0f;
    HudState.bInBase = Run->IsShipInBase();
    HudState.bRefilling = Run->GetOxygen() < Settings.MaxOxygen;
    HudState.bMining = Run->GetMiningTarget().IsSet();
    if (Run->GetRockInRange().IsSet())
    {
        HudState.MineKeys = PlayerInput->GetActionKeys(MineAction);
    }
    HudState.BaseRadius = Settings.BaseRadius;
    HudState.BaseDistance = Run->GetShip().Position.Length();
    return HudState;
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
    const bool bLowOxygen = Run->GetOxygen() < Run->GetSettings().MaxOxygen * SMoonMinerHud::LowOxygenFraction;
    SUI::Text(FString::Format("{:.1f}", Run->GetOxygen()), bLowOxygen ? EUITone::Warning : EUITone::Normal);
    SUI::Property("Rocks left");
    SUI::Text(FString::Format("{}", Run->GetRocks().Num()));
    SUI::Property("Ore carried / banked");
    SUI::Text(FString::Format("{} / {}", Run->GetCarriedOre(), Run->GetBankedOre()));
    SUI::EndProperties();
}
#endif
