#include "EditorFramework/Pictures/Widgets/WPicturesWidget.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Images/Types/FSpriteSheet.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Sprites/Subsystems/SSpriteSheetsSubsystem.h"

// The side of a square, in UI pixels
static constexpr float CheckerSide = 12.0f;

void WPicturesWidget::DrawChecker(const WUICanvasWidget& Canvas, FVector2 Min, FVector2 Max)
{
    // Only the squares that the canvas shows, so a picture can be zoomed far in
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const float Side = LUILibrary::Scaled(CheckerSide);
    const FVector2 Low = FVector2(LMathLibrary::Max(Min.X, 0.0f), LMathLibrary::Max(Min.Y, 0.0f));
    const FVector2 High = FVector2(LMathLibrary::Min(Max.X, Canvas.GetSize().X), LMathLibrary::Min(Max.Y, Canvas.GetSize().Y));
    for (float Y = Low.Y; Y < High.Y; Y += Side)
    {
        for (float X = Low.X; X < High.X; X += Side)
        {
            const bool bLight = static_cast<int32>((X - Low.X) / Side + 0.5f) % 2 == static_cast<int32>((Y - Low.Y) / Side + 0.5f) % 2;
            Canvas.FillRect(FVector2(X, Y), FVector2(LMathLibrary::Min(X + Side, High.X), LMathLibrary::Min(Y + Side, High.Y)),
                bLight ? Colors.Chrome : Colors.Base);
        }
    }
}

void WPicturesWidget::DrawPiece(const WUICanvasWidget& Canvas, const ATextureAsset& Texture, const FSpritePiece& Piece, FVector2 Place, float Scale, bool bMirror, FColor Tint)
{
    const FVector2 Whole = Texture.GetSize();
    const FVector2 End = Piece.Position + Piece.Size;
    const float Pivot = bMirror ? 1.0f - Piece.Pivot.X : Piece.Pivot.X;
    const FVector2 Corner = Place - FVector2(Pivot * Piece.Size.X, Piece.Pivot.Y * Piece.Size.Y) * Scale;
    const float Left = Piece.Position.X / Whole.X;
    const float Right = End.X / Whole.X;
    Canvas.SetSharpPixels(Texture.HasSharpPixels());
    Canvas.ImagePart(Texture.GetUITextureId(), Corner, Corner + Piece.Size * Scale, FVector2(bMirror ? Right : Left, Piece.Position.Y / Whole.Y),
        FVector2(bMirror ? Left : Right, End.Y / Whole.Y), Tint);
    Canvas.SetSharpPixels(false);
}

bool WPicturesWidget::DrawSprite(const WUICanvasWidget& Canvas, MApplication& Application, const CSpriteComponent& Sprite, FVector2 Place, float Scale, FColor Tint)
{
    SRenderAssetsSubsystem& Assets = Application.GetSubsystem<SRenderAssetsSubsystem>();
    if (!Sprite.Texture.IsValid())
    {
        return true;
    }
    Assets.RequestTexture(Sprite.Texture);
    const TSharedPtr<ATextureAsset> Texture = Assets.FindTexture(Sprite.Texture);
    if (!Texture.IsValid())
    {
        return false;
    }
    const FSpriteShape Shape = Application.GetSubsystem<SSpriteSheetsSubsystem>().FindShape(Sprite, FVector::One());
    const FVector2 Whole = Texture->GetSize();
    const FVector2 From = Shape.Piece != nullptr ? Shape.Piece->Position : FVector2::Zero();
    const FVector2 To = From + (Shape.Piece != nullptr ? Shape.Piece->Size : Whole);
    const FVector2 Half = FVector2(LMathLibrary::Abs(Shape.Size.X), LMathLibrary::Abs(Shape.Size.Y)) * (0.5f * Scale);
    const FVector2 Middle = Place + Shape.Middle * Scale;
    const bool bMirror = Shape.Size.X < 0.0f;
    Canvas.SetSharpPixels(Texture->HasSharpPixels());
    Canvas.ImagePart(Texture->GetUITextureId(), Middle - Half, Middle + Half, FVector2((bMirror ? To.X : From.X) / Whole.X, From.Y / Whole.Y),
        FVector2((bMirror ? From.X : To.X) / Whole.X, To.Y / Whole.Y), Tint);
    Canvas.SetSharpPixels(false);
    return true;
}
