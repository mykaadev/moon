#include "TilesEditor/TilesPanel/Widgets/WTilesPanelWidget.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Pictures/Widgets/WPicturesWidget.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Tiles/Components/CTileLayerComponent.h"
#include "Tiles/Types/FTileSet.h"
#include "TilesEditor/TilesPanel/Libraries/LTilePaintingLibrary.h"
#include "TilesEditor/TilesPanel/Types/FTilesPanelData.h"
#include "TilesEditor/TilesPanel/Widgets/WTilePaletteWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Types/FUITool.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "World/Objects/MWorld.h"

/** The largest side of the picture of the stamp, and of one tile in it, in UI pixels */
static constexpr float StampSide = 96.0f;
static constexpr float StampTile = 48.0f;

WTilesPanelWidget::WTilesPanelWidget(IEditorContext& InEditor, FTilesPanelData& InData) : Editor(InEditor), Data(InData) {}

void WTilesPanelWidget::Draw()
{
    const FEntity Layer = LTilePaintingLibrary::FindLayer(Editor);
    if (!Layer.IsValid())
    {
        bool bAny = false;
        Editor.GetShownWorld().Each<CTileLayerComponent>([&bAny](FEntity, const CTileLayerComponent&) { bAny = true; });
        DrawNew(bAny ? "Select the tile layer to paint." : "This scene has no tile layer yet. A new one is empty, and is painted in the viewport.");
        return;
    }
    const auto MakeTool = [this](ETileTool Tool, FStringView Name, FStringView Description, FUIIcon Icon) { return FUITool(Name, Description, Icon, Data.Tool == Tool); };
    const FUITool Tools[] = {MakeTool(ETileTool::Paint, "Paint", "Puts the chosen tiles along the way of the mouse", "TilesEditor.Paint"),
        MakeTool(ETileTool::Erase, "Erase", "Empties cells", "TilesEditor.Erase"),
        MakeTool(ETileTool::Rectangle, "Rectangle", "Fills a box with the chosen tiles", EUIIcon::Square),
        MakeTool(ETileTool::Fill, "Fill", "Fills all cells that hang together and are alike", "TilesEditor.Fill"),
        MakeTool(ETileTool::Pick, "Pick", "Takes tiles from the layer, to paint with them", "TilesEditor.Pick")};
    if (const int32 Pressed = LUILibrary::Tools("Tiles.Tools", Tools); Pressed != IndexNone)
    {
        Data.Tool = static_cast<ETileTool>(Pressed);
        LTilePaintingLibrary::SetOn(Editor, true);
    }
    LUILibrary::Separator();
    LUILibrary::Space();
    DrawPalette(Layer);
    LUILibrary::Space();
    LUILibrary::TextWrapped("Hold Shift to erase and Ctrl to pick. X mirrors the tiles and Z turns them.", EUITone::Muted);
    LUILibrary::Space();
    LUILibrary::TextWrapped(FString::Format("Paints on '{}'. Select another layer to paint on that one.", Layer.GetName()), EUITone::Faint);
}

void WTilesPanelWidget::DrawNew(FStringView Text)
{
    LUILibrary::TextWrapped(Text, EUITone::Muted);
    LUILibrary::Space();
    const TArray<FAssetEntry> Sets = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetEntries("TileSet");
    if (LUILibrary::Button("Make a Tile Layer", EUIButton::Primary, EUIIcon::Plus))
    {
        // With the set that is chosen in the Content Browser, or else the first one
        FCommandArguments Arguments;
        const FAssetId Browsed = Editor.GetBrowsedAsset();
        if (const FAssetEntry* const Chosen = Sets.FindByPredicate([Browsed](const FAssetEntry& Entry) { return Entry.Id == Browsed; }))
        {
            Arguments.SetArgument("set", Chosen->Id.ToString());
        }
        else if (!Sets.IsEmpty())
        {
            Arguments.SetArgument("set", Sets[0].Id.ToString());
        }
        (void)Editor.RunCommand("tiles.create", Arguments);
    }
    if (Sets.IsEmpty())
    {
        LUILibrary::Space();
        LUILibrary::TextWrapped("The project has no tile set yet. Make one in the Content Browser: New, then Tile Set.", EUITone::Muted);
    }
}

void WTilesPanelWidget::DrawStamp(const ATextureAsset& Texture, const FTileSet& Set)
{
    const float Side = LMathLibrary::Min(LUILibrary::Scaled(StampTile), LUILibrary::Scaled(StampSide) / static_cast<float>(LMathLibrary::Max(Data.Stamp.Width, Data.Stamp.Height)));
    {
        const WUICanvasWidget Canvas("Tiles.Stamp", FVector2(static_cast<float>(Data.Stamp.Width), static_cast<float>(Data.Stamp.Height)) * Side);
        WPicturesWidget::DrawChecker(Canvas, FVector2::Zero(), Canvas.GetSize());
        Canvas.SetSharpPixels(Texture.HasSharpPixels());
        for (int32 Index = 0; Index < Data.Stamp.Tiles.Num(); ++Index)
        {
            const FVector2 Corner = FVector2(static_cast<float>(Index % Data.Stamp.Width), static_cast<float>(Index / Data.Stamp.Width)) * Side;
            WTilePaletteWidget::DrawTile(Canvas, Texture, Set, Data.Stamp.Tiles[Index], Corner, Side);
        }
        Canvas.SetSharpPixels(false);
    }
    LUILibrary::SameLine();
    if (LUILibrary::IconButton("TilesEditor.Mirror", "Mirror\nSwaps left and right. X does the same over the viewport"))
    {
        Data.Stamp = Data.Stamp.Mirrored();
    }
    LUILibrary::SameLine();
    if (LUILibrary::IconButton(EUIIcon::RotateCw, "Turn\nTurns the tiles a quarter to the right. Z does the same over the viewport"))
    {
        Data.Stamp = Data.Stamp.TurnedRight();
    }
}

void WTilesPanelWidget::DrawPalette(FEntity Layer)
{
    const FTileSet* const Set = LTilePaintingLibrary::FindSet(Editor, Layer);
    if (Set == nullptr)
    {
        LUILibrary::TextWrapped("The layer has no tile set. Select it and choose one as its Tile Set in Properties.", EUITone::Muted);
        return;
    }
    const TSharedPtr<ATextureAsset> Texture = LTilePaintingLibrary::FindTexture(Editor, *Set);
    if (!Texture.IsValid())
    {
        LUILibrary::TextWrapped(Set->Texture.IsValid() ? "The texture of the tile set loads." : "The tile set has no texture. Open it to choose one.", EUITone::Muted);
        return;
    }
    DrawStamp(*Texture, *Set);
    LUILibrary::Space();
    const FVector2 Free = FVector2(LUILibrary::GetAvailableSize().X, 1.0e6f);
    if (WTilePaletteWidget::Draw("Tiles.Palette", *Texture, *Set, Free, Data.Palette, false))
    {
        const FTileCell Min = Data.Palette.GetMin();
        const FTileCell Max = Data.Palette.GetMax();
        const int32 Columns = static_cast<int32>(Set->GetTileCount(Texture->GetSize()).X);
        FTileStamp Stamp = FTileStamp(Max.X - Min.X + 1, Max.Y - Min.Y + 1);
        for (int32 Index = 0; Index < Stamp.Tiles.Num(); ++Index)
        {
            Stamp.Tiles[Index] = FTile((Min.Y + Index / Stamp.Width) * Columns + Min.X + Index % Stamp.Width + 1);
        }
        Data.Stamp = MoveTemp(Stamp);

        // What was chosen is to be painted
        Data.Tool = Data.Tool == ETileTool::Erase || Data.Tool == ETileTool::Pick ? ETileTool::Paint : Data.Tool;
        LTilePaintingLibrary::SetOn(Editor, true);
    }
}
