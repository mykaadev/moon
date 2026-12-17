#include "Thumbnails/UI/SAssetThumbnail.h"

#include "UI/Data/FUIStyle.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

void SAssetThumbnail::Draw(const SUICanvas& Canvas, const FAssetThumbnailView& Thumbnail, FVector2 Min, FVector2 Max, float Rounding)
{
    // A texture or a frame sits on the plain picture well; the rest, and a picture drawn on the tint, on the type's tint
    const FVector2 Room = Max - Min;
    const bool bPicture = Thumbnail.PictureId != 0 && Thumbnail.Parts.IsEmpty();
    Canvas.FillRect(Min, Max, bPicture && !Thumbnail.bPictureOnTint ? SUI::GetStyle().Colors.Picture : Thumbnail.Background, Rounding);
    if (Thumbnail.bSharpPixels)
    {
        Canvas.SetSharpPixels(true);
    }
    if (!Thumbnail.Parts.IsEmpty())
    {
        // A prefab's sprites, in a square in the middle
        const float Side = FMath::Max(FMath::Min(Room.X, Room.Y) - SUI::Scaled(4.0f), 1.0f);
        const FVector2 Square = Min + (Room - FVector2(Side, Side)) * 0.5f;
        for (const FAssetPicturePart& Part : Thumbnail.Parts)
        {
            Canvas.ImagePart(Part.PictureId, Square + Part.Min * Side, Square + Part.Max * Side, Part.UvMin, Part.UvMax, Part.Tint);
        }
    }
    else if (bPicture)
    {
        // The picture, as large as fits, keeping its shape
        const float Scale = FMath::Min(Room.X / FMath::Max(Thumbnail.PictureSize.X, 1.0f), Room.Y / FMath::Max(Thumbnail.PictureSize.Y, 1.0f));
        const FVector2 Fitted = Thumbnail.PictureSize * Scale;
        const FVector2 Corner = Min + (Room - Fitted) * 0.5f;
        Canvas.ImagePart(Thumbnail.PictureId, Corner, Corner + Fitted, Thumbnail.PictureUvMin, Thumbnail.PictureUvMax);
    }
    else if (!Thumbnail.Waveform.IsEmpty())
    {
        // A sound's waveform: a bar for each part, as loud as its loudest sample, around the middle
        const float Inset = FMath::Min(SUI::Scaled(6.0f), Room.X * 0.1f);
        const float Step = (Room.X - Inset * 2.0f) / static_cast<float>(Thumbnail.Waveform.Num());
        const float Middle = Min.Y + Room.Y * 0.5f;
        const float Reach = FMath::Max(Room.Y * 0.5f - FMath::Min(SUI::Scaled(4.0f), Room.Y * 0.15f), 1.0f);
        for (int32 Index = 0; Index < Thumbnail.Waveform.Num(); ++Index)
        {
            const float Half = FMath::Max(Thumbnail.Waveform[Index] * Reach, 0.5f);
            const float X = Min.X + Inset + Step * (static_cast<float>(Index) + 0.5f);
            Canvas.Line(FVector2(X, Middle - Half), FVector2(X, Middle + Half), Thumbnail.Color, FMath::Max(1.0f, Step * 0.6f));
        }
    }
    else
    {
        Canvas.Icon(Thumbnail.Icon, Min + Room * 0.5f, FMath::Min(Room.Y * 0.55f, SUI::Scaled(34.0f)), Thumbnail.Color);
    }
    if (Thumbnail.bSharpPixels)
    {
        Canvas.SetSharpPixels(false);
    }
}
