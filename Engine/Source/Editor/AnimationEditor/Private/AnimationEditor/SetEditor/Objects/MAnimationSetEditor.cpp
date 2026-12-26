#include "AnimationEditor/SetEditor/Objects/MAnimationSetEditor.h"

#include "Animation/AnimationSets/Libraries/LAnimationSetsLibrary.h"
#include "AnimationEditor/SetEditor/Libraries/LSetEditorLibrary.h"
#include "AnimationEditor/SetEditor/Widgets/WSetEditorWidget.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "EditorFramework/AssetEditors/Widgets/WAssetFieldsWidget.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "UI/Libraries/LUILibrary.h"

MAnimationSetEditor::MAnimationSetEditor(IEditorContext& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
    LSetEditorLibrary::Read(Data, Editor);
}

void MAnimationSetEditor::Read()
{
    LSetEditorLibrary::Read(Data, Editor);
}

TResult<FString> MAnimationSetEditor::Save()
{
    return LSetEditorLibrary::Save(Data, Editor);
}

TResult<FString> MAnimationSetEditor::Play()
{
    Data.Time = 0.0f;
    Data.bPlaying = true;
    return FString::Format("Plays {}.", Data.Choice.Sequence);
}

TResult<void> MAnimationSetEditor::Select(FStringView Name)
{
    LSetEditorLibrary::Update(Data, Editor);
    if (LAnimationSetsLibrary::FindSequence(Data.Merged, Name) == nullptr)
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
    LSetEditorLibrary::Update(Data, Editor);
    WSetEditorWidget::Draw(Data, Editor, Size);
}

void MAnimationSetEditor::DrawFields(WAssetFieldsWidget& Fields)
{
    if (!Data.Problem.IsEmpty())
    {
        return;
    }
    // A set shows only what works on its character: clips for a model, and directions and layers for pictures
    const bool bModel = LSetEditorLibrary::IsModel(Data);
    FPropertyGridContext Context = Editor.MakeGridContext();
    Context.WholeStruct = &LReflectionLibrary::GetStruct<FAnimationSet>();
    Context.Whole = &Data.Merged;
    FPropertyGridContext OfSequence = Context;
    OfSequence.HiddenProperties = bModel ? TArray<FStringView>{"Directions", "FirstAngle"} : TArray<FStringView>{"Clip", "Model"};
    FPropertyGridContext OfSet = Context;
    if (bModel)
    {
        OfSet.HiddenProperties = {"Layers"};
    }
    if (Data.Choice.Part == ESetPart::Notify)
    {
        if (FSequenceNotify* const Notify = LSetEditorLibrary::FindOwnNotify(Data))
        {
            if (Fields.Draw("Notify", LReflectionLibrary::GetStruct<FSequenceNotify>(), Notify, Context))
            {
                LSetEditorLibrary::MarkChanged(Data);
            }
        }
        else
        {
            LUILibrary::TextWrapped("The notify comes from the base. Move it, or add another one, to change the notifies in this set.", EUITone::Muted);
        }
    }
    if (Data.Choice.Part == ESetPart::Picture && !bModel)
    {
        DrawPicture(Fields, Context);
    }
    if (FAnimationSequence* const Own = LSetEditorLibrary::FindOwn(Data))
    {
        if (Fields.Draw("Sequence", LReflectionLibrary::GetStruct<FAnimationSequence>(), Own, OfSequence))
        {
            Data.Choice.Sequence = Own->Name;
            LSetEditorLibrary::MarkChanged(Data);
        }
    }
    else if (LSetEditorLibrary::FindShown(Data) != nullptr)
    {
        LUILibrary::TextWrapped("The sequence comes from the base.", EUITone::Muted);
        if (LUILibrary::Button("Change in This Set"))
        {
            (void)LSetEditorLibrary::MakeOwn(Data, false);
        }
        LUILibrary::Tooltip(bModel ? "Change in This Set\nThe notifies stay as in the base until you put others here." : "Change in This Set\nThe pictures and notifies stay as in the base until you put others here.");
    }
    const TArray<FString> Before = Data.Set.Layers;
    if (Fields.Draw("Animation Set", LReflectionLibrary::GetStruct<FAnimationSet>(), &Data.Set, OfSet))
    {
        if (Before != Data.Set.Layers)
        {
            LSetEditorLibrary::FollowLayers(Data, Before);
        }
        LSetEditorLibrary::MarkChanged(Data);
    }
}

void MAnimationSetEditor::Render(MRenderer& Renderer)
{
    if (Data.Scene.IsValid())
    {
        Data.Scene->Render(Renderer);
    }
}

void MAnimationSetEditor::DrawPicture(WAssetFieldsWidget& Fields, const FPropertyGridContext& Context)
{
    FSequencePicture* const Own = LSetEditorLibrary::FindOwnPicture(Data, Data.Choice.Layer, Data.Choice.Direction);
    if (Own == nullptr)
    {
        Data.NewPicture = FSequencePicture();
    }
    if (!Fields.Draw("Picture", LReflectionLibrary::GetStruct<FSequencePicture>(), Own != nullptr ? Own : &Data.NewPicture, Context))
    {
        return;
    }
    if (Own != nullptr)
    {
        LSetEditorLibrary::MarkChanged(Data);
    }
    else if (Data.NewPicture.Flipbook.IsValid())
    {
        LSetEditorLibrary::SetFlipbook(Data, Data.Choice.Layer, Data.Choice.Direction, Data.NewPicture.Flipbook);
    }
}
