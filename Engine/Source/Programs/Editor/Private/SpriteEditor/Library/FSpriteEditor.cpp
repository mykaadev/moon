#include "SpriteEditor/Library/FSpriteEditor.h"

#include "Application/MApplication.h"
#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/MCommandArguments.h"
#include "Common/Library/FAssetMetaEdits.h"
#include "Common/Library/FAssetPlacement.h"
#include "FileSystem/Library/FPath.h"
#include "Flipbooks/Library/FFlipbooks.h"
#include "Images/Library/FImageFile.h"
#include "Images/Library/FSpriteSheets.h"
#include "MEditor.h"
#include "Properties/PropertiesTypes.h"
#include "Reflection/Library/FReflection.h"
#include "Transactions/MScopedTransaction.h"
#include "UI/Widgets/SUI.h"
#include "World/FWorldAssetTypes.h"

// The smallest side of a box drawn by hand, in pixels; a click alone makes none
static constexpr float SmallestDrawn = 2.0f;

void FSpriteEditor::Read(FSpriteEditorData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Asset);
    Data.Sheet = Entry != nullptr ? FAssetFile::LoadMetaOf(Entry->File).Sprites : FSpriteSheet();
    Data.bChanged = false;
    Data.bReadWaits = false;
    Data.Drag = ESpriteDrag::None;
    Data.Image = nullptr;
    Data.bFindCells = true;
    Data.Selected.RemoveAll([&Data](int32 Index)
    {
        return !Data.Sheet.Pieces.IsValidIndex(Index);
    });
}

TResult<FString> FSpriteEditor::Save(FSpriteEditorData& Data, MEditor& Editor)
{
    // Whole pixels, and no two pieces with one name, so a sprite always finds the one it picked
    Data.bChanged = false;
    for (int32 Index = 0; Index < Data.Sheet.Pieces.Num(); ++Index)
    {
        FSpritePiece& Piece = Data.Sheet.Pieces[Index];
        Piece.Position = FVector2(FMath::Round(FMath::Max(Piece.Position.X, 0.0f)), FMath::Round(FMath::Max(Piece.Position.Y, 0.0f)));
        Piece.Size = FVector2(FMath::Round(FMath::Max(Piece.Size.X, 1.0f)), FMath::Round(FMath::Max(Piece.Size.Y, 1.0f)));
        const FStringView Typed = FStringView(Piece.Name).TrimStartAndEnd();
        Piece.Name = FSpriteSheets::MakeName(Data.Sheet.Pieces, Typed.IsEmpty() ? FStringView("Piece") : Typed, Index);
    }
    const FString Name = GetName(Data, Editor);
    const TResult<void> Saved = FAssetMetaEdits::Change(Editor, Data.Asset, FString::Format("Pieces of {}", Name), [&Data](FAssetMeta& Meta)
    {
        Meta.Sprites = Data.Sheet;
    });
    if (Saved.IsError())
    {
        // What the file says counts, also after a change that failed
        Read(Data, Editor);
        return Saved.GetError();
    }
    return FString::Format("Saved the pieces of {}.", Name);
}

TResult<void> FSpriteEditor::ReadImage(FSpriteEditorData& Data, MEditor& Editor)
{
    if (Data.Image.IsValid())
    {
        return {};
    }
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Asset);
    if (Entry == nullptr)
    {
        return MakeError("The asset is gone.");
    }
    TResult<FImage> Loaded = FImageFile::Load(Entry->File);
    ENGINE_RETURN_IF_ERROR(Loaded);
    Data.Image = MakeShared<FImage>(Loaded.StealValue());
    return {};
}

TResult<FString> FSpriteEditor::CutPicture(FSpriteEditorData& Data, MEditor& Editor)
{
    ENGINE_RETURN_IF_ERROR(ReadImage(Data, Editor));
    TArray<FSpritePiece> Pieces = Data.Cut == static_cast<int32>(ESpriteCut::Shapes) ? FSpriteSheets::CutShapes(*Data.Image)
                                                                                      : FSpriteSheets::CutGrid(*Data.Image, Data.Grid);
    if (Pieces.IsEmpty())
    {
        return MakeError("Nothing to cut: no cell fits on the picture, or the picture is empty.");
    }
    FSpriteSheets::KeepNames(Pieces, Data.Sheet.Pieces, GetName(Data, Editor));
    Data.Sheet.Pieces = MoveTemp(Pieces);
    Data.Selected.Clear();
    Data.bChanged = true;
    return FString();
}

void FSpriteEditor::FindCells(FSpriteEditorData& Data, MEditor& Editor)
{
    Data.bFindCells = false;
    Data.Cells.Clear();
    if (ReadImage(Data, Editor).IsOk())
    {
        Data.Cells = FSpriteSheets::CutGrid(*Data.Image, Data.Grid);
    }
}

FSpritePiece* FSpriteEditor::FindChosen(FSpriteEditorData& Data)
{
    return !Data.Selected.IsEmpty() && Data.Sheet.Pieces.IsValidIndex(Data.Selected.Last()) ? &Data.Sheet.Pieces[Data.Selected.Last()] : nullptr;
}

void FSpriteEditor::Pick(FSpriteEditorData& Data, int32 Index, bool bAdd)
{
    const int32 Place = Data.Selected.Find(Index);
    if (!bAdd)
    {
        Data.Selected.Clear();
    }
    if (bAdd && Place != IndexNone)
    {
        Data.Selected.RemoveAt(Place);
    }
    else if (Index != IndexNone)
    {
        Data.Selected.Add(Index);
    }
}

void FSpriteEditor::PickTo(FSpriteEditorData& Data, int32 Index)
{
    const int32 From = Data.Selected.IsEmpty() ? Index : Data.Selected.Last();
    Data.Selected.Clear();
    for (int32 Place = FMath::Min(From, Index); Place <= FMath::Max(From, Index); ++Place)
    {
        Data.Selected.Add(Place);
    }
}

int32 FSpriteEditor::FindAt(const FSpriteEditorData& Data, FVector2 Pixel)
{
    int32 Best = IndexNone;
    float BestArea = FMath::MaxFloat;
    for (int32 Index = 0; Index < Data.Sheet.Pieces.Num(); ++Index)
    {
        const FSpritePiece& Piece = Data.Sheet.Pieces[Index];
        const FVector2 High = Piece.Position + Piece.Size;
        const float Area = Piece.Size.X * Piece.Size.Y;
        if (Pixel.X >= Piece.Position.X && Pixel.Y >= Piece.Position.Y && Pixel.X < High.X && Pixel.Y < High.Y && Area < BestArea)
        {
            Best = Index;
            BestArea = Area;
        }
    }
    return Best;
}

void FSpriteEditor::Delete(FSpriteEditorData& Data)
{
    TArray<FSpritePiece> Kept;
    for (int32 Index = 0; Index < Data.Sheet.Pieces.Num(); ++Index)
    {
        if (!Data.Selected.Contains(Index))
        {
            Kept.Add(Data.Sheet.Pieces[Index]);
        }
    }
    Data.bChanged |= Kept.Num() != Data.Sheet.Pieces.Num();
    Data.Sheet.Pieces = MoveTemp(Kept);
    Data.Selected.Clear();
}

void FSpriteEditor::SetPivot(FSpriteEditorData& Data, FVector2 Pivot)
{
    for (const int32 Index : Data.Selected)
    {
        Data.Sheet.Pieces[Index].Pivot = Pivot;
        Data.bChanged = true;
    }
}

void FSpriteEditor::StartDrag(FSpriteEditorData& Data, MEditor& Editor, ESpriteDrag Drag, FVector2 Pixel)
{
    Data.Drag = Drag;
    Data.DragStart = FVector2(FMath::Floor(Pixel.X), FMath::Floor(Pixel.Y));
    if (Drag == ESpriteDrag::Draw)
    {
        FSpritePiece Piece;
        Piece.Name = FSpriteSheets::MakeName(Data.Sheet.Pieces, FString::Format("{}_{}", GetName(Data, Editor), Data.Sheet.Pieces.Num()));
        Piece.Position = Data.DragStart;
        Pick(Data, Data.Sheet.Pieces.Add(MoveTemp(Piece)), false);
    }
    if (const FSpritePiece* const Chosen = FindChosen(Data))
    {
        Data.Before = *Chosen;
    }
}

void FSpriteEditor::DragTo(FSpriteEditorData& Data, FVector2 Pixel, FVector2 PictureSize)
{
    FSpritePiece* const Chosen = FindChosen(Data);
    if (Chosen == nullptr || Data.Drag == ESpriteDrag::None)
    {
        return;
    }
    const FVector2 End = FVector2(FMath::Clamp(FMath::Round(Pixel.X), 0.0f, PictureSize.X), FMath::Clamp(FMath::Round(Pixel.Y), 0.0f, PictureSize.Y));
    const FVector2 Moved = FVector2(FMath::Floor(Pixel.X), FMath::Floor(Pixel.Y)) - Data.DragStart;
    const FSpritePiece Last = *Chosen;
    if (Data.Drag == ESpriteDrag::Draw)
    {
        Chosen->Position = FVector2(FMath::Min(Data.DragStart.X, End.X), FMath::Min(Data.DragStart.Y, End.Y));
        Chosen->Size = FVector2(FMath::Abs(End.X - Data.DragStart.X), FMath::Abs(End.Y - Data.DragStart.Y));
    }
    else if (Moved == FVector2::Zero())
    {
        // In the pixel that it pressed the mouse only clicks, which leaves the piece as it was
        Chosen->Position = Data.Before.Position;
        Chosen->Size = Data.Before.Size;
    }
    else if (Data.Drag == ESpriteDrag::Move)
    {
        const FVector2 Place = Data.Before.Position + Moved;
        Chosen->Position = FVector2(FMath::Clamp(Place.X, 0.0f, FMath::Max(PictureSize.X - Chosen->Size.X, 0.0f)),
            FMath::Clamp(Place.Y, 0.0f, FMath::Max(PictureSize.Y - Chosen->Size.Y, 0.0f)));
    }
    else
    {
        Chosen->Size = FVector2(FMath::Max(End.X - Chosen->Position.X, 1.0f), FMath::Max(End.Y - Chosen->Position.Y, 1.0f));
    }
    Data.bChanged |= Last.Position != Chosen->Position || Last.Size != Chosen->Size;
}

void FSpriteEditor::EndDrag(FSpriteEditorData& Data)
{
    const FSpritePiece* const Chosen = FindChosen(Data);
    if (Data.Drag == ESpriteDrag::Draw && Chosen != nullptr && (Chosen->Size.X < SmallestDrawn || Chosen->Size.Y < SmallestDrawn))
    {
        Data.Sheet.Pieces.RemoveAt(Data.Selected.Last());
        Data.Selected.Clear();
        Data.bChanged = false;
    }
    Data.Drag = ESpriteDrag::None;
}

TArray<FPropertyTableRow> FSpriteEditor::GetRows(FSpriteEditorData& Data)
{
    TArray<FPropertyTableRow> Rows;
    for (int32 Index = 0; Index < Data.Sheet.Pieces.Num(); ++Index)
    {
        FPropertyTableRow& Row = Rows.Emplace();
        Row.Name = Data.Sheet.Pieces[Index].Name;
        Row.Icon = EUIIcon::Image;
        Row.Color = SUI::GetStyle().Colors.TextMuted;
        Row.Struct = &FReflection::GetStruct<FSpritePiece>();
        Row.Object = &Data.Sheet.Pieces[Index];
        Row.bSelected = Data.Selected.Contains(Index);
    }
    return Rows;
}

TResult<FString> FSpriteEditor::MakeFlipbook(const FSpriteEditorData& Data, MEditor& Editor)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Registry.FindAsset(Data.Asset);
    if (Entry == nullptr || Data.Selected.IsEmpty())
    {
        return FString();
    }
    FFlipbook Flipbook;
    Flipbook.Texture = Data.Asset;
    for (const int32 Index : GetOrder(Data))
    {
        Flipbook.Frames.Emplace().Piece = Data.Sheet.Pieces[Index].Name;
    }
    MCommandArguments Arguments;
    Arguments.SetArgument("name", DropNumber(Flipbook.Frames[0].Piece));
    Arguments.SetArgument("type", FWorldAssetTypes::Flipbook.GetText());
    Arguments.SetArgument("text", FFlipbooks::Write(Flipbook));
    if (MAssetRegistry::CheckCanChange(*Entry).IsOk())
    {
        Arguments.SetArgument("folder", FPath::GetDirectory(Registry.GetDisplayPath(*Entry)));
    }
    const TOptional<FCommandResult> Made = Editor.RunCommand("asset.create", Arguments);
    if (!Made.IsSet())
    {
        return FString();
    }
    (void)Editor.RunCommand("asset.open", MCommandArguments().SetArgument("asset", FAssetId(Made->Asset).ToString()));
    return Made->Message;
}

void FSpriteEditor::PlaceInScene(const FSpriteEditorData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Asset);
    if (Entry == nullptr || Data.Selected.IsEmpty())
    {
        return;
    }
    const MScopedTransaction Transaction(Editor.GetTransactions(), "Place Sprites", EChangeSource::Editor);
    for (const int32 Index : GetOrder(Data))
    {
        FAssetPlacement::PlacePiece(Editor, *Entry, Data.Sheet.Pieces[Index].Name, Editor.GetViewCenter());
    }
}

FString FSpriteEditor::GetName(const FSpriteEditorData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Asset);
    return Entry != nullptr ? MAssetRegistry::GetDisplayName(*Entry) : FString("Piece");
}

TArray<int32> FSpriteEditor::GetOrder(const FSpriteEditorData& Data)
{
    TArray<int32> Order = Data.Selected;
    Order.Sort([](int32 Left, int32 Right)
    {
        return Left < Right;
    });
    return Order;
}

FString FSpriteEditor::DropNumber(FStringView Name)
{
    int32 Length = Name.Len();
    while (Length > 0 && Name[Length - 1] >= '0' && Name[Length - 1] <= '9')
    {
        --Length;
    }
    while (Length > 0 && (Name[Length - 1] == '_' || Name[Length - 1] == ' '))
    {
        --Length;
    }
    return FString(Length > 0 ? Name.Left(Length) : Name);
}
