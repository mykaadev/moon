#include "Application/Stats/Widgets/WStatsCornerWidget.h"

#include "Application/Stats/Libraries/LStatsLibrary.h"
#include "UI/Libraries/LUILibrary.h"

void WStatsCornerWidget::Draw(TArrayView<const FString> Lines)
{
    // Measured each frame, so the corner fits its text
    float Width = 0.0f;
    for (const FString& Line : Lines)
    {
        Width = LMathLibrary::Max(Width, LUILibrary::MeasureText(Line, EUIFont::Mono));
    }
    Width += LUILibrary::Scaled(18.0f);

    // The top-right corner of the game. They also count while its panel is hidden
    FVector2 Position;
    FVector2 Size;
    if (!LUILibrary::GetGameArea(Position, Size))
    {
        Position = LUILibrary::GetCentralPosition();
        Size = LUILibrary::GetCentralSize();
    }
    Position += FVector2(Size.X - Width - LUILibrary::Scaled(10.0f), LUILibrary::Scaled(10.0f));
    LUILibrary::BeginOverlay("Stats", Position, FVector2(Width, 0.0f), EUIOverlay::Corner, false);
    for (const FString& Line : Lines)
    {
        LUILibrary::TextMono(Line, Line == LStatsLibrary::PausedLine ? EUITone::Warning : EUITone::Ok);
    }
    LUILibrary::EndOverlay();
}
