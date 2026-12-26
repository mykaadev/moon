#include "Terrain/Objects/MTerrainPaintImages.h"

#include "Assets/Images/Types/FImage.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Terrain/Libraries/LTerrainPaintsLibrary.h"

MTerrainPaintImages::~MTerrainPaintImages()
{
    for (const TSharedPtr<FTerrainPaintImages>& Set : Sets)
    {
        for (const FAssetId Image : Set->Images)
        {
            Loader.Release(Image);
        }
    }
}

void MTerrainPaintImages::Show(TSharedPtr<FTerrainPaintImages>& Held, const FTerrainPaintSource& Source)
{
    const int32 Count = (LMathLibrary::Clamp(Source.Surfaces, 0, LTerrainPaintsLibrary::MaxSurfaces) + 3) / 4;
    if (Count == 0)
    {
        Release(Held);
        return;
    }
    const auto Fits = [&Source, Count](const FTerrainPaintImages& Set)
    {
        return Set.Owner == Source.Owner && Set.Key == Source.Key && Set.Images.Num() == Count
            && Set.Columns == Source.Columns && Set.Rows == Source.Rows;
    };
    if (Held.IsValid() && Fits(*Held))
    {
        return;
    }

    // The same terrain in another world, such as the one that a game plays in, shows the same images
    if (!Held.IsValid())
    {
        for (const TSharedPtr<FTerrainPaintImages>& Set : Sets)
        {
            if (Fits(*Set))
            {
                Held = Set;
                ++Held->Users;
                return;
            }
        }
    }
    if (!Held.IsValid() || Held->Users > 1 || Held->Images.Num() != Count)
    {
        Release(Held);
        Held = MakeShared<FTerrainPaintImages>();
        Held->Owner = Source.Owner;
        Held->Users = 1;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            Held->Images.Add(FAssetId::New());
            Loader.Acquire(Held->Images.Last());
        }
        Sets.Add(Held);
    }
    Draw(*Held, Source);
    Held->Key = Source.Key;
}

void MTerrainPaintImages::Release(TSharedPtr<FTerrainPaintImages>& Held)
{
    if (Held.IsValid() && --Held->Users <= 0)
    {
        for (const FAssetId Image : Held->Images)
        {
            Loader.Release(Image);
        }
        Sets.Remove(Held);
    }
    Held.Reset();
}

void MTerrainPaintImages::Draw(FTerrainPaintImages& Images, const FTerrainPaintSource& Source)
{
    static constexpr int32 Side = FTerrainTile::Side;
    const int32 Columns = Source.Columns;
    const int32 Rows = Source.Rows;
    const FTerrainSculpt None(Columns, Rows);
    const FTerrainSculpt& Shown = Source.Sculpt != nullptr ? *Source.Sculpt : None;
    const bool bPaint = LTerrainPaintsLibrary::HasPaint(Shown);
    const bool bSameSize = Images.Columns == Columns && Images.Rows == Rows && !Images.Tiles.IsEmpty();
    const bool bWhole = !bSameSize || (bPaint && !Images.bFull);
    Images.Columns = Columns;
    Images.Rows = Rows;
    FTerrainRect Rect;
    if (bWhole)
    {
        // A terrain that nobody painted costs one pixel
        Rect.Columns = Columns;
        Rect.Rows = Rows;
        Images.bFull = bPaint;
        for (int32 Group = 0; Group < Images.Images.Num(); ++Group)
        {
            FImage Whole;
            if (bPaint)
            {
                Whole = LTerrainPaintsLibrary::MakeImage(Shown, Rect, Group);
            }
            else
            {
                Whole.Width = 1;
                Whole.Height = 1;
                Whole.Pixels.SetNum(4);
            }
            (void)Loader.AddImage(Images.Images[Group], MoveTemp(Whole));
        }
    }
    const int32 Across = (Columns + Side - 1) / Side;
    for (int32 Index = 0; Index < Shown.PaintTiles.Num() && !bWhole; ++Index)
    {
        const TSharedPtr<const FTerrainPaintTile>& Old = Images.Tiles[Index];
        const TSharedPtr<const FTerrainPaintTile>& New = Shown.PaintTiles[Index];
        if (Old == New)
        {
            continue;
        }
        Rect.Column = Index % Across * Side;
        Rect.Row = Index / Across * Side;
        Rect.Columns = LMathLibrary::Min(Side, Columns - Rect.Column);
        Rect.Rows = LMathLibrary::Min(Side, Rows - Rect.Row);
        const uint32 Touched = (Old.IsValid() ? Old->Surfaces : 0) | (New.IsValid() ? New->Surfaces : 0);
        for (int32 Group = 0; Group < Images.Images.Num(); ++Group)
        {
            if ((Touched >> (Group * 4) & 0xFu) != 0)
            {
                (void)Loader.ChangeImage(
                    Images.Images[Group], LTerrainPaintsLibrary::MakeImage(Shown, Rect, Group), Rect.Column, Rect.Row);
            }
        }
    }
    Images.Tiles = Shown.PaintTiles;
}
