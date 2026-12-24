#include "Pictures/UI/SPictures.h"

#include "Application/MApplication.h"
#include "Components/Data/Components.h"
#include "Images/Data/FSpriteSheet.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MTexture.h"
#include "Sprites/MSpriteSheets.h"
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

void SPictures::DrawPiece(const SUICanvas& Canvas, const MTexture& Texture, const FSpritePiece& Piece, FVector2 Place, float Scale, bool bMirror, FColor Tint)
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

bool SPictures::DrawSprite(const SUICanvas& Canvas, MApplication& Application, const FSpriteComponent& Sprite, FVector2 Place, float Scale, FColor Tint)
{
    MRenderAssets& Assets = Application.GetSubsystem<MRenderAssets>();
    if (!Sprite.Texture.IsValid())
    {
        return true;
    }
    Assets.RequestTexture(Sprite.Texture);
    const TSharedPtr<MTexture> Texture = Assets.FindTexture(Sprite.Texture);
    if (!Texture.IsValid())
    {
        return false;
    }
    const FSpriteShape Shape = Application.GetSubsystem<MSpriteSheets>().FindShape(Sprite, FVector::One());
    const FVector2 Whole = Texture->GetSize();
    const FVector2 From = Shape.Piece != nullptr ? Shape.Piece->Position : FVector2::Zero();
    const FVector2 To = From + (Shape.Piece != nullptr ? Shape.Piece->Size : Whole);
    const FVector2 Half = FVector2(FMath::Abs(Shape.Size.X), FMath::Abs(Shape.Size.Y)) * (0.5f * Scale);
    const FVector2 Middle = Place + Shape.Middle * Scale;
    const bool bMirror = Shape.Size.X < 0.0f;
    Canvas.SetSharpPixels(Texture->HasSharpPixels());
    Canvas.ImagePart(Texture->GetUITextureId(), Middle - Half, Middle + Half, FVector2((bMirror ? To.X : From.X) / Whole.X, From.Y / Whole.Y),
        FVector2((bMirror ? From.X : To.X) / Whole.X, To.Y / Whole.Y), Tint);
    Canvas.SetSharpPixels(false);
    return true;
}
