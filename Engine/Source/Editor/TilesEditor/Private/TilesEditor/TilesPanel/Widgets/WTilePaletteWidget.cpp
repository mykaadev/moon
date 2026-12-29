#include "TilesEditor/TilesPanel/Widgets/WTilePaletteWidget.h"

#include "EditorFramework/Pictures/Widgets/WPicturesWidget.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Tiles/Types/FTile.h"
#include "Tiles/Types/FTileSet.h"
#include "TilesEditor/TilesPanel/Types/FTilePaletteData.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"

/** How strongly the lines between tiles and the fill of solid parts show, from 0 to 255 */
static constexpr uint8 GridAlpha = 70;
static constexpr uint8 SolidAlpha = 70;

/** The width of the lines around chosen tiles and solid parts, in UI pixels */
static constexpr float LineWidth = 2.0f;

/** Color with another alpha */
static FColor WithAlpha(FColor Color, uint8 Alpha)
{
    Color.A = Alpha;
    return Color;
}

bool WTilePaletteWidget::Draw(FStringView Id, const ATextureAsset& Texture, const FTileSet& Set, FVector2 Size, FTilePaletteData& Data, bool bShowSolids)
{
    const FVector2 Whole = Texture.GetSize();
    const FVector2 Count = Set.GetTileCount(Whole);
    const int32 Columns = static_cast<int32>(Count.X);
    const int32 Rows = static_cast<int32>(Count.Y);
    if (Columns <= 0 || Rows <= 0)
    {
        LUILibrary::TextWrapped("The texture is smaller than one tile. Set the Tile Size of the set.", EUITone::Muted);
        return false;
    }
    const float Scale = LMathLibrary::Max(LMathLibrary::Min(Size.X / Whole.X, Size.Y / Whole.Y), 0.01f);
    const WUICanvasWidget Canvas(Id, Whole * Scale);
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    WPicturesWidget::DrawChecker(Canvas, FVector2::Zero(), Canvas.GetSize());
    Canvas.SetSharpPixels(Texture.HasSharpPixels());
    Canvas.Image(Texture.GetUITextureId(), FVector2::Zero(), Canvas.GetSize());
    Canvas.SetSharpPixels(false);
    const FVector2 Step = (Set.TileSize + Set.Spacing) * Scale;
    const FVector2 Tile = Set.TileSize * Scale;
    const auto GetCorner = [&Set, Step, Scale](int32 X, int32 Y)
    {
        return Set.Offset * Scale + FVector2(Step.X * static_cast<float>(X), Step.Y * static_cast<float>(Y));
    };
    if (Set.Spacing == FVector2::Zero())
    {
        // Lines from side to side are far fewer than boxes
        const FColor Line = WithAlpha(Colors.TextFaint, GridAlpha);
        for (int32 X = 0; X <= Columns; ++X)
        {
            Canvas.Line(GetCorner(X, 0), GetCorner(X, Rows), Line);
        }
        for (int32 Y = 0; Y <= Rows; ++Y)
        {
            Canvas.Line(GetCorner(0, Y), GetCorner(Columns, Y), Line);
        }
    }
    if (bShowSolids)
    {
        for (const FTileInfo& Info : Set.Tiles)
        {
            if (Info.Tile >= 1 && Info.Tile <= Columns * Rows)
            {
                DrawSolid(Canvas, Info, GetCorner((Info.Tile - 1) % Columns, (Info.Tile - 1) / Columns), Tile);
            }
        }
    }

    // The tile under the mouse, and the box from where the button went down
    const FVector2 Mouse = Canvas.GetMousePosition() - Set.Offset * Scale;
    const FTileCell Over = FTileCell(LMathLibrary::Clamp(static_cast<int32>(LMathLibrary::Floor(Mouse.X / Step.X)), 0, Columns - 1),
        LMathLibrary::Clamp(static_cast<int32>(LMathLibrary::Floor(Mouse.Y / Step.Y)), 0, Rows - 1));
    const FTilePaletteData Before = Data;
    if (Canvas.WasPressed() && Canvas.IsHovered() && Canvas.IsDragging(EUIMouseButton::Left))
    {
        Data.From = Over;
        Data.bChosen = true;
        Data.bChoosing = true;
    }
    Data.bChoosing = Data.bChoosing && Canvas.IsDragging(EUIMouseButton::Left);
    if (Data.bChoosing)
    {
        Data.To = Over;
    }
    if (Canvas.IsHovered())
    {
        Canvas.StrokeRect(GetCorner(Over.X, Over.Y), GetCorner(Over.X, Over.Y) + Tile, Colors.TextFaint);
        LUILibrary::Tooltip(FString::Format("Tile {}", Over.Y * Columns + Over.X + 1));
    }
    const FTileCell Min = Data.GetMin();
    const FTileCell Max = Data.GetMax();
    if (Data.bChosen && Max.X < Columns && Max.Y < Rows)
    {
        Canvas.StrokeRect(GetCorner(Min.X, Min.Y), GetCorner(Max.X, Max.Y) + Tile, Colors.Accent, LUILibrary::Scaled(LineWidth));
    }
    return Data.bChoosing && (!Before.bChoosing || Before.From != Data.From || Before.To != Data.To);
}

void WTilePaletteWidget::DrawTile(const WUICanvasWidget& Canvas, const ATextureAsset& Texture, const FTileSet& Set, FTile Tile, FVector2 Corner, float Side)
{
    const FVector2 Whole = Texture.GetSize();
    const int32 Columns = static_cast<int32>(Set.GetTileCount(Whole).X);
    if (Tile.IsEmpty() || Columns <= 0)
    {
        return;
    }
    const int32 Index = Tile.GetNumber() - 1;
    const FVector2 Step = Set.TileSize + Set.Spacing;
    const FVector2 First = Set.Offset + FVector2(Step.X * static_cast<float>(Index % Columns), Step.Y * static_cast<float>(Index / Columns));
    const FVector2 Around[4] = {FVector2(0.0f, 0.0f), FVector2(1.0f, 0.0f), FVector2(1.0f, 1.0f), FVector2(0.0f, 1.0f)};
    FVector2 Corners[4];
    FVector2 Uvs[4];
    for (int32 Place = 0; Place < 4; ++Place)
    {
        // As the shader of tiles does it
        FVector2 Inside = Around[Place];
        Inside.X = Tile.IsMirrored() ? 1.0f - Inside.X : Inside.X;
        Inside.Y = Tile.IsUpsideDown() ? 1.0f - Inside.Y : Inside.Y;
        Inside = Tile.IsTurned() ? FVector2(Inside.Y, Inside.X) : Inside;
        Corners[Place] = Corner + Around[Place] * Side;
        Uvs[Place] = FVector2((First.X + Inside.X * Set.TileSize.X) / Whole.X, (First.Y + Inside.Y * Set.TileSize.Y) / Whole.Y);
    }
    Canvas.ImageCorners(Texture.GetUITextureId(), Corners, Uvs);
}

void WTilePaletteWidget::DrawSolid(const WUICanvasWidget& Canvas, const FTileInfo& Tile, FVector2 Corner, FVector2 Size)
{
    // What is one way has only its top
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const FColor Color = Tile.bOneWay ? Colors.Warning : Colors.Accent;
    const float Width = LUILibrary::Scaled(LineWidth);
    if (Tile.Solid == ETileSolid::Whole)
    {
        if (Tile.bOneWay)
        {
            Canvas.Line(Corner + FVector2(0.0f, Width * 0.5f), Corner + FVector2(Size.X, Width * 0.5f), Color, Width);
            return;
        }
        Canvas.FillRect(Corner, Corner + Size, WithAlpha(Color, SolidAlpha));
        return;
    }
    if (Tile.Solid == ETileSolid::Outline)
    {
        TArray<FVector2> Points;
        for (const FVector2 Point : Tile.Points)
        {
            Points.Add(Corner + FVector2(Point.X * Size.X, (1.0f - Point.Y) * Size.Y));
        }
        Canvas.Polyline(Points, Color, Width, true);
    }
}
