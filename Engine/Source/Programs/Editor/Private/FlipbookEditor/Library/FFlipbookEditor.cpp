#include "FlipbookEditor/Library/FFlipbookEditor.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Common/Library/FEditorFields.h"
#include "Flipbooks/Library/FFlipbooks.h"
#include "MEditor.h"
#include "Sprites/MSpriteSheets.h"
#include "Toml/FTomlNode.h"
#include "Transactions/Library/FFileEdits.h"
#include "World/FWorldAssetTypes.h"

// The speeds of the buttons
static constexpr float Speeds[] = {0.5f, 1.0f, 2.0f};

void FFlipbookEditor::Read(FFlipbookEditorData& Data, MEditor& Editor)
{
    Data.bChanged = false;
    const TResult<FString> Text = Editor.GetApplication().GetSubsystem<MAssetRegistry>().LoadText(Data.Asset, FWorldAssetTypes::Flipbook);
    TResult<FFlipbook> Read = Text.IsOk() ? FFlipbooks::Parse(*Text, "The file") : TResult<FFlipbook>(Text.GetError());
    Data.Problem = Read.IsOk() ? FString() : Read.GetError().Message;
    Data.Flipbook = Read.IsOk() ? Read.StealValue() : FFlipbook();
    Data.Selected = FMath::Min(Data.Selected, Data.Flipbook.Frames.Num() - 1);
}

TResult<FString> FFlipbookEditor::Save(FFlipbookEditorData& Data, MEditor& Editor)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Registry.FindAsset(Data.Asset);
    if (Entry == nullptr)
    {
        return MakeError("The asset is gone.");
    }
    const FString Name = MAssetRegistry::GetDisplayName(*Entry);
    const TResult<FString> Before = Registry.LoadText(Data.Asset, FWorldAssetTypes::Flipbook);
    TResult<void> Written = MAssetRegistry::CheckCanChange(*Entry);
    if (Written.IsOk() && Before.IsOk())
    {
        Written = FFileEdits::Change(Editor.GetTransactions(), FString::Format("Change {}", Name), EChangeSource::Editor, Entry->SourcePath,
            FFlipbooks::Write(Data.Flipbook, FTomlNode::ReadComment(*Before)));
    }

    // What the file says counts, also after a change that failed
    Read(Data, Editor);
    ENGINE_RETURN_IF_ERROR(Before);
    ENGINE_RETURN_IF_ERROR(Written);
    return FString::Format("Saved {}.", Name);
}

void FFlipbookEditor::Update(FFlipbookEditorData& Data, MEditor& Editor)
{
    const double Clock = Editor.GetApplication().GetRunSeconds();
    const float Passed = FMath::Min(static_cast<float>(Clock - Data.ClockBefore), 0.1f);
    Data.ClockBefore = Clock;
    if (!Data.bPlaying)
    {
        return;
    }
    Data.Time += Passed * Speeds[Data.Speed];
    if (!Data.Flipbook.bLoop && GetStep(Data) >= FFlipbooks::GetStepCount(Data.Flipbook))
    {
        StepBy(Data, FFlipbooks::GetStepCount(Data.Flipbook) - 1 - GetStep(Data));
    }
}

int32 FFlipbookEditor::GetStep(const FFlipbookEditorData& Data)
{
    return FFlipbooks::GetStepAt(Data.Flipbook, Data.Time);
}

void FFlipbookEditor::TogglePlay(FFlipbookEditorData& Data)
{
    Data.bPlaying = !Data.bPlaying;
    if (Data.bPlaying && !Data.Flipbook.bLoop && GetStep(Data) >= FFlipbooks::GetStepCount(Data.Flipbook) - 1)
    {
        Data.Time = 0.0f;
    }
}

void FFlipbookEditor::StepBy(FFlipbookEditorData& Data, int32 By)
{
    // In the middle of the step, so rounding never shows the one before
    const int32 Count = FMath::Max(FFlipbooks::GetStepCount(Data.Flipbook), 1);
    const int32 Step = ((GetStep(Data) + By) % Count + Count) % Count;
    Data.bPlaying = false;
    Data.Time = (static_cast<float>(Step) + 0.5f) / Data.Flipbook.FramesPerSecond;
}

void FFlipbookEditor::GoTo(FFlipbookEditorData& Data, int32 Place)
{
    for (int32 Step = 0; Step < FFlipbooks::GetStepCount(Data.Flipbook); ++Step)
    {
        if (FFlipbooks::GetPlaceAtStep(Data.Flipbook, Step) == Place)
        {
            StepBy(Data, Step - GetStep(Data));
            return;
        }
    }
}

void FFlipbookEditor::ShowChosen(FFlipbookEditorData& Data)
{
    if (Data.bPlaying)
    {
        return;
    }
    int32 Place = 0;
    for (int32 Index = 0; Index < Data.Selected; ++Index)
    {
        Place += FMath::Max(Data.Flipbook.Frames[Index].Length, 1);
    }
    GoTo(Data, Place);
}

FFlipbookFrame* FFlipbookEditor::FindChosen(FFlipbookEditorData& Data)
{
    return Data.Flipbook.Frames.IsValidIndex(Data.Selected) ? &Data.Flipbook.Frames[Data.Selected] : nullptr;
}

void FFlipbookEditor::Move(FFlipbookEditorData& Data, int32 By)
{
    const int32 To = Data.Selected + By;
    if (FindChosen(Data) == nullptr || !Data.Flipbook.Frames.IsValidIndex(To))
    {
        return;
    }
    FFlipbookFrame Moved = Data.Flipbook.Frames[Data.Selected];
    Data.Flipbook.Frames.RemoveAt(Data.Selected);
    Data.Flipbook.Frames.Insert(MoveTemp(Moved), To);
    Data.Selected = To;
    Data.bChanged = true;
    ShowChosen(Data);
}

void FFlipbookEditor::Duplicate(FFlipbookEditorData& Data)
{
    if (const FFlipbookFrame* const Chosen = FindChosen(Data))
    {
        const FFlipbookFrame Copy = *Chosen;
        ++Data.Selected;
        Data.Flipbook.Frames.Insert(Copy, Data.Selected);
        Data.bChanged = true;
        ShowChosen(Data);
    }
}

void FFlipbookEditor::Delete(FFlipbookEditorData& Data)
{
    if (FindChosen(Data) != nullptr)
    {
        Data.Flipbook.Frames.RemoveAt(Data.Selected);
        Data.Selected = FMath::Min(Data.Selected, Data.Flipbook.Frames.Num() - 1);
        Data.bChanged = true;
        ShowChosen(Data);
    }
}

TArray<FMenuItem> FFlipbookEditor::BuildAddMenu(const FFlipbookEditorData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    if (!Data.Flipbook.Texture.IsValid())
    {
        Items.Add(FMenus::Note("Choose a texture on the right first."));
        return Items;
    }
    const TArray<FString> Names = FEditorFields::GetPieceNames(Editor.GetApplication().GetSubsystem<MSpriteSheets>(), Data.Flipbook.Texture);
    if (Names.IsEmpty())
    {
        Items.Add(FMenus::Note("The texture is not cut into pieces yet. Open it to cut it."));
        return Items;
    }
    Items.Add(FMenus::Action(FString::Format("All {} Pieces", Names.Num()), 0));
    Items.Add(FMenus::Section("One piece"));
    for (const FString& Name : Names)
    {
        Items.Add(FMenus::Action(Name, 0, false, true, Name));
    }
    return Items;
}

void FFlipbookEditor::AddFrames(FFlipbookEditorData& Data, MEditor& Editor, const FMenuItem& Item)
{
    TArray<FString> Names;
    if (Item.Value.IsEmpty())
    {
        Names = FEditorFields::GetPieceNames(Editor.GetApplication().GetSubsystem<MSpriteSheets>(), Data.Flipbook.Texture);
    }
    else
    {
        Names.Add(Item.Value);
    }
    for (const FString& Name : Names)
    {
        FFlipbookFrame Frame;
        Frame.Piece = Name;
        Data.Selected = FindChosen(Data) != nullptr ? Data.Selected + 1 : Data.Flipbook.Frames.Num();
        Data.Flipbook.Frames.Insert(MoveTemp(Frame), Data.Selected);
        Data.bChanged = true;
    }
    ShowChosen(Data);
}

const FSpritePiece* FFlipbookEditor::FindPiece(const FFlipbookEditorData& Data, MEditor& Editor, int32 Index)
{
    return Data.Flipbook.Frames.IsValidIndex(Index)
        ? Editor.GetApplication().GetSubsystem<MSpriteSheets>().FindPiece(Data.Flipbook.Texture, Data.Flipbook.Frames[Index].Piece)
        : nullptr;
}

FString FFlipbookEditor::FindWarning(const FFlipbookEditorData& Data, MEditor& Editor)
{
    const FSpritePiece* First = nullptr;
    for (int32 Index = 0; Index < Data.Flipbook.Frames.Num(); ++Index)
    {
        const FSpritePiece* const Piece = FindPiece(Data, Editor, Index);
        if (Piece == nullptr)
        {
            return FString::Format("Frame {} shows nothing: the texture has no piece named \"{}\".", Index + 1, Data.Flipbook.Frames[Index].Piece);
        }
        First = First != nullptr ? First : Piece;
        if (Piece->Size != First->Size)
        {
            return FString("The pieces differ in size, so they stretch on a sprite. Cut the texture with a grid.");
        }
    }
    return FString();
}
