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

    // The top-right corner of the game. They also count while its panel is hidden
    FVector2 Position;
    FVector2 Size;
    if (!SUI::GetGameArea(Position, Size))
    {
        Position = SUI::GetCentralPosition();
        Size = SUI::GetCentralSize();
    }
    Position += FVector2(Size.X - Width - SUI::Scaled(10.0f), SUI::Scaled(10.0f));
    SUI::BeginOverlay("Stats", Position, FVector2(Width, 0.0f), EUIOverlay::Corner, false);
    for (const FString& Line : Lines)
    {
        SUI::TextMono(Line, Line == FStats::PausedLine ? EUITone::Warning : EUITone::Ok);
    }
    SUI::EndOverlay();
}
