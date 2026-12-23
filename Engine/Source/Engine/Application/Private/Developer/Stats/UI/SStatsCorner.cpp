#include "Developer/Stats/UI/SStatsCorner.h"

#include "Developer/Stats/Library/FStats.h"
#include "UI/Widgets/SUI.h"

void SStatsCorner::Draw(TArrayView<const FString> Lines)
{
    // Measured each frame, so the corner fits its text
    float Width = 0.0f;
    for (const FString& Line : Lines)
    {
        Width = FMath::Max(Width, SUI::MeasureText(Line, EUIFont::Mono));
    }
    Width += SUI::Scaled(18.0f);

    // The top-right corner of the game, between the docked panels
    const float Top = SUI::GetCentralPosition().Y;
    const FVector2 Position = FVector2(SUI::GetCentralPosition().X + SUI::GetCentralSize().X - Width - SUI::Scaled(10.0f), Top + SUI::Scaled(10.0f));
    SUI::BeginOverlay("Stats", Position, FVector2(Width, 0.0f), EUIOverlay::Corner, false);
    for (const FString& Line : Lines)
    {
        SUI::TextMono(Line, Line == FStats::PausedLine ? EUITone::Warning : EUITone::Ok);
    }
    SUI::EndOverlay();
}
