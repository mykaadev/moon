#include "TilesEditor/TilesPanel/Tools/MTilesTool.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "Tiles/Components/CTileLayerComponent.h"
#include "Tiles/Libraries/LTileLayersLibrary.h"
#include "Tiles/Types/FTileSet.h"
#include "TilesEditor/TilesPanel/Libraries/LTilePaintingLibrary.h"
#include "UI/Types/FUIPanelDesc.h"
#include "World/Objects/MWorld.h"

/** The tools by their names in tiles.tool, in the order of ETileTool */
static constexpr FStringView ToolNames[] = {"Paint", "Erase", "Rectangle", "Fill", "Pick"};

/** The widest and highest stamp that a command makes, in tiles, and the widest box that it paints, in cells */
static constexpr int32 MostStamp = 64;
static constexpr int32 MostBox = 4096;

MTilesTool::MTilesTool(IEditorContext& InEditor)
    : MEditorTool(InEditor), Editor(InEditor), Mode(InEditor, Data), Widget(InEditor, Data)
{
    FUIPanelDesc Panel(ToolId, "Tiles");
    Panel.Group = FUIPanelGroups::Scene;
    Panel.Icon = EUIIcon::Grid;
    Panel.bMainSection = true;
    Panel.DefaultDock = EUIDock::Left;
    Panel.bDocksWhenOpened = true;
    Panel.DefaultSize = FVector2(340.0f, 560.0f);
    Panel.Draw = [this]() { Widget.Draw(); };
    RegisterPanel(MoveTemp(Panel));
    RegisterCommands();
}

bool MTilesTool::FindBounds(FEntity Entity, FVector& OutMin, FVector& OutMax) const
{
    FTileCell Min;
    FTileCell Max;
    if (!Entity.HasComponent<CTileLayerComponent>() || !LTileLayersLibrary::FindBounds(Entity.GetComponent<CTileLayerComponent>(), Min, Max))
    {
        return false;
    }
    OutMin = LTileLayersLibrary::GetMiddle(Entity, Min);
    OutMax = OutMin;
    for (const FTileCell Cell : {Max, FTileCell(Min.X, Max.Y), FTileCell(Max.X, Min.Y)})
    {
        OutMin = FVector::Min(OutMin, LTileLayersLibrary::GetMiddle(Entity, Cell));
        OutMax = FVector::Max(OutMax, LTileLayersLibrary::GetMiddle(Entity, Cell));
    }
    return true;
}

/** The cell that Text says, such as "3,-1" */
static TResult<FTileCell> ReadCell(FStringView Text)
{
    const TArray<FString> Parts = FString(Text).Split(",", true);
    const TOptional<float> X = Parts.Num() == 2 ? Parts[0].ToFloat() : TOptional<float>();
    const TOptional<float> Y = Parts.Num() == 2 ? Parts[1].ToFloat() : TOptional<float>();
    if (!X.IsSet() || !Y.IsSet() || LMathLibrary::Abs(*X) > 1.0e6f || LMathLibrary::Abs(*Y) > 1.0e6f)
    {
        return MakeError("A cell is two whole numbers, such as 3,-1, not '{}'.", Text);
    }
    return FTileCell(LMathLibrary::RoundToInt(*X), LMathLibrary::RoundToInt(*Y));
}

/** The whole number Name of Arguments from Min to Max; Usual when it was left out */
static TResult<int32> ReadWhole(const FCommandArguments& Arguments, FStringView Name, int32 Usual, int32 Min, int32 Max)
{
    const TResult<float> Number = Arguments.ReadNumber(Name, static_cast<float>(Usual));
    ENGINE_RETURN_IF_ERROR(Number);
    return LMathLibrary::Clamp(LMathLibrary::RoundToInt(*Number), Min, Max);
}

void MTilesTool::RegisterCommands()
{
    const auto Make = [this](FStringView Id, FStringView Name, FStringView Description, TArray<FCommandInput> Inputs, bool bEdits,
                          TFunction<TResult<FCommandResult>(const FCommandArguments&)> Run)
    {
        FCommandDesc Desc(Id, Name);
        Desc.Category = "Tiles";
        Desc.Description = FString(Description);
        Desc.Inputs = MoveTemp(Inputs);
        Desc.bUndoable = bEdits;
        Desc.Run = MoveTemp(Run);
        if (bEdits)
        {
            RegisterEditCommand(MoveTemp(Desc));
            return;
        }
        RegisterCommand(MoveTemp(Desc));
    };
    const FCommandInput Layer = FCommandInput::MakeOptional("layer", "entity", "The layer; left out, the selected or only one");
    Make("tiles.create", "Make a Tile Layer", "Adds an empty tile layer to the scene.",
        {FCommandInput::MakeOptional("name", "text", "Its name; Tiles when left out"),
            FCommandInput::MakeOptional("set", "asset", "The tile set that it is painted with"),
            FCommandInput::MakeOptional("size", "number", "How wide and high a tile is, in centimeters; 100 when left out")},
        true, [this](const FCommandArguments& Arguments) { return CreateLayer(Arguments); });
    Make("tiles.tool", "Choose the Tile Tool", "Turns Tiles mode on with one of its tools, which the left button then works.",
        {FCommandInput::MakeRequired("tool", "text", "Paint, Erase, Rectangle, Fill or Pick")}, false,
        [this](const FCommandArguments& Arguments) { return ChooseTool(Arguments); });
    Make("tiles.brush", "Choose the Tiles to Paint", "Chooses a tile, or a box of them in the picture of the set, to paint with.",
        {FCommandInput::MakeRequired("tile", "number", "The tile, or the top left one of a box, counted from 1 along the rows of the set"),
            FCommandInput::MakeOptional("width", "number", "How many tiles the box is wide; 1 when left out"),
            FCommandInput::MakeOptional("height", "number", "How many tiles it is high; 1 when left out"),
            FCommandInput::MakeOptional("turns", "number", "How many quarters it is turned to the right"),
            FCommandInput::MakeOptional("mirrored", "bool", "True to mirror it, before it is turned")},
        false, [this](const FCommandArguments& Arguments) { return ChooseTiles(Arguments); });
    const FCommandInput Erase = FCommandInput::MakeOptional("erase", "bool", "True to empty the cells");
    Make("tiles.paint", "Paint Tiles", "Fills a box of cells with the tiles that are chosen, as one step to undo.",
        {FCommandInput::MakeRequired("from", "text", "A corner of the box, in cells to the right and up from the entity, such as 0,0"),
            FCommandInput::MakeOptional("to", "text", "The corner across from it; left out, only one cell"), Erase, Layer},
        true, [this](const FCommandArguments& Arguments) { return Paint(Arguments, false); });
    Make("tiles.fill", "Fill Tiles", "Fills the cells that hang together with one and are alike with the tiles that are chosen, as one step to undo.",
        {FCommandInput::MakeRequired("from", "text", "The cell to start in, such as 0,0"), Erase, Layer}, true,
        [this](const FCommandArguments& Arguments) { return Paint(Arguments, true); });
    Make("tiles.pick", "Pick Tiles", "Takes the tiles of a box of a layer to paint with.",
        {FCommandInput::MakeRequired("from", "text", "A corner of the box, such as 0,0"),
            FCommandInput::MakeOptional("to", "text", "The corner across from it; left out, only one cell"), Layer},
        false, [this](const FCommandArguments& Arguments) { return PickTiles(Arguments); });
}

TResult<FEntity> MTilesTool::ReadLayer(const FCommandArguments& Arguments) const
{
    if (const FString* const Reference = Arguments.FindArgument("layer"))
    {
        const TResult<FEntity> Named = LWorldCommandsLibrary::FindEntity(Editor.GetShownWorld(), *Reference);
        ENGINE_RETURN_IF_ERROR(Named);
        if (!Named->HasComponent<CTileLayerComponent>())
        {
            return MakeError("'{}' has no Tile Layer component.", Named->GetName());
        }
        return *Named;
    }
    const FEntity Layer = LTilePaintingLibrary::FindLayer(Editor);
    if (!Layer.IsValid())
    {
        return MakeError("Name the layer, or make one with tiles.create.");
    }
    return Layer;
}

TResult<FCommandResult> MTilesTool::CreateLayer(const FCommandArguments& Arguments)
{
    CTileLayerComponent Layer;
    const TResult<int32> Size = ReadWhole(Arguments, "size", 100, 1, 100000);
    ENGINE_RETURN_IF_ERROR(Size);
    Layer.TileSize = FVector2(static_cast<float>(*Size), static_cast<float>(*Size));
    if (const FString* const Set = Arguments.FindArgument("set"))
    {
        const TResult<FAssetEntry> Found = Editor.GetApplication().GetSubsystem<MAssetRegistry>().Resolve(*Set, "TileSet");
        ENGINE_RETURN_IF_ERROR(Found);
        Layer.TileSet = Found->Id;
    }
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin("Make a Tile Layer", EChangeSource::Editor);
    FCommandArguments Creation;
    Creation.SetArgument("name", Arguments.GetArgumentOr("name", "Tiles"));
    Creation.SetArgument("location", "[0, 0, 0]");
    const TOptional<FCommandResult> Made = Editor.RunCommand("entity.create", Creation);
    const FEntity Entity = Made.IsSet() ? LWorldCommandsLibrary::GetResultEntity(Editor.GetShownWorld(), *Made) : FEntity();
    if (!Entity.IsValid())
    {
        (void)Transactions.Cancel();
        return MakeError("No entity can be made for the layer.");
    }
    Entity.AddComponent(Layer);
    Transactions.End();
    Editor.Select(Entity);
    return FCommandResult(FString::Format("Made '{}'.", Entity.GetName()), Entity.GetNumber());
}

TResult<FCommandResult> MTilesTool::ChooseTool(const FCommandArguments& Arguments)
{
    const FString Name = Arguments.GetArgument("tool");
    for (int32 Index = 0; Index < TArrayView<const FStringView>(ToolNames).Num(); ++Index)
    {
        if (ToolNames[Index].Equals(Name, ECaseSensitivity::Insensitive))
        {
            Data.Tool = static_cast<ETileTool>(Index);
            LTilePaintingLibrary::SetOn(Editor, true);
            return FCommandResult(FString::Format("The tool is {}.", ToolNames[Index]));
        }
    }
    return MakeError("There is no tool '{}'. There are Paint, Erase, Rectangle, Fill and Pick.", Name);
}

TResult<FCommandResult> MTilesTool::ChooseTiles(const FCommandArguments& Arguments)
{
    const TResult<int32> Tile = ReadWhole(Arguments, "tile", 1, 1, static_cast<int32>(FTile::NumberBits));
    ENGINE_RETURN_IF_ERROR(Tile);
    const TResult<int32> Width = ReadWhole(Arguments, "width", 1, 1, MostStamp);
    ENGINE_RETURN_IF_ERROR(Width);
    const TResult<int32> Height = ReadWhole(Arguments, "height", 1, 1, MostStamp);
    ENGINE_RETURN_IF_ERROR(Height);
    const TResult<int32> Turns = ReadWhole(Arguments, "turns", 0, 0, 3);
    ENGINE_RETURN_IF_ERROR(Turns);
    const FEntity Layer = LTilePaintingLibrary::FindLayer(Editor);
    const int32 Columns = LTilePaintingLibrary::GetColumns(Editor, Layer);
    if (*Height > 1 && Columns == 0)
    {
        return MakeError("The picture of the tile set is not loaded yet.");
    }
    FTileStamp Stamp = FTileStamp(*Width, *Height);
    for (int32 Index = 0; Index < Stamp.Tiles.Num(); ++Index)
    {
        Stamp.Tiles[Index] = FTile(*Tile + Index / *Width * Columns + Index % *Width);
    }
    Stamp = Arguments.IsOn("mirrored") ? Stamp.Mirrored() : Stamp;
    for (int32 Turn = 0; Turn < *Turns; ++Turn)
    {
        Stamp = Stamp.TurnedRight();
    }
    Data.Stamp = Stamp;
    Data.Palette.bChosen = Columns > 0;
    if (Columns > 0)
    {
        Data.Palette.From = FTileCell((*Tile - 1) % Columns, (*Tile - 1) / Columns);
        Data.Palette.To = FTileCell(Data.Palette.From.X + *Width - 1, Data.Palette.From.Y + *Height - 1);
    }
    return FCommandResult(FString::Format("Paints with {} by {} tiles.", Stamp.Width, Stamp.Height));
}

TResult<FCommandResult> MTilesTool::Paint(const FCommandArguments& Arguments, bool bArea)
{
    const TResult<FEntity> Entity = ReadLayer(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const TResult<FTileCell> From = ReadCell(Arguments.GetArgument("from"));
    ENGINE_RETURN_IF_ERROR(From);
    const TResult<FTileCell> To = ReadCell(Arguments.GetArgumentOr("to", Arguments.GetArgument("from")));
    ENGINE_RETURN_IF_ERROR(To);
    if (LMathLibrary::Abs(To->X - From->X) >= MostBox || LMathLibrary::Abs(To->Y - From->Y) >= MostBox)
    {
        return MakeError("A box is at most {} cells wide and high.", MostBox);
    }
    const FTileStamp Stamp = Arguments.IsOn("erase") ? LTilePaintingLibrary::GetEraser() : Data.Stamp;
    int32 Filled = (LMathLibrary::Abs(To->X - From->X) + 1) * (LMathLibrary::Abs(To->Y - From->Y) + 1);
    LTilePaintingLibrary::Change(Editor, *Entity, bArea ? "Fill Tiles" : Arguments.IsOn("erase") ? "Erase Tiles" : "Paint Tiles",
        [&Stamp, &From, &To, &Filled, bArea](CTileLayerComponent& Layer)
    {
        if (bArea)
        {
            Filled = LTilePaintingLibrary::Fill(Layer, Stamp, *From);
            return;
        }
        LTilePaintingLibrary::PaintBox(Layer, Stamp, *From, *To);
    });
    return FCommandResult(FString::Format("Changed {} cells of '{}'.", Filled, Entity->GetName()));
}

TResult<FCommandResult> MTilesTool::PickTiles(const FCommandArguments& Arguments)
{
    const TResult<FEntity> Entity = ReadLayer(Arguments);
    ENGINE_RETURN_IF_ERROR(Entity);
    const TResult<FTileCell> From = ReadCell(Arguments.GetArgument("from"));
    ENGINE_RETURN_IF_ERROR(From);
    const TResult<FTileCell> To = ReadCell(Arguments.GetArgumentOr("to", Arguments.GetArgument("from")));
    ENGINE_RETURN_IF_ERROR(To);
    if (LMathLibrary::Abs(To->X - From->X) >= MostStamp || LMathLibrary::Abs(To->Y - From->Y) >= MostStamp)
    {
        return MakeError("A box to pick is at most {} cells wide and high.", MostStamp);
    }
    const FTileStamp Picked = LTilePaintingLibrary::Pick(Entity->GetComponent<CTileLayerComponent>(), *From, *To);
    if (!Picked.Tiles.ContainsByPredicate([](FTile Tile) { return !Tile.IsEmpty(); }))
    {
        return MakeError("There is no tile to pick.");
    }
    Data.Stamp = Picked;
    Data.Palette.bChosen = false;
    return FCommandResult(FString::Format("Paints with {} by {} tiles.", Picked.Width, Picked.Height));
}
