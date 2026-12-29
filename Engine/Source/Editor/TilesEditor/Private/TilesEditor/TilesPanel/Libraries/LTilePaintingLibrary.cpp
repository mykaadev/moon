#include "TilesEditor/TilesPanel/Libraries/LTilePaintingLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"
#include "Tiles/Components/CTileLayerComponent.h"
#include "Tiles/Libraries/LTileLayersLibrary.h"
#include "Tiles/Types/FTileSet.h"
#include "TilesEditor/TilesPanel/Modes/MTilesMode.h"
#include "TilesEditor/TilesPanel/Objects/MTilesDrag.h"
#include "TilesEditor/TilesPanel/Tools/MTilesTool.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/DataFiles/Subsystems/SDataLibrarySubsystem.h"
#include "World/Debug/Types/DebugTypes.h"
#include "World/Objects/MWorld.h"

/** The most cells that one fill changes */
static constexpr int32 MostFilled = 1 << 18;

/** How wide the lines around cells are, in pixels */
static constexpr float LineWidth = 2.0f;

bool LTilePaintingLibrary::HandleInput(FTilesPanelData& Data, IEditorContext& Editor, const FToolViewInput& Input)
{
    Data.Hover.Reset();
    Data.Layer = FindLayer(Editor);
    if (!IsOn(Editor) || Editor.IsPlaying() || !Data.Layer.IsValid())
    {
        return false;
    }
    Data.Hover = Input.bOver ? FindCell(Data.Layer, Input) : TOptional<FTileCell>();
    if (!Data.Hover.IsSet())
    {
        return false;
    }
    HandleKeys(Data);
    if (Input.bPressed)
    {
        // Ctrl picks and Shift erases, whatever the tool is
        const ETileTool Tool = Input.bCtrl ? ETileTool::Pick : Data.Tool;
        const bool bErases = Input.bShift || Tool == ETileTool::Erase;
        if (Tool == ETileTool::Fill)
        {
            const FTileStamp Stamp = bErases ? GetEraser() : Data.Stamp;
            int32 Filled = 0;
            Change(Editor, Data.Layer, "Fill Tiles", [&Stamp, &Data, &Filled](CTileLayerComponent& Layer) { Filled = Fill(Layer, Stamp, *Data.Hover); });
            if (Filled == 0)
            {
                LUILibrary::Notify(EUINotify::Info, "Fill works on tiles, and on empty cells near them.");
            }
            return true;
        }
        Editor.BeginDrag(Tool == ETileTool::Pick ? "Pick Tiles" : bErases ? "Erase Tiles" : "Paint Tiles",
            MakeUnique<MTilesDrag>(Data, Editor, Data.Layer, *Data.Hover, Tool, bErases));
    }
    return true;
}

void LTilePaintingLibrary::HandleKeys(FTilesPanelData& Data)
{
    for (const FStringView Key : {FStringView("X"), FStringView("Z")})
    {
        LUILibrary::HoldShortcut(Key);
        if (LUILibrary::IsShortcutPressed(Key))
        {
            Data.Stamp = Key == "X" ? Data.Stamp.Mirrored() : Data.Stamp.TurnedRight();
        }
    }
}

void LTilePaintingLibrary::AddShapes(const FTilesPanelData& Data, FColor Accent, FColor Warning, TArray<FDebugShape>& Out)
{
    if (!Data.Layer.IsValid() || !Data.Hover.IsSet())
    {
        return;
    }

    // The box that is drawn, or the cells that the stamp covers
    const FTileCell Hover = *Data.Hover;
    const bool bStamps = Data.Tool == ETileTool::Paint && !Data.BoxStart.IsSet();
    const FTileCell Start = Data.BoxStart.IsSet() ? *Data.BoxStart : Hover;
    const FTileCell End = bStamps ? FTileCell(Hover.X + Data.Stamp.Width - 1, Hover.Y + Data.Stamp.Height - 1) : Hover;
    const FVector Right = (LTileLayersLibrary::GetMiddle(Data.Layer, FTileCell(1, 0)) - LTileLayersLibrary::GetMiddle(Data.Layer, FTileCell())) * 0.5f;
    const FVector Up = (LTileLayersLibrary::GetMiddle(Data.Layer, FTileCell(0, 1)) - LTileLayersLibrary::GetMiddle(Data.Layer, FTileCell())) * 0.5f;
    const FVector Low = LTileLayersLibrary::GetMiddle(Data.Layer, FTileCell(LMathLibrary::Min(Start.X, End.X), LMathLibrary::Min(Start.Y, End.Y))) - Right - Up;
    const FVector High = LTileLayersLibrary::GetMiddle(Data.Layer, FTileCell(LMathLibrary::Max(Start.X, End.X), LMathLibrary::Max(Start.Y, End.Y))) + Right + Up;
    const FVector Wide = Right * (FVector::DotProduct(High - Low, Right) / Right.LengthSquared());
    const FVector Corners[] = {Low, Low + Wide, High, High - Wide};
    FDebugShape Line;
    Line.Color = Data.Tool == ETileTool::Erase || (Data.BoxStart.IsSet() && !Data.bBoxPaints) ? Warning : Accent;
    Line.Thickness = LineWidth;
    Line.bOnTop = true;
    for (int32 Index = 0; Index < 4; ++Index)
    {
        Line.From = Corners[Index];
        Line.To = Corners[(Index + 1) % 4];
        Out.Add(Line);
    }
}

bool LTilePaintingLibrary::IsOn(const IEditorContext& Editor)
{
    return Editor.GetViewTool() == MTilesTool::ToolId;
}

void LTilePaintingLibrary::SetOn(IEditorContext& Editor, bool bOn)
{
    if (bOn && Editor.GetMode() != MTilesMode::ModeId)
    {
        Editor.SetMode(MTilesMode::ModeId);
    }
    if (bOn || IsOn(Editor))
    {
        Editor.SetViewTool(bOn ? MTilesTool::ToolId : FName());
    }
}

FEntity LTilePaintingLibrary::FindLayer(IEditorContext& Editor)
{
    const FEntity Selected = Editor.GetSelection();
    if (Selected.IsValid() && Selected.HasComponent<CTileLayerComponent>())
    {
        return Selected;
    }
    int32 Count = 0;
    FEntity Only;
    Editor.GetShownWorld().Each<CTileLayerComponent>([&Count, &Only](FEntity Entity, const CTileLayerComponent&)
    {
        ++Count;
        Only = Entity;
    });
    return Count == 1 ? Only : FEntity();
}

const FTileSet* LTilePaintingLibrary::FindSet(IEditorContext& Editor, FEntity Entity)
{
    const FAssetId Set = Entity.IsValid() ? Entity.GetComponent<CTileLayerComponent>().TileSet : FAssetId();
    return Set.IsValid() ? Editor.GetApplication().GetSubsystem<SDataLibrarySubsystem>().Find<FTileSet>(Set) : nullptr;
}

TSharedPtr<ATextureAsset> LTilePaintingLibrary::FindTexture(IEditorContext& Editor, const FTileSet& Set)
{
    if (!Set.Texture.IsValid())
    {
        return nullptr;
    }
    SRenderAssetsSubsystem& Assets = Editor.GetApplication().GetSubsystem<SRenderAssetsSubsystem>();
    Assets.RequestTexture(Set.Texture);
    return Assets.FindTexture(Set.Texture);
}

int32 LTilePaintingLibrary::GetColumns(IEditorContext& Editor, FEntity Entity)
{
    const FTileSet* const Set = FindSet(Editor, Entity);
    const TSharedPtr<ATextureAsset> Texture = Set != nullptr ? FindTexture(Editor, *Set) : nullptr;
    return Texture.IsValid() ? static_cast<int32>(Set->GetTileCount(Texture->GetSize()).X) : 0;
}

TOptional<FTileCell> LTilePaintingLibrary::FindCell(FEntity Entity, const FToolViewInput& Input)
{
    const FVector Middle = LTileLayersLibrary::GetMiddle(Entity, FTileCell());
    const FVector Right = LTileLayersLibrary::GetMiddle(Entity, FTileCell(1, 0)) - Middle;
    const FVector Up = LTileLayersLibrary::GetMiddle(Entity, FTileCell(0, 1)) - Middle;
    const TOptional<FVector> Place = Input.FindOnPlane(Middle, FVector::CrossProduct(Right, Up).GetSafeNormal());
    return Place.IsSet() ? LTileLayersLibrary::FindCell(Entity, *Place) : TOptional<FTileCell>();
}

void LTilePaintingLibrary::Change(IEditorContext& Editor, FEntity Entity, FStringView Title, const TFunction<void(CTileLayerComponent&)>& Change)
{
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin(Title, EChangeSource::Editor);
    Transactions.Modify(Entity);
    Change(Entity.EditComponent<CTileLayerComponent>());
    Transactions.End();
}

void LTilePaintingLibrary::PaintLine(CTileLayerComponent& Layer, const FTileStamp& Stamp, FTileCell Start, FTileCell From, FTileCell To)
{
    TArray<FTileChange> Changes;
    const int32 Steps = LMathLibrary::Max(LMathLibrary::Abs(To.X - From.X), LMathLibrary::Abs(To.Y - From.Y));
    for (int32 Step = 0; Step <= Steps; ++Step)
    {
        const float Share = Steps > 0 ? static_cast<float>(Step) / static_cast<float>(Steps) : 0.0f;
        const FTileCell Place = FTileCell(From.X + LMathLibrary::RoundToInt(static_cast<float>(To.X - From.X) * Share),
            From.Y + LMathLibrary::RoundToInt(static_cast<float>(To.Y - From.Y) * Share));
        for (int32 Row = 0; Row < Stamp.Height; ++Row)
        {
            for (int32 Column = 0; Column < Stamp.Width; ++Column)
            {
                const FTileCell Cell = FTileCell(Place.X + Column, Place.Y + Row);
                Changes.Add(FTileChange(Cell, Stamp.GetTile(Cell, Start)));
            }
        }
    }
    LTileLayersLibrary::SetTiles(Layer, Changes);
}

void LTilePaintingLibrary::PaintBox(CTileLayerComponent& Layer, const FTileStamp& Stamp, FTileCell From, FTileCell To)
{
    const FTileCell Min = FTileCell(LMathLibrary::Min(From.X, To.X), LMathLibrary::Min(From.Y, To.Y));
    const FTileCell Max = FTileCell(LMathLibrary::Max(From.X, To.X), LMathLibrary::Max(From.Y, To.Y));
    if (Stamp.Tiles.Num() == 1)
    {
        LTileLayersLibrary::FillBox(Layer, Min, Max, Stamp.Tiles[0]);
        return;
    }
    TArray<FTileChange> Changes;
    for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
    {
        for (int32 X = Min.X; X <= Max.X; ++X)
        {
            Changes.Add(FTileChange(FTileCell(X, Y), Stamp.GetTile(FTileCell(X, Y), Min)));
        }
    }
    LTileLayersLibrary::SetTiles(Layer, Changes);
}

int32 LTilePaintingLibrary::Fill(CTileLayerComponent& Layer, const FTileStamp& Stamp, FTileCell Start)
{
    FTileCell Min;
    FTileCell Max;
    if (!LTileLayersLibrary::FindBounds(Layer, Min, Max))
    {
        return 0;
    }
    TArray<FTileChange> Changes;
    for (const FTileCell& Cell : LTileLayersLibrary::FindArea(Layer, Start, Min, Max, MostFilled))
    {
        Changes.Add(FTileChange(Cell, Stamp.GetTile(Cell, Start)));
    }
    LTileLayersLibrary::SetTiles(Layer, Changes);
    return Changes.Num();
}

FTileStamp LTilePaintingLibrary::Pick(const CTileLayerComponent& Layer, FTileCell From, FTileCell To)
{
    const FTileCell Min = FTileCell(LMathLibrary::Min(From.X, To.X), LMathLibrary::Min(From.Y, To.Y));
    FTileStamp Stamp = FTileStamp(LMathLibrary::Abs(To.X - From.X) + 1, LMathLibrary::Abs(To.Y - From.Y) + 1);
    for (int32 Row = 0; Row < Stamp.Height; ++Row)
    {
        for (int32 Column = 0; Column < Stamp.Width; ++Column)
        {
            Stamp.Tiles[Row * Stamp.Width + Column] = LTileLayersLibrary::GetTile(Layer, FTileCell(Min.X + Column, Min.Y + Stamp.Height - 1 - Row));
        }
    }
    return Stamp;
}
