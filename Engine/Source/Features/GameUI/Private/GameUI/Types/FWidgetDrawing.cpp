#include "GameUI/Types/FWidgetDrawing.h"

#include "GameUI/Libraries/LWidgetLayoutLibrary.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "UI/Widgets/WUICanvasWidget.h"

void FWidgetDrawing::DrawText(FStringView Text, EWidgetAlign Align, FColor Color) const
{
    if (!Font.IsValid() || Text.IsEmpty())
    {
        return;
    }
    const float FontSize = Style.FontSize * Scale;
    const FVector2 Size = WUICanvasWidget::MeasureText(Font, FontSize, Text);
    const float Left = Rect.Position.X + LWidgetLayoutLibrary::GetAlignOffset(Align, Rect.Size.X - Size.X);
    const float Top = Rect.Position.Y + (Rect.Size.Y - Size.Y) * 0.5f;
    Canvas.Text(Font, FontSize, FVector2(LMathLibrary::Floor(Left), LMathLibrary::Floor(Top)), Text, Color);
}

void FWidgetDrawing::DrawImage(FAssetId Image, FColor Color) const
{
    const TSharedPtr<ATextureAsset> Texture = Image.IsValid() ? Assets.FindTexture(Image) : nullptr;
    if (Texture == nullptr)
    {
        if (Image.IsValid())
        {
            Assets.RequestTexture(Image);
        }
        return;
    }
    Canvas.SetSharpPixels(Texture->HasSharpPixels());
    Canvas.Image(Texture->GetUITextureId(), Rect.Position, Rect.Position + Rect.Size, Color);
    Canvas.SetSharpPixels(false);
}
