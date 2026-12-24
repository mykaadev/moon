#include "SetEditor/MAnimationSetEditor.h"

#include "AnimationSets/Library/FAnimationSets.h"
#include "AssetEditors/UI/SAssetFields.h"
#include "EditorContext/MEditorContext.h"
#include "Properties/PropertiesTypes.h"
#include "Reflection/Library/FReflection.h"
#include "SetEditor/Library/FSetEditor.h"
#include "SetEditor/UI/SSetEditor.h"
#include "UI/Widgets/SUI.h"

MAnimationSetEditor::MAnimationSetEditor(MEditorContext& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
    FSetEditor::Read(Data, Editor);
}

void MAnimationSetEditor::Read()
{
    FSetEditor::Read(Data, Editor);
}

TResult<FString> MAnimationSetEditor::Save()
{
    return FSetEditor::Save(Data, Editor);
}

TResult<FString> MAnimationSetEditor::Play()
{
    Data.Time = 0.0f;
    Data.bPlaying = true;
    return FString::Format("Plays {}.", Data.Choice.Sequence);
}

TResult<void> MAnimationSetEditor::Select(FStringView Name)
{
    FSetEditor::Update(Data, Editor);
    if (FAnimationSets::FindSequence(Data.Merged, Name) == nullptr)
    {
        return MakeError("The set has no sequence named \"{}\".", Name);
    }
    FSetChoice Choice;
    Choice.Sequence = FString(Name);
    Data.Next = MoveTemp(Choice);
    return {};
}

void MAnimationSetEditor::DrawView(FVector2 Size)
{
    FSetEditor::Update(Data, Editor);
    SSetEditor::Draw(Data, Editor, Size);
}

void MAnimationSetEditor::DrawFields(SAssetFields& Fields)
{
    if (!Data.Problem.IsEmpty())
    {
        return;
    }
    const FPropertyGridContext Context = Editor.MakeGridContext();
    if (Data.Choice.Part == ESetPart::Notify)
    {
        if (FSequenceNotify* const Notify = FSetEditor::FindOwnNotify(Data))
        {
            if (Fields.Draw("Notify", FReflection::GetStruct<FSequenceNotify>(), Notify, Context))
            {
                FSetEditor::MarkChanged(Data);
            }
        }
        else
        {
            SUI::TextWrapped("The notify comes from the base. Move it, or add another one, to change the notifies in this set.", EUITone::Muted);
        }
    }
    if (Data.Choice.Part == ESetPart::Picture)
    {
        DrawPicture(Fields, Context);
    }
    if (FAnimationSequence* const Own = FSetEditor::FindOwn(Data))
    {
        if (Fields.Draw("Sequence", FReflection::GetStruct<FAnimationSequence>(), Own, Context))
        {
            Data.Choice.Sequence = Own->Name;
            FSetEditor::MarkChanged(Data);
        }
    }
    else if (FSetEditor::FindShown(Data) != nullptr)
    {
        SUI::TextWrapped("The sequence comes from the base.", EUITone::Muted);
        if (SUI::Button("Change in This Set"))
        {
            (void)FSetEditor::MakeOwn(Data, false);
        }
        SUI::Tooltip("Change in This Set\nThe pictures and notifies stay as in the base until you put others here.");
    }
    const TArray<FString> Before = Data.Set.Layers;
    if (Fields.Draw("Animation Set", FReflection::GetStruct<FAnimationSet>(), &Data.Set, Context))
    {
        if (Before != Data.Set.Layers)
        {
            FSetEditor::FollowLayers(Data, Before);
        }
        FSetEditor::MarkChanged(Data);
    }
}

void MAnimationSetEditor::DrawPicture(SAssetFields& Fields, const FPropertyGridContext& Context)
{
    FSequencePicture* const Own = FSetEditor::FindOwnPicture(Data, Data.Choice.Layer, Data.Choice.Direction);
    if (Own == nullptr)
    {
        Data.NewPicture = FSequencePicture();
    }
    if (!Fields.Draw("Picture", FReflection::GetStruct<FSequencePicture>(), Own != nullptr ? Own : &Data.NewPicture, Context))
    {
        return;
    }
    if (Own != nullptr)
    {
        FSetEditor::MarkChanged(Data);
    }
    else if (Data.NewPicture.Flipbook.IsValid())
    {
        FSetEditor::SetFlipbook(Data, Data.Choice.Layer, Data.Choice.Direction, Data.NewPicture.Flipbook);
    }
}
