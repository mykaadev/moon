#include "Rendering/Widgets/WTextureOverlayWidget.h"

#include "Assets/Images/Libraries/LImagesLibrary.h"
#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Objects/MRenderer.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"

// The size of the text, in points
static constexpr float FontSize = 12.0f;

// The space around the lines, and from the top of the area, in points
static constexpr float Padding = 6.0f;
static constexpr float Top = 80.0f;

// The most characters of a name shown; longer names keep their end
static constexpr int32 NameWidth = 32;

// Bytes in a megabyte
static constexpr double Megabyte = 1024.0 * 1024.0;

void WTextureOverlayWidget::DrawIfShown(
    const WUICanvasWidget& Canvas, FUIFont Font, const SDebugDrawSubsystem& Debug, const MRenderer& Renderer)
{
    if (!Debug.IsShown(LRenderViewsLibrary::TexturesCategory))
    {
        return;
    }
    const TArray<FResidentTexture> Textures = Renderer.GetResidentTextures();
    const TArray<FString> Lines = GetLines(Textures);
    FVector2 TextSize;
    for (const FString& Line : Lines)
    {
        const FVector2 Size = WUICanvasWidget::MeasureText(Font, FontSize, Line);
        TextSize = FVector2(LMathLibrary::Max(TextSize.X, Size.X), TextSize.Y + Size.Y);
    }
    const FVector2 BoxPosition = FVector2(Padding, Top);
    Canvas.FillRect(BoxPosition, BoxPosition + TextSize + FVector2(Padding * 2.0f, Padding * 2.0f), FColor::Black().WithAlpha(190));
    float Y = BoxPosition.Y + Padding;
    for (const FString& Line : Lines)
    {
        Canvas.Text(Font, FontSize, FVector2(BoxPosition.X + Padding, Y), Line, FColor::White());
        Y += WUICanvasWidget::MeasureText(Font, FontSize, Line).Y;
    }
}

TArray<FString> WTextureOverlayWidget::GetLines(TArrayView<const FResidentTexture> Textures)
{
    // The total, then each format in use with its count and megabytes
    int64 TotalBytes = 0;
    for (const FResidentTexture& Texture : Textures)
    {
        TotalBytes += Texture.Bytes;
    }
    TArray<FString> Lines;
    Lines.Add(FString::Format(
        "Textures  {} resident  {:.2f} MB", Textures.Num(), static_cast<double>(TotalBytes) / Megabyte));
    for (const EImageFormat Format : {EImageFormat::Bc7, EImageFormat::Rgba8})
    {
        int32 Count = 0;
        int64 Bytes = 0;
        for (const FResidentTexture& Texture : Textures)
        {
            if (Texture.Format == Format)
            {
                ++Count;
                Bytes += Texture.Bytes;
            }
        }
        if (Count > 0)
        {
            Lines.Add(FString::Format("  {:<6} {:>3} {:>7.2f} MB", LImagesLibrary::GetFormatName(Format), Count,
                static_cast<double>(Bytes) / Megabyte));
        }
    }

    // The largest textures one by one
    for (int32 Index = 0; Index < Textures.Num() && Index < MaxRows; ++Index)
    {
        const FResidentTexture& Texture = Textures[Index];
        FString Name =
            Texture.Name.Len() > NameWidth ? FString::Format("...{}", Texture.Name.Right(NameWidth - 3)) : Texture.Name;
        while (Name.Len() < NameWidth)
        {
            Name.AppendChar(' ');
        }
        const FString Format =
            FString::Format("{} {}", LImagesLibrary::GetFormatName(Texture.Format), Texture.bSrgb ? "sRGB" : "linear");
        const FString Size = FString::Format("{}x{}", Texture.Width, Texture.Height);
        Lines.Add(FString::Format("{} {:<12} {:<11} {:>2} mips {:>7.2f} MB", Name, Format, Size,
            Texture.MipCount, static_cast<double>(Texture.Bytes) / Megabyte));
    }
    if (Textures.Num() > MaxRows)
    {
        Lines.Add(FString::Format("... and {} more", Textures.Num() - MaxRows));
    }
    return Lines;
}
