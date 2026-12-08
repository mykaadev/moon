#include "Hud/UI/SOutpostHud.h"

#include "GameUI/Library/FWidgetKeys.h"
#include "GameUI/MWidgetScreen.h"
#include "Input/MInput.h"
#include "UI/Widgets/SUICanvas.h"

TResult<TUniquePtr<SOutpostHud>> SOutpostHud::Load(MRenderAssets& Assets, MUIContext& UI, FAssetId Hud)
{
    TResult<TUniquePtr<MWidgetScreen>> Screen = MWidgetScreen::Load(Assets, UI, Hud);
    if (Screen.IsError())
    {
        return Screen.GetError();
    }
    return TUniquePtr<SOutpostHud>(new SOutpostHud(Screen.StealValue()));
}

SOutpostHud::SOutpostHud(TUniquePtr<MWidgetScreen> InScreen)
    : Screen(MoveTemp(InScreen))
{
}

SOutpostHud::~SOutpostHud() = default;

void SOutpostHud::Draw(SUICanvas& Canvas, const FOutpostHudState& State, const MInput& Input)
{
    // The widget file lays out the numbers; the game tells it the values and which parts show
    FWidgetBindings Bindings;
    FWidgetKeys::Add(Bindings, Input, true);
    const int32 Seconds = static_cast<int32>(FMath::Floor(State.ElapsedTime));
    const FString Time = FString::Format("{}:{:02}", Seconds / 60, Seconds % 60);
    Bindings.Texts.Add("Speed", FString::Format("{:.0f}", FMath::Abs(State.SpeedKilometersPerHour)));
    Bindings.Texts.Add("Base", FString::Format("{:.0f}", State.BaseDistanceMeters));
    Bindings.Texts.Add("Delivered", FString::Format("{}", State.Delivered));
    Bindings.Texts.Add("CargoCount", FString::Format("{}", State.CargoCount));
    Bindings.Texts.Add("Time", Time);
    Bindings.Colors.Add("CargoColor", State.bComplete ? GetColor("Ok") : GetColor("Cargo"));
    Bindings.Colors.Add("BaseColor", GetColor("Base"));
    Bindings.Flags.Add("PhotoMode", State.bPhotoMode);
    Bindings.Flags.Add("Driving", !State.bPhotoMode);
    Bindings.Flags.Add("ShowHints", State.bShowHints && !State.bPhotoMode);
    Bindings.Flags.Add("Autopilot", State.bAutopilot && !State.bPhotoMode);

    AddMessage(Bindings, State, Time);

    // The bay's place, while it is in front of the camera
    Bindings.Flags.Add("HasCargo", !State.bComplete);
    if (State.BayOnScreen.IsSet())
    {
        Bindings.Points.Add("Bay", State.BayOnScreen.GetValue());
        Bindings.Texts.Add("BayDistance", FString::Format("{:.0f}", State.BayDistanceMeters));
    }
    Screen->Draw(Canvas, Bindings);

    if (!State.bPhotoMode)
    {
        DrawCompass(Canvas, State);
    }
}

void SOutpostHud::AddMessage(FWidgetBindings& Bindings, const FOutpostHudState& State, FStringView Time) const
{
    FString Message;
    FColor MessageColor = GetColor("Text");
    if (State.bComplete)
    {
        Message = FString::Format("ALL CARGO DELIVERED IN {}", Time);
        MessageColor = GetColor("Ok");
    }
    else if (State.bJustDelivered)
    {
        Message = FString::Format("CRATE DELIVERED  {} / {}", State.Delivered, State.CargoCount);
        MessageColor = GetColor("Ok");
    }
    else if (State.bShowHints && State.CargoCount > 0)
    {
        Message = "PUSH THE CRATES INTO THE HANGAR BAY";
        MessageColor = GetColor("Cargo");
    }
    Bindings.Texts.Add("Message", Message);
    Bindings.Colors.Add("MessageColor", MessageColor);
    Bindings.Flags.Add("HasMessage", !Message.IsEmpty() && !State.bPhotoMode);
}

void SOutpostHud::DrawCompass(SUICanvas& Canvas, const FOutpostHudState& State) const
{
    // A strip across the top: north is +X, east +Y, and the strip turns with the view
    const float Scale = GetScale(Canvas);
    const FVector2 Picture = Canvas.GetSize();
    const FVector2 Size{CompassWidth * Scale, CompassHeight * Scale};
    const FVector2 Corner{FMath::Floor((Picture.X - Size.X) * 0.5f), FMath::Floor(CompassTop * Scale)};
    Canvas.FillRect(Corner, Corner + Size, GetColor("CompassBack"));
    static constexpr FStringView Letters[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    for (int32 Degrees = 0; Degrees < 360; Degrees += 15)
    {
        const float Offset = FRotator::NormalizeAxis(static_cast<float>(Degrees) - State.Heading);
        if (FMath::Abs(Offset) > CompassSpan * 0.5f)
        {
            continue;
        }
        const float X = Corner.X + Size.X * (0.5f + Offset / CompassSpan);
        const bool bLetter = Degrees % 45 == 0;
        const float TickHeight = (bLetter ? 0.35f : 0.2f) * Size.Y;
        const FVector2 TickCorner{FMath::Floor(X), Corner.Y + Size.Y - TickHeight};
        const FVector2 TickSize{FMath::Max(1.0f, Scale * 1.5f), TickHeight};
        Canvas.FillRect(TickCorner, TickCorner + TickSize, GetColor(bLetter ? "Text" : "MutedText"));
        if (bLetter)
        {
            const bool bCardinal = Degrees % 90 == 0;
            const FVector2 LetterCenter{X, Corner.Y + Size.Y * 0.38f};
            const FColor LetterColor = GetColor(bCardinal ? "Text" : "MutedText");
            DrawCenteredText(Canvas, "Small", LetterCenter, Letters[Degrees / 45], LetterColor);
        }
    }
    DrawCompassMark(Canvas, State.Heading, State.BaseBearing, 0, false, "BASE", GetColor("Base"));
    if (State.BayBearing.IsSet())
    {
        // Seen from far away the bay is nearly where the base is, so its label goes a line lower
        const bool bNearBase = FMath::Abs(FRotator::NormalizeAxis(State.BayBearing.GetValue() - State.BaseBearing)) < LabelGap;
        DrawCompassMark(Canvas, State.Heading, State.BayBearing.GetValue(), 1, bNearBase, "BAY", GetColor("Cargo"));
    }

    // The heading needle
    const FVector2 NeedleCorner{FMath::Floor(Corner.X + Size.X * 0.5f - Scale), Corner.Y - 4.0f * Scale};
    Canvas.FillRect(NeedleCorner, NeedleCorner + FVector2{2.0f * Scale, Size.Y + 8.0f * Scale}, GetColor("Needle"));
}

void SOutpostHud::DrawCompassMark(SUICanvas& Canvas, float Heading, float Bearing, int32 Slot, bool bLowerLabel,
    FStringView Label, FColor Color) const
{
    // A mark beyond the strip's edge stays at the edge, dimmed and without its label, so it still
    // says which way to turn; marks there step inward by Slot so they do not cover each other
    const float Scale = GetScale(Canvas);
    const FVector2 Picture = Canvas.GetSize();
    const float Width = CompassWidth * Scale;
    const float Mark = MarkSize * Scale;
    const float Offset = FRotator::NormalizeAxis(Bearing - Heading);
    const bool bInside = FMath::Abs(Offset) <= CompassSpan * 0.5f;
    const float Clamped = FMath::Clamp(Offset, -CompassSpan * 0.5f, CompassSpan * 0.5f);
    const float Inward = bInside ? 0.0f : (Offset > 0.0f ? -1.0f : 1.0f) * Mark * 1.6f * static_cast<float>(Slot);
    const float X = (Picture.X - Width) * 0.5f + Width * (0.5f + Clamped / CompassSpan) + Inward;
    const float Top = (CompassTop + CompassHeight + 4.0f) * Scale;
    const FVector2 MarkCorner{FMath::Floor(X - Mark * 0.5f), Top};
    Canvas.FillRect(MarkCorner, MarkCorner + FVector2{Mark, Mark}, bInside ? Color : Color.WithAlpha(110));
    if (bInside)
    {
        DrawCenteredText(Canvas, "Tiny", {X, Top + Mark + (bLowerLabel ? 22.0f : 9.0f) * Scale}, Label, Color);
    }
}

void SOutpostHud::DrawCenteredText(SUICanvas& Canvas, FStringView Style, FVector2 Center, FStringView Text,
    FColor Color) const
{
    const FUIFont Font = Screen->GetStyleFont(Style);
    const float FontSize = Screen->GetStyleFontSize(Style, Canvas.GetSize().Y);
    const FVector2 TextSize = SUICanvas::MeasureText(Font, FontSize, Text);
    const FVector2 TextCorner{FMath::Floor(Center.X - TextSize.X * 0.5f), FMath::Floor(Center.Y - TextSize.Y * 0.5f)};
    Canvas.Text(Font, FontSize, TextCorner, Text, Color);
}

FColor SOutpostHud::GetColor(FStringView Name) const
{
    return Screen->GetStyleColor(FString::Format("Color.{}", Name));
}

float SOutpostHud::GetScale(const SUICanvas& Canvas) const
{
    return Screen->GetScale(Canvas.GetSize().Y);
}
