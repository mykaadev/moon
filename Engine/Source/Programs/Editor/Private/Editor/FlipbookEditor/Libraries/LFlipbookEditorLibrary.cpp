#include "Editor/FlipbookEditor/Libraries/LFlipbookEditorLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Transactions/Libraries/LFileEditsLibrary.h"
#include "Core/Toml/Types/FTomlNode.h"
#include "Editor/Common/Libraries/LEditorFieldsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "World/Flipbooks/Libraries/LFlipbooksLibrary.h"
#include "World/Sprites/Subsystems/SSpriteSheetsSubsystem.h"
#include "World/Types/FWorldAssetTypes.h"

// The speeds of the buttons
static constexpr float Speeds[] = {0.5f, 1.0f, 2.0f};

void LFlipbookEditorLibrary::Read(FFlipbookEditorData& Data, MEditor& Editor)
{
    Data.bChanged = false;
    const TResult<FString> Text = Editor.GetApplication().GetSubsystem<MAssetRegistry>().LoadText(Data.Asset, FWorldAssetTypes::Flipbook);
    TResult<FFlipbook> Read = Text.IsOk() ? LFlipbooksLibrary::Parse(*Text, "The file") : TResult<FFlipbook>(Text.GetError());
    Data.Problem = Read.IsOk() ? FString() : Read.GetError().Message;
    Data.Flipbook = Read.IsOk() ? Read.StealValue() : FFlipbook();
    Data.Selected = LMathLibrary::Min(Data.Selected, Data.Flipbook.Frames.Num() - 1);
}

TResult<FString> LFlipbookEditorLibrary::Save(FFlipbookEditorData& Data, MEditor& Editor)
{
    MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TResult<FString> Saved = LFileEditsLibrary::ChangeAsset(
        Editor.GetTransactions(), Registry, "", Data.Asset, FWorldAssetTypes::Flipbook, [&Data](const FString& Before)
    {
        return LFlipbooksLibrary::Write(Data.Flipbook, FTomlNode::ReadComment(Before));
    });

    // What the file says counts, also after a change that failed
    Read(Data, Editor);
    return Saved;
}

void LFlipbookEditorLibrary::Update(FFlipbookEditorData& Data, MEditor& Editor)
{
    const double Clock = Editor.GetApplication().GetRunSeconds();
    const float Passed = LMathLibrary::Min(static_cast<float>(Clock - Data.ClockBefore), 0.1f);
    Data.ClockBefore = Clock;
    if (!Data.bPlaying)
    {
        return;
    }
    Data.Time += Passed * Speeds[Data.Speed];
    if (!Data.Flipbook.bLoop && GetStep(Data) >= LFlipbooksLibrary::GetStepCount(Data.Flipbook))
    {
        StepBy(Data, LFlipbooksLibrary::GetStepCount(Data.Flipbook) - 1 - GetStep(Data));
    }
}

int32 LFlipbookEditorLibrary::GetStep(const FFlipbookEditorData& Data)
{
    return LFlipbooksLibrary::GetStepAt(Data.Flipbook, Data.Time);
}

void LFlipbookEditorLibrary::TogglePlay(FFlipbookEditorData& Data)
{
    Data.bPlaying = !Data.bPlaying;
    if (Data.bPlaying && !Data.Flipbook.bLoop && GetStep(Data) >= LFlipbooksLibrary::GetStepCount(Data.Flipbook) - 1)
    {
        Data.Time = 0.0f;
    }
}

void LFlipbookEditorLibrary::StepBy(FFlipbookEditorData& Data, int32 By)
{
    // In the middle of the step, so rounding never shows the one before
    const int32 Count = LMathLibrary::Max(LFlipbooksLibrary::GetStepCount(Data.Flipbook), 1);
    const int32 Step = ((GetStep(Data) + By) % Count + Count) % Count;
    Data.bPlaying = false;
    Data.Time = (static_cast<float>(Step) + 0.5f) / Data.Flipbook.FramesPerSecond;
}

void LFlipbookEditorLibrary::GoTo(FFlipbookEditorData& Data, int32 Place)
{
    for (int32 Step = 0; Step < LFlipbooksLibrary::GetStepCount(Data.Flipbook); ++Step)
    {
        if (LFlipbooksLibrary::GetPlaceAtStep(Data.Flipbook, Step) == Place)
        {
            StepBy(Data, Step - GetStep(Data));
            return;
        }
    }
}

void LFlipbookEditorLibrary::ShowChosen(FFlipbookEditorData& Data)
{
    if (Data.bPlaying)
    {
        return;
    }
    int32 Place = 0;
    for (int32 Index = 0; Index < Data.Selected; ++Index)
    {
        Place += LMathLibrary::Max(Data.Flipbook.Frames[Index].Length, 1);
    }
    GoTo(Data, Place);
}

FFlipbookFrame* LFlipbookEditorLibrary::FindChosen(FFlipbookEditorData& Data)
{
    return Data.Flipbook.Frames.IsValidIndex(Data.Selected) ? &Data.Flipbook.Frames[Data.Selected] : nullptr;
}

void LFlipbookEditorLibrary::Move(FFlipbookEditorData& Data, int32 By)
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

void LFlipbookEditorLibrary::Duplicate(FFlipbookEditorData& Data)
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

void LFlipbookEditorLibrary::Delete(FFlipbookEditorData& Data)
{
    if (FindChosen(Data) != nullptr)
    {
        Data.Flipbook.Frames.RemoveAt(Data.Selected);
        Data.Selected = LMathLibrary::Min(Data.Selected, Data.Flipbook.Frames.Num() - 1);
        Data.bChanged = true;
        ShowChosen(Data);
    }
}

TArray<FMenuItem> LFlipbookEditorLibrary::BuildAddMenu(const FFlipbookEditorData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    if (!Data.Flipbook.Texture.IsValid())
    {
        Items.Add(LMenusLibrary::Note("Choose a texture on the right first."));
        return Items;
    }
    const TArray<FString> Names = LEditorFieldsLibrary::GetPieceNames(Editor.GetApplication().GetSubsystem<SSpriteSheetsSubsystem>(), Data.Flipbook.Texture);
    if (Names.IsEmpty())
    {
        Items.Add(LMenusLibrary::Note("The texture is not cut into pieces yet. Open it to cut it."));
        return Items;
    }
    Items.Add(LMenusLibrary::Action(FString::Format("All {} Pieces", Names.Num()), 0));
    Items.Add(LMenusLibrary::Section("One piece"));
    for (const FString& Name : Names)
    {
        Items.Add(LMenusLibrary::Action(Name, 0, false, true, Name));
    }
    return Items;
}

void LFlipbookEditorLibrary::AddFrames(FFlipbookEditorData& Data, MEditor& Editor, const FMenuItem& Item)
{
    TArray<FString> Names;
    if (Item.Value.IsEmpty())
    {
        Names = LEditorFieldsLibrary::GetPieceNames(Editor.GetApplication().GetSubsystem<SSpriteSheetsSubsystem>(), Data.Flipbook.Texture);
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

const FSpritePiece* LFlipbookEditorLibrary::FindPiece(const FFlipbookEditorData& Data, MEditor& Editor, int32 Index)
{
    return Data.Flipbook.Frames.IsValidIndex(Index)
        ? Editor.GetApplication().GetSubsystem<SSpriteSheetsSubsystem>().FindPiece(Data.Flipbook.Texture, Data.Flipbook.Frames[Index].Piece)
        : nullptr;
}

FString LFlipbookEditorLibrary::FindWarning(const FFlipbookEditorData& Data, MEditor& Editor)
{
    for (int32 Index = 0; Index < Data.Flipbook.Frames.Num(); ++Index)
    {
        if (FindPiece(Data, Editor, Index) == nullptr)
        {
            return FString::Format("Frame {} shows nothing: the texture has no piece named \"{}\".", Index + 1, Data.Flipbook.Frames[Index].Piece);
        }
    }
    return FString();
}
