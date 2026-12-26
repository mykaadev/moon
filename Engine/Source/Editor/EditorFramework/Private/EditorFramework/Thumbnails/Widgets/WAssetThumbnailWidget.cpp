#include "EditorFramework/Thumbnails/Widgets/WAssetThumbnailWidget.h"

#include "UI/Libraries/LUILibrary.h"
#include "UI/Types/FUIStyle.h"
#include "UI/Widgets/WUICanvasWidget.h"

void WAssetThumbnailWidget::Draw(const WUICanvasWidget& Canvas, const FAssetThumbnailView& Thumbnail, FVector2 Min, FVector2 Max, float Rounding)
{
    // Textures and frames use the plain picture well; the rest use the type's tint
    const FVector2 Room = Max - Min;
    const bool bPicture = Thumbnail.PictureId != 0 && Thumbnail.Parts.IsEmpty();
    Canvas.FillRect(Min, Max, bPicture && !Thumbnail.bPictureOnTint ? LUILibrary::GetStyle().Colors.Picture : Thumbnail.Background, Rounding);
    if (Thumbnail.bSharpPixels)
    {
        Canvas.SetSharpPixels(true);
    }
    if (!Thumbnail.Parts.IsEmpty())
    {
        // A prefab's sprites, in a square in the middle
        const float Side = LMathLibrary::Max(LMathLibrary::Min(Room.X, Room.Y) - LUILibrary::Scaled(4.0f), 1.0f);
        const FVector2 Square = Min + (Room - FVector2(Side, Side)) * 0.5f;
        for (const FAssetPicturePart& Part : Thumbnail.Parts)
        {
            Canvas.ImagePart(Part.PictureId, Square + Part.Min * Side, Square + Part.Max * Side, Part.UvMin, Part.UvMax, Part.Tint);
        }
    }
    else if (bPicture)
    {
        // The picture, as large as fits, keeping its shape
        const float Scale = LMathLibrary::Min(Room.X / LMathLibrary::Max(Thumbnail.PictureSize.X, 1.0f), Room.Y / LMathLibrary::Max(Thumbnail.PictureSize.Y, 1.0f));
        const FVector2 Fitted = Thumbnail.PictureSize * Scale;
        const FVector2 Corner = Min + (Room - Fitted) * 0.5f;
        Canvas.ImagePart(Thumbnail.PictureId, Corner, Corner + Fitted, Thumbnail.PictureUvMin, Thumbnail.PictureUvMax);
    }
    else if (!Thumbnail.Waveform.IsEmpty())
    {
        // A sound's waveform: a bar for each part, as loud as its loudest sample, around the middle
        const float Inset = LMathLibrary::Min(LUILibrary::Scaled(6.0f), Room.X * 0.1f);
        const float Step = (Room.X - Inset * 2.0f) / static_cast<float>(Thumbnail.Waveform.Num());
        const float Middle = Min.Y + Room.Y * 0.5f;
        const float Reach = LMathLibrary::Max(Room.Y * 0.5f - LMathLibrary::Min(LUILibrary::Scaled(4.0f), Room.Y * 0.15f), 1.0f);
        for (int32 Index = 0; Index < Thumbnail.Waveform.Num(); ++Index)
        {
            const float Half = LMathLibrary::Max(Thumbnail.Waveform[Index] * Reach, 0.5f);
            const float X = Min.X + Inset + Step * (static_cast<float>(Index) + 0.5f);
            Canvas.Line(FVector2(X, Middle - Half), FVector2(X, Middle + Half), Thumbnail.Color, LMathLibrary::Max(1.0f, Step * 0.6f));
        }
    }
    else
    {
        Canvas.Icon(Thumbnail.Icon, Min + Room * 0.5f, LMathLibrary::Min(Room.Y * 0.55f, LUILibrary::Scaled(34.0f)), Thumbnail.Color);
    }
    if (Thumbnail.bSharpPixels)
    {
        Canvas.SetSharpPixels(false);
    }
}
