#include "Hud/UI/SMoonMinerHud.h"

#include "Application/MApplication.h"
#include "GameUI/GameUITypes.h"
#include "GameUI/Library/FWidgetKeys.h"
#include "GameUI/MWidgetScreen.h"
#include "Input/MInput.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MTexture.h"
#include "Run/Components/MiningComponents.h"
#include "UI/Widgets/SUICanvas.h"

TResult<TUniquePtr<SMoonMinerHud>> SMoonMinerHud::Load(MApplication& Application, const FMoonMinerViewComponent& View,
    TSharedPtr<MTexture> Arrow)
{
    TUniquePtr<SMoonMinerHud> Hud(new SMoonMinerHud());
    TUniquePtr<MWidgetScreen>* const Targets[] = {&Hud->Run, &Hud->Title, &Hud->GameOver};
    const FAssetId Ids[] = {View.HudScreen, View.TitleScreen, View.GameOverScreen};
    for (int32 Index = 0; Index < GetArrayCount(Ids); ++Index)
    {
        TResult<TUniquePtr<MWidgetScreen>> Loaded =
            MWidgetScreen::Load(Application.GetSubsystem<MRenderAssets>(), Application.GetUI(), Ids[Index]);
        ENGINE_RETURN_IF_ERROR(Loaded);
        *Targets[Index] = Loaded.StealValue();
    }
    Hud->Arrow = MoveTemp(Arrow);
    return Hud;
}

SMoonMinerHud::SMoonMinerHud() = default;

SMoonMinerHud::~SMoonMinerHud() = default;

void SMoonMinerHud::Draw(const SUICanvas& Canvas, const FMoonMinerHudState& State, const MInput& Input,
    const TOptional<FCameraView>& CameraView) const
{
    switch (State.Screen)
    {
    case EMoonMinerState::Title:
    {
        FWidgetBindings Bindings;
        FWidgetKeys::AddKeyBindings(Bindings, Input);
        Title->Draw(Canvas, Bindings);
        break;
    }
    case EMoonMinerState::Playing:  DrawRun(Canvas, State, CameraView); break;
    case EMoonMinerState::GameOver: DrawGameOver(Canvas, State); break;
    }
}

MWidgetScreen& SMoonMinerHud::GetMenu(EMoonMinerState Screen) const
{
    return Screen == EMoonMinerState::Title ? *Title : *GameOver;
}

FColor SMoonMinerHud::GetColor(FStringView Name) const
{
    return Run->GetStyleColor(FString::Format("Color.{}", Name));
}

void SMoonMinerHud::DrawRun(const SUICanvas& Canvas, const FMoonMinerHudState& State,
    const TOptional<FCameraView>& CameraView) const
{
    // The HUD's look is in its .widget file; this tells it the numbers and which colors show
    FWidgetBindings Bindings;
    const bool bLowOxygen = State.OxygenFraction < LowOxygenFraction;
    const bool bBlinkOff = bLowOxygen && FMath::Sin(State.ElapsedTime * 10.0f) < 0.0f;
    const int32 Seconds = static_cast<int32>(FMath::Ceil(State.TimeLeft));
    Bindings.Numbers.Add("Oxygen", State.OxygenFraction);
    Bindings.Numbers.Add("Full", 1.0f);
    Bindings.Colors.Add("OxygenLabel", bBlinkOff ? GetColor("Danger") : GetColor("MutedText"));
    Bindings.Colors.Add("OxygenFill", bLowOxygen ? GetColor("Danger") : GetColor("Oxygen"));
    Bindings.Texts.Add("Ore", FString::Format("{}", State.CarriedOre));
    Bindings.Colors.Add("OreColor", State.CarriedOre > 0 ? GetColor("Ore") : GetColor("Text"));
    Bindings.Texts.Add("Score", FString::Format("{}", State.Score));
    Bindings.Texts.Add("Time", FString::Format("{}:{:02}", Seconds / 60, Seconds % 60));
    Bindings.Colors.Add("TimeColor", Seconds <= 30 ? GetColor("Warning") : GetColor("MutedText"));
    Bindings.Flags.Add("Hit", State.HitFlashFraction > 0.0f);
    FColor HitFlash = GetColor("HitFlash");
    HitFlash.A = static_cast<uint8>(static_cast<float>(HitFlash.A) * State.HitFlashFraction);
    Bindings.Colors.Add("HitFlash", HitFlash);
    AddMessage(Bindings, State);
    Run->Draw(Canvas, Bindings);
    DrawBaseArrow(Canvas, State, CameraView);
}

void SMoonMinerHud::AddMessage(FWidgetBindings& Bindings, const FMoonMinerHudState& State) const
{
    FString Message;
    FColor MessageColor = GetColor("Text");
    if (State.bJustBanked)
    {
        Message = FString::Format("+{} ORE BANKED", State.LastBankedOre);
        MessageColor = GetColor("Ok");
    }
    else if (State.bInBase)
    {
        Message = State.bRefilling ? "REFILLING OXYGEN" : "AT BASE";
        MessageColor = GetColor("Oxygen");
    }
    else if (State.bMining)
    {
        Message = "MINING";
        MessageColor = GetColor("Ore");
    }
    else if (!State.MineKeys.IsEmpty())
    {
        Message = FString::Format("HOLD {} TO MINE", State.MineKeys.ToUpper());
    }
    Bindings.Texts.Add("Message", Message);
    Bindings.Colors.Add("MessageColor", MessageColor);
    Bindings.Flags.Add("HasMessage", !Message.IsEmpty());
}

void SMoonMinerHud::DrawBaseArrow(const SUICanvas& Canvas, const FMoonMinerHudState& State,
    const TOptional<FCameraView>& CameraView) const
{
    if (!CameraView.IsSet())
    {
        return;
    }

    // The base's place on the picture, in the canvas's points
    const FVector2 Picture = Canvas.GetSize();
    const FVector2 BaseOnScreen = CameraView->PlaneToScreen(FVector2::Zero(), Picture);
    const float Reach = State.BaseRadius * CameraView->PixelsPerCentimeter;
    const bool bInsideX = BaseOnScreen.X > -Reach && BaseOnScreen.X < Picture.X + Reach;
    const bool bInsideY = BaseOnScreen.Y > -Reach && BaseOnScreen.Y < Picture.Y + Reach;
    if (bInsideX && bInsideY)
    {
        return;
    }

    // Screen Y points down, so the screen angle uses -Y
    const float Scale = Run->GetScale(Picture.Y);
    const FVector2 Half = Picture * 0.5f;
    const FVector2 Direction = (BaseOnScreen - Half).GetSafeNormal();
    const float EdgeX = (Half.X - ArrowInset * Scale) / FMath::Max(FMath::Abs(Direction.X), FMath::SmallNumber);
    const float EdgeY = (Half.Y - ArrowInset * Scale) / FMath::Max(FMath::Abs(Direction.Y), FMath::SmallNumber);
    const FVector2 ArrowCenter = Half + Direction * FMath::Min(EdgeX, EdgeY);
    const float ScreenAngle = FVector2{Direction.X, -Direction.Y}.GetAngle();
    const FVector2 Size = FVector2{ArrowSize, ArrowSize} * Scale;
    Canvas.Image(Arrow->GetUITextureId(), ArrowCenter - Size * 0.5f, ArrowCenter + Size * 0.5f, GetColor("Oxygen"), ScreenAngle);

    const int32 Meters = static_cast<int32>(State.BaseDistance / 100.0f);
    const FString Label = FString::Format("BASE {} m", Meters);
    const FUIFont Font = Run->GetStyleFont("Small");
    const float FontSize = Run->GetStyleFontSize("Small", Picture.Y);
    const FVector2 LabelSize = SUICanvas::MeasureText(Font, FontSize, Label);
    const FVector2 LabelCenter = ArrowCenter - Direction * (ArrowLabelGap * Scale);
    const FVector2 LabelCorner = LabelCenter - LabelSize * 0.5f;
    const FVector2 LabelPlace{FMath::Floor(LabelCorner.X), FMath::Floor(LabelCorner.Y)};
    Canvas.Text(Font, FontSize, LabelPlace, Label, GetColor("Oxygen"));
}

void SMoonMinerHud::DrawGameOver(const SUICanvas& Canvas, const FMoonMinerHudState& State) const
{
    FWidgetBindings Bindings;
    const bool bOutOfOxygen = State.End == ERunEnd::OutOfOxygen;
    Bindings.Texts.Add("Reason", FString(bOutOfOxygen ? FStringView("OUT OF OXYGEN") : FStringView("TIME UP")));
    Bindings.Colors.Add("ReasonColor", bOutOfOxygen ? GetColor("Danger") : GetColor("Warning"));
    Bindings.Texts.Add("Banked", FString::Format("{}", State.BankedOre));
    Bindings.Texts.Add("Score", FString::Format("{}", State.Score));
    Bindings.Texts.Add("Best", FString::Format("{}", State.BestScore));
    GameOver->Draw(Canvas, Bindings);
}
