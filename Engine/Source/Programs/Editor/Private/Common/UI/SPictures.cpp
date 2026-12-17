#include "Common/UI/SPictures.h"

#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

// The side of a square, in UI pixels
static constexpr float CheckerSide = 12.0f;

void SPictures::DrawChecker(const SUICanvas& Canvas, FVector2 Min, FVector2 Max)
{
    // Only the squares that the canvas shows, so a picture can be zoomed far in
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Side = SUI::Scaled(CheckerSide);
    const FVector2 Low = FVector2(FMath::Max(Min.X, 0.0f), FMath::Max(Min.Y, 0.0f));
    const FVector2 High = FVector2(FMath::Min(Max.X, Canvas.GetSize().X), FMath::Min(Max.Y, Canvas.GetSize().Y));
    for (float Y = Low.Y; Y < High.Y; Y += Side)
    {
        for (float X = Low.X; X < High.X; X += Side)
        {
            const bool bLight = static_cast<int32>((X - Low.X) / Side + 0.5f) % 2 == static_cast<int32>((Y - Low.Y) / Side + 0.5f) % 2;
            Canvas.FillRect(FVector2(X, Y), FVector2(FMath::Min(X + Side, High.X), FMath::Min(Y + Side, High.Y)),
                bLight ? Colors.Chrome : Colors.Base);
        }
    }
}
