#include "SetEditor/Library/FSetEditor.h"

#include "AnimationSets/AnimationNotifies.h"
#include "AnimationSets/Library/FAnimationSets.h"
#include "AnimationSets/MAnimationSets.h"
#include "Animators/Components/AnimatorComponents.h"
#include "Animators/MAnimators.h"
#include "Application/MApplication.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/MCommandArguments.h"
#include "Components/Data/Components.h"
#include "DataFiles/Library/FDataFiles.h"
#include "EditorContext/MEditorContext.h"
#include "Menus/Library/FMenus.h"
#include "Meshes/Library/FMeshPoses.h"
#include "Models/Library/FModelSets.h"
#include "Poses/Data/FSequenceClip.h"
#include "Poses/Library/FPoseSteps.h"
#include "Properties/PropertiesTypes.h"
#include "Reflection/Library/FReflection.h"
#include "Transactions/Library/FFileEdits.h"
#include "World/FWorldAssetTypes.h"

// The type of the files, as the module Animation registers it
static constexpr FName SetType = FName("AnimationSet");

// How long a step of the arrow keys is for a clip, which has no frames of its own, in seconds
static constexpr float ClipStep = 1.0f / 30.0f;

// The speeds of the buttons
static constexpr float Speeds[] = {0.25f, 1.0f, 2.0f};

void FSetEditor::Read(FSetEditorData& Data, MEditorContext& Editor)
{
    const TResult<FString> Text = Editor.GetApplication().GetSubsystem<MAssetRegistry>().LoadText(Data.Asset, SetType);
    FAnimationSet Set;
    const TResult<void> Read = Text.IsOk() ? FDataFiles::Read(FReflection::GetStruct<FAnimationSet>(), &Set, *Text, "The file") : TResult<void>(Text.GetError());
    Data.Problem = Read.IsOk() ? FString() : Read.GetError().Message;
    Data.Set = MoveTemp(Set);
    Data.bChanged = false;
    Data.bStale = true;
}

TResult<FString> FSetEditor::Save(FSetEditorData& Data, MEditorContext& Editor)
{
    MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TResult<FString> Saved = FFileEdits::ChangeAsset(Editor.GetTransactions(), Registry, "", Data.Asset, SetType, [&Data](const FString& Before) -> TResult<FString>
    {
        return FDataFiles::Write(FReflection::GetStruct<FAnimationSet>(), &Data.Set, Before);
    });

    // What the file says counts, also after a change that failed
    Read(Data, Editor);
    return Saved;
}

void FSetEditor::Update(FSetEditorData& Data, MEditorContext& Editor)
{
    MAnimationSets& Sets = GetSets(Editor);
    if (Data.Next.IsSet())
    {
        if (Data.Next->Sequence != Data.Choice.Sequence)
        {
            Data.Time = 0.0f;
        }
        Data.Choice = Data.Next.GetValue();
        Data.Next.Reset();
    }
    if (Data.bStale || Data.SeenForgets != Sets.GetForgetCount())
    {
        const FAnimationSet* const Base = Data.Set.Base.IsValid() && Data.Set.Base != Data.Asset ? Sets.FindSet(Data.Set.Base) : nullptr;
        Data.Merged = Base != nullptr ? FAnimationSets::Merge(*Base, Data.Set) : Data.Set;
        Data.bStale = false;
        Data.SeenForgets = Sets.GetForgetCount();
    }
    if (FindShown(Data) == nullptr)
    {
        Data.Choice = FSetChoice();
        Data.Choice.Sequence = Data.Merged.Sequences.IsEmpty() ? FString() : Data.Merged.Sequences[0].Name;
    }
    if (const FAnimationSequence* const Shown = FindShown(Data))
    {
        Data.Choice.Direction = FMath::Clamp(Data.Choice.Direction, 0, FMath::Max(Shown->Directions, 1) - 1);
        if (Data.Choice.Part == ESetPart::Notify && !Shown->Notifies.IsValidIndex(Data.Choice.Notify))
        {
            Data.Choice.Part = ESetPart::Sequence;
        }
    }

    const double Clock = Editor.GetApplication().GetRunSeconds();
    const float Passed = FMath::Min(static_cast<float>(Clock - Data.ClockBefore), 0.1f);
    Data.ClockBefore = Clock;
    PlayOn(Data, Editor, Passed);
    PoseModel(Data, Editor);
}

void FSetEditor::PlayOn(FSetEditorData& Data, MEditorContext& Editor, float Passed)
{
    const FAnimationSequence* const Shown = FindShown(Data);
    if (!Data.bPlaying || Shown == nullptr)
    {
        return;
    }
    const float Length = GetLength(Data, Editor);
    Data.Time += Passed * Speeds[Data.Speed];
    if (Shown->bLoop)
    {
        Data.Time -= FMath::Floor(Data.Time / Length) * Length;
    }
    else if (Data.Time >= Length)
    {
        // It waits a moment on its last frame, and then shows itself again
        Data.Time = Data.Time > Length + 0.6f ? 0.0f : Data.Time;
    }
}

void FSetEditor::PoseModel(FSetEditorData& Data, MEditorContext& Editor)
{
    if (!IsModel(Data))
    {
        Data.Scene.Reset();
        return;
    }
    if (!Data.Scene.IsValid())
    {
        Data.Scene = MakeUnique<MPreviewScene>(Editor.GetApplication());
    }
    Data.Scene->ShowMesh(Data.Merged.Model);
    Data.Scene->ShowBones(Data.bBones);
    MAnimationSets& Sets = GetSets(Editor);
    const FAnimationSequence* const Shown = FindShown(Data);
    const TSharedPtr<const FMeshData> Mesh = Sets.FindModel(Data.Merged.Model);
    const TSharedPtr<const FSequenceClip> Clip = Mesh.IsValid() && Shown != nullptr ? Sets.FindClip(Data.Merged, *Shown, Mesh) : nullptr;
    if (!Clip.IsValid())
    {
        Data.Scene->SetPose(nullptr);
        return;
    }
    TArray<FPoseStep> Steps;
    FPoseStep& Step = Steps.Emplace();
    Step.Clip = Clip;
    Step.Time = FMath::Min(Data.Time, Clip->Clip->Length);
    Data.Scene->SetPose(FPoseSteps::MakePose(Steps, 0, Mesh));
}

TArray<FString> FSetEditor::FindFreeClips(const FSetEditorData& Data, MEditorContext& Editor)
{
    const TSharedPtr<const FMeshData> Mesh = GetSets(Editor).FindModel(Data.Merged.Model);
    return Mesh.IsValid() ? FModelSets::FindFreeClips(Data.Merged, *Mesh, Data.Merged.Model) : TArray<FString>();
}

void FSetEditor::AddFreeClips(FSetEditorData& Data, MEditorContext& Editor)
{
    (void)AddModel(Data, Editor, Data.Merged.Model);
}

bool FSetEditor::AddModel(FSetEditorData& Data, MEditorContext& Editor, FAssetId Id)
{
    const TResult<TSharedPtr<const FMeshData>> Mesh = Editor.GetApplication().GetSubsystem<MAssetLoader>().LoadMeshData(Id);
    if (Mesh.IsError() || (*Mesh)->Clips.IsEmpty())
    {
        return false;
    }
    FAnimationSet Merged = Data.Merged;
    if (!Merged.Model.IsValid())
    {
        Data.Set.Model = Id;
        Merged.Model = Id;
    }
    const int32 First = Data.Set.Sequences.Num();
    if (FModelSets::AddClips(Data.Set, Merged, **Mesh, Id) > 0)
    {
        FSetChoice Choice;
        Choice.Sequence = Data.Set.Sequences[First].Name;
        Data.Next = MoveTemp(Choice);
    }
    MarkChanged(Data);
    return true;
}

TOptional<TArray<FString>> FSetEditor::GetClips(MEditorContext& Editor, const FPropertyRowView& Row)
{
    const bool bSequence = Row.Object != nullptr && Row.Struct == &FReflection::GetStruct<FAnimationSequence>();
    const bool bSet = Row.Whole != nullptr && Row.WholeStruct == &FReflection::GetStruct<FAnimationSet>();
    const FAssetId Own = bSequence ? static_cast<const FAnimationSequence*>(Row.Object)->Model : FAssetId();
    const TSharedPtr<const FMeshData> Mesh = GetSets(Editor).FindModel(Own.IsValid() || !bSet ? Own : static_cast<const FAnimationSet*>(Row.Whole)->Model);
    if (!Mesh.IsValid())
    {
        return {};
    }
    TArray<FString> Names;
    for (const FMeshClip& Clip : Mesh->Clips)
    {
        Names.Add(Clip.Name);
    }
    return Names;
}

FString FSetEditor::FindClipProblem(const FSetEditorData& Data, MEditorContext& Editor, const FAnimationSequence& Sequence)
{
    MAnimationSets& Sets = GetSets(Editor);
    const TSharedPtr<const FMeshData> Mesh = Sets.FindModel(Data.Merged.Model);
    if (!Mesh.IsValid() || !Sets.IsReady(Data.Merged))
    {
        const bool bReads = Editor.GetApplication().GetSubsystem<MAssetLoader>().IsLoading(Mesh.IsValid() ? Sequence.Model : Data.Merged.Model);
        return bReads || Mesh.IsValid() ? FString() : FString("The model of the set cannot be read.");
    }
    if (Mesh->Bones.IsEmpty())
    {
        return FString("The model has no bones, so clips cannot bend it.");
    }
    if (Sequence.Clip.IsEmpty())
    {
        return FString("It has no clip yet. Choose one at the right.");
    }
    const TSharedPtr<const FSequenceClip> Clip = Sets.FindClip(Data.Merged, Sequence, Mesh);
    if (!Clip.IsValid())
    {
        return FString::Format("The model has no clip called {}.", Sequence.Clip);
    }
    return Clip->Clip->Tracks.IsEmpty() ? FString("The clip moves no bone of the model. The bones of both need the same names.") : FString();
}

TArray<FSetRow> FSetEditor::GetRows(const FSetEditorData& Data, MEditorContext& Editor)
{
    TArray<FString> Categories;
    Categories.Add(FString());
    for (const FAnimationSequence& Sequence : Data.Merged.Sequences)
    {
        if (!Categories.Contains(Sequence.Category))
        {
            Categories.Add(Sequence.Category);
        }
    }
    TArray<FSetRow> Rows;
    for (const FString& Category : Categories)
    {
        if (!Category.IsEmpty())
        {
            Rows.Emplace().Text = Category;
        }
        for (const FAnimationSequence& Sequence : Data.Merged.Sequences)
        {
            if (Sequence.Category == Category && !Data.Folded.Contains(Category))
            {
                FSetRow& Row = Rows.Emplace();
                Row.Text = Sequence.Name;
                Row.Sequence = &Sequence;
                Row.bOwn = FAnimationSets::FindSequence(Data.Set, Sequence.Name) != nullptr;
                Row.Problem = FindProblem(Data, Editor, Sequence);
            }
        }
    }
    return Rows;
}

FString FSetEditor::FindProblem(const FSetEditorData& Data, MEditorContext& Editor, const FAnimationSequence& Sequence)
{
    if (Sequence.Name.IsEmpty())
    {
        return FString("It has no name, so nothing can play it.");
    }
    int32 Same = 0;
    for (const FAnimationSequence& Other : Data.Merged.Sequences)
    {
        Same += Other.Name == Sequence.Name ? 1 : 0;
    }
    if (Same > 1)
    {
        return FString("Another sequence has the same name. Only the first one plays.");
    }
    const bool bModel = IsModel(Data);
    if (const FString Problem = bModel ? FindClipProblem(Data, Editor, Sequence) : FString(); !Problem.IsEmpty())
    {
        return Problem;
    }
    if (!bModel && Sequence.Pictures.IsEmpty())
    {
        return FString("It has no picture yet. Drop a flipbook on a cell below the preview.");
    }
    const TArray<FString> Layers = FAnimationSets::GetLayerKeys(Data.Merged);
    for (const FSequencePicture& Picture : bModel ? TArray<FSequencePicture>() : Sequence.Pictures)
    {
        if (!Layers.Contains(Picture.Layer))
        {
            return FString::Format("A picture is for the layer {}, which the set does not have.", Picture.Layer);
        }
        if (Picture.Flipbook.IsValid() && GetSets(Editor).FindFlipbook(Picture.Flipbook) == nullptr)
        {
            return FString("A flipbook that it shows cannot be read.");
        }
    }
    for (const FSequenceNotify& Notify : Sequence.Notifies)
    {
        const FAnimationNotify* const Value = Notify.Value.Get();
        const FString Problem = Value == nullptr                                 ? FString("A notify does nothing yet. Choose its type.")
            : bModel && Value->GetArt() == EAnimationArt::Pictures ? FString("A notify is for pictures only, and the set has a model.")
                                                                   : Value->FindProblem();
        if (!Problem.IsEmpty())
        {
            return Problem;
        }
    }
    return FString();
}

const FAnimationSequence* FSetEditor::FindShown(const FSetEditorData& Data)
{
    return FAnimationSets::FindSequence(Data.Merged, Data.Choice.Sequence);
}

FAnimationSequence* FSetEditor::FindOwn(FSetEditorData& Data)
{
    return Data.Set.Sequences.FindByPredicate([&Data](const FAnimationSequence& Sequence) { return Sequence.Name == Data.Choice.Sequence; });
}

FAnimationSequence* FSetEditor::MakeOwn(FSetEditorData& Data, bool bNotifies)
{
    const FAnimationSequence* const Shown = FindShown(Data);
    FAnimationSequence* Own = FindOwn(Data);
    if (Own == nullptr && Shown != nullptr)
    {
        FAnimationSequence Added = *Shown;
        Added.Pictures.Clear();
        Added.Notifies.Clear();
        Own = &Data.Set.Sequences[Data.Set.Sequences.Add(MoveTemp(Added))];
        MarkChanged(Data);
    }
    if (Own != nullptr && Shown != nullptr && bNotifies && Own->Notifies.IsEmpty())
    {
        Own->Notifies = Shown->Notifies;
    }
    return Own;
}

FSequencePicture* FSetEditor::FindOwnPicture(FSetEditorData& Data, FStringView Layer, int32 Direction)
{
    FAnimationSequence* const Own = FindOwn(Data);
    return Own == nullptr ? nullptr : Own->Pictures.FindByPredicate([Layer, Direction](const FSequencePicture& Picture)
    {
        return Picture.Layer == Layer && Picture.Direction == Direction;
    });
}

FSequenceNotify* FSetEditor::FindOwnNotify(FSetEditorData& Data)
{
    FAnimationSequence* const Own = FindOwn(Data);
    return Data.Choice.Part == ESetPart::Notify && Own != nullptr && Own->Notifies.IsValidIndex(Data.Choice.Notify) ? &Own->Notifies[Data.Choice.Notify] : nullptr;
}

FString FSetEditor::MakeName(const FSetEditorData& Data, FStringView Name)
{
    FString Free = FString(Name);
    for (int32 Number = 2; FAnimationSets::FindSequence(Data.Merged, Free) != nullptr || FAnimationSets::FindSequence(Data.Set, Free) != nullptr; ++Number)
    {
        Free = FString::Format("{} {}", Name, Number);
    }
    return Free;
}

void FSetEditor::AddSequence(FSetEditorData& Data, FStringView Name, FAssetId Flipbook)
{
    FAnimationSequence Added;
    Added.Name = MakeName(Data, Name);
    if (const FAnimationSequence* const Shown = FindShown(Data))
    {
        // Like the one beside it, as the next one of a character mostly is
        Added.Category = Shown->Category;
        Added.Directions = Shown->Directions;
        Added.FirstAngle = Shown->FirstAngle;
    }
    if (Flipbook.IsValid())
    {
        Added.Pictures.Emplace().Flipbook = Flipbook;
    }
    FSetChoice Choice;
    Choice.Sequence = Added.Name;
    Data.Next = MoveTemp(Choice);
    Data.Set.Sequences.Add(MoveTemp(Added));
    MarkChanged(Data);
}

bool FSetEditor::AddDropped(FSetEditorData& Data, MEditorContext& Editor, FStringView Payload)
{
    const TOptional<FAssetId> Id = FAssetId::Parse(Payload);
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Id.IsSet() ? Registry.FindAsset(Id.GetValue()) : nullptr;
    if (Entry != nullptr && Entry->Type == FAssetsAssetTypes::Mesh)
    {
        return AddModel(Data, Editor, Entry->Id);
    }
    if (Entry == nullptr || Entry->Type != FWorldAssetTypes::Flipbook)
    {
        return false;
    }

    // "Hero_Walk" becomes "Walk" in the set of the hero
    FString Name = MAssetRegistry::GetDisplayName(*Entry);
    if (const int32 Under = Name.FindLast("_"); Under > 0 && Under + 1 < Name.Len())
    {
        Name = Name.Mid(Under + 1);
    }
    AddSequence(Data, Name, Entry->Id);
    return true;
}

void FSetEditor::SetFlipbook(FSetEditorData& Data, FStringView Layer, int32 Direction, FAssetId Flipbook)
{
    FAnimationSequence* const Own = MakeOwn(Data, false);
    if (Own == nullptr)
    {
        return;
    }
    FSequencePicture* Picture = FindOwnPicture(Data, Layer, Direction);
    if (Picture == nullptr)
    {
        Picture = &Own->Pictures.Emplace();
        Picture->Layer = FString(Layer);
        Picture->Direction = Direction;
    }
    Picture->Flipbook = Flipbook;
    FSetChoice Choice = Data.Choice;
    Choice.Part = ESetPart::Picture;
    Choice.Layer = FString(Layer);
    Choice.Direction = Direction;
    Data.Next = MoveTemp(Choice);
    MarkChanged(Data);
}

void FSetEditor::AddNotify(FSetEditorData& Data, MEditorContext& Editor, FStringView Type, const FTimelineSpot& Spot)
{
    const FKindEntry* const Entry = FReflection::GetKind<FAnimationNotify>().Find(Type);
    FAnimationSequence* const Own = Entry != nullptr ? MakeOwn(Data, true) : nullptr;
    if (Own == nullptr)
    {
        return;
    }
    FSequenceNotify Notify;
    Notify.Value.SetType(*Entry->Type);
    Notify.Track = Spot.Track;
    Notify.Start = Spot.Time;
    if (Notify.Value.Find<FBoxNotify>() != nullptr)
    {
        // A box is only there for as long as it lasts
        Notify.Length = FMath::Min(GetStep(Data, Editor) * 2.0f, FMath::Max(GetLength(Data, Editor) - Spot.Time, 0.01f));
    }
    Own->Notifies.Add(MoveTemp(Notify));
    FSetChoice Choice = Data.Choice;
    Choice.Part = ESetPart::Notify;
    Choice.Notify = Own->Notifies.Num() - 1;
    Data.Next = MoveTemp(Choice);
    MarkChanged(Data);
}

void FSetEditor::MoveNotify(FSetEditorData& Data, const FTimelineChange& Change)
{
    FAnimationSequence* const Own = MakeOwn(Data, true);
    if (Own == nullptr || !Own->Notifies.IsValidIndex(Change.Id))
    {
        return;
    }
    FSequenceNotify& Notify = Own->Notifies[Change.Id];
    if (Notify.Track != Change.Track || Notify.Start != Change.Start || Notify.Length != Change.Length)
    {
        Notify.Track = Change.Track;
        Notify.Start = Change.Start;
        Notify.Length = Change.Length;
        MarkChanged(Data);
    }
}

void FSetEditor::DeleteChosen(FSetEditorData& Data)
{
    FAnimationSequence* const Own = Data.Choice.Part == ESetPart::Notify ? MakeOwn(Data, true) : FindOwn(Data);
    if (Own == nullptr)
    {
        return;
    }
    if (Data.Choice.Part == ESetPart::Sequence)
    {
        const FString Name = Data.Choice.Sequence;
        Data.Set.Sequences.RemoveAll([&Name](const FAnimationSequence& Sequence) { return Sequence.Name == Name; });
        MarkChanged(Data);
        return;
    }
    if (Data.Choice.Part == ESetPart::Notify && Own->Notifies.IsValidIndex(Data.Choice.Notify))
    {
        Own->Notifies.RemoveAt(Data.Choice.Notify);
        Data.Choice.Part = ESetPart::Sequence;
        MarkChanged(Data);
        return;
    }
    if (const FSequencePicture* const Picture = FindOwnPicture(Data, Data.Choice.Layer, Data.Choice.Direction); Data.Choice.Part == ESetPart::Picture && Picture != nullptr)
    {
        Own->Pictures.RemoveAt(static_cast<int32>(Picture - Own->Pictures.GetData()));
        MarkChanged(Data);
    }
}

void FSetEditor::DuplicateChosen(FSetEditorData& Data)
{
    if (Data.Choice.Part == ESetPart::Notify)
    {
        FAnimationSequence* const Own = MakeOwn(Data, true);
        if (Own != nullptr && Own->Notifies.IsValidIndex(Data.Choice.Notify))
        {
            FSequenceNotify Copy = Own->Notifies[Data.Choice.Notify];
            Copy.Track = FindFreeTrack(*Own, Copy);
            Own->Notifies.Add(MoveTemp(Copy));
            FSetChoice Choice = Data.Choice;
            Choice.Notify = Own->Notifies.Num() - 1;
            Data.Next = MoveTemp(Choice);
            MarkChanged(Data);
        }
        return;
    }
    const FAnimationSequence* const Shown = FindShown(Data);
    if (Shown == nullptr || Data.Choice.Part != ESetPart::Sequence)
    {
        return;
    }
    FAnimationSequence Copy = *Shown;
    Copy.Name = MakeName(Data, Shown->Name);
    FSetChoice Choice = Data.Choice;
    Choice.Sequence = Copy.Name;
    Data.Next = MoveTemp(Choice);
    const int32 Place = Data.Set.Sequences.IndexOfByPredicate([Shown](const FAnimationSequence& Sequence) { return Sequence.Name == Shown->Name; });
    Data.Set.Sequences.Insert(MoveTemp(Copy), Place == IndexNone ? Data.Set.Sequences.Num() : Place + 1);
    MarkChanged(Data);
}

int32 FSetEditor::FindFreeTrack(const FAnimationSequence& Sequence, const FSequenceNotify& Notify)
{
    const auto IsTaken = [&Sequence, &Notify](int32 Track)
    {
        return Sequence.Notifies.ContainsByPredicate([&Notify, Track](const FSequenceNotify& Other)
        {
            return Other.Track == Track && Other.Start <= Notify.Start + Notify.Length && Notify.Start <= Other.Start + Other.Length;
        });
    };
    int32 Track = Notify.Track;
    while (IsTaken(Track))
    {
        ++Track;
    }
    return Track;
}

void FSetEditor::FollowLayers(FSetEditorData& Data, const TArray<FString>& Before)
{
    // A layer that has a new name at its old place took its pictures with it. Otherwise pictures stay with their names
    FAnimationSet Old;
    Old.Layers = Before;
    const TArray<FString> OldKeys = FAnimationSets::GetLayerKeys(Old);
    const bool bRenamed = Before.Num() == Data.Set.Layers.Num();
    for (FAnimationSequence& Sequence : Data.Set.Sequences)
    {
        for (FSequencePicture& Picture : Sequence.Pictures)
        {
            const int32 Place = OldKeys.IndexOfByPredicate([&Picture](const FString& Key) { return Key == Picture.Layer; });
            if (Place == IndexNone || !Before.IsValidIndex(Place))
            {
                continue;
            }
            const FString Name = Before[Place];
            const bool bThere = Data.Set.Layers.Contains(Name);
            const FString Now = bThere || !bRenamed ? Name : Data.Set.Layers[Place];
            Picture.Layer = FString(FAnimationSets::GetLayerKey(Data.Set, Now));
        }
    }
}

TArray<FMenuItem> FSetEditor::BuildSequenceMenu(const FSetEditorData& Data)
{
    TArray<FMenuItem> Items;
    Items.Add(FMenus::Action("Add Sequence", ESetAction::AddSequence));
    const FString& Name = Data.MenuChoice.Sequence;
    if (Name.IsEmpty())
    {
        return Items;
    }
    const int32 Place = Data.Set.Sequences.IndexOfByPredicate([&Name](const FAnimationSequence& Sequence) { return Sequence.Name == Name; });
    Items.Add(FMenus::Separator());
    if (Place == IndexNone)
    {
        Items.Add(FMenus::Action("Change in This Set", ESetAction::ChangeHere, false, true, {}, "The sequence comes from the base. Its pictures stay until you put others here"));
        Items.Add(FMenus::Action("Duplicate", ESetAction::DuplicateSequence));
        return Items;
    }
    Items.Add(FMenus::Action("Duplicate", ESetAction::DuplicateSequence));
    Items.Add(FMenus::Action("Move Up", ESetAction::MoveSequenceUp, false, Place > 0));
    Items.Add(FMenus::Action("Move Down", ESetAction::MoveSequenceDown, false, Place + 1 < Data.Set.Sequences.Num()));
    Items.Add(FMenus::Separator());
    FMenuItem Delete = FMenus::Action("Delete", ESetAction::DeleteSequence);
    Delete.Tone = EUITone::Error;
    Items.Add(MoveTemp(Delete));
    return Items;
}

TArray<FMenuItem> FSetEditor::BuildPictureMenu(FSetEditorData& Data)
{
    const FSequencePicture* const Own = FindOwnPicture(Data, Data.MenuChoice.Layer, Data.MenuChoice.Direction);
    const FAnimationSequence* const Shown = FindShown(Data);
    TArray<FMenuItem> Items;
    if (Own == nullptr)
    {
        Items.Add(FMenus::Note("Drop a flipbook here, or pick one on the right."));
    }
    Items.Add(FMenus::Action("Open Flipbook", ESetAction::OpenFlipbook, false, Own != nullptr && Own->Flipbook.IsValid()));
    Items.Add(FMenus::Action("Mirror", ESetAction::Mirror, Own != nullptr && Own->bMirror, Own != nullptr));
    Items.Add(FMenus::Action("Fill the Other Side Mirrored", ESetAction::FillMirrored, false, Shown != nullptr && Shown->Directions > 1, {},
        "Each direction of this layer without a picture shows the one across from it, mirrored"));
    Items.Add(FMenus::Separator());
    FMenuItem Clear = FMenus::Action("Clear", ESetAction::ClearPicture, false, Own != nullptr);
    Clear.Tone = EUITone::Error;
    Items.Add(MoveTemp(Clear));
    return Items;
}

TArray<FMenuItem> FSetEditor::BuildNotifyMenu(const FSetEditorData& Data)
{
    TArray<FMenuItem> Items;
    if (Data.Choice.Part == ESetPart::Notify && Data.MenuSpot.Id != IndexNone)
    {
        Items.Add(FMenus::Action("Duplicate", ESetAction::DuplicateNotify));
        FMenuItem Delete = FMenus::Action("Delete", ESetAction::DeleteNotify);
        Delete.Tone = EUITone::Error;
        Items.Add(MoveTemp(Delete));
    }
    Items.Add(FMenus::Section(FString::Format("Add at {:.2f} s", Data.MenuSpot.Time)));
    for (const FKindEntry& Entry : FReflection::GetKind<FAnimationNotify>().GetEntries())
    {
        TAnyOf<FAnimationNotify> Sample;
        Sample.SetType(*Entry.Type);
        if (IsModel(Data) && Sample.Get()->GetArt() == EAnimationArt::Pictures)
        {
            continue;
        }
        Items.Add(FMenus::Action(Entry.Type->Struct->DisplayName, ESetAction::AddNotify, false, true, Entry.Name, Entry.Type->Struct->Tooltip));
    }
    return Items;
}

void FSetEditor::RunAction(FSetEditorData& Data, MEditorContext& Editor, const FMenuItem& Item)
{
    switch (static_cast<ESetAction>(Item.Action))
    {
    case ESetAction::AddSequence:
        AddSequence(Data, "New Sequence");
        break;
    case ESetAction::DuplicateSequence:
    case ESetAction::DuplicateNotify:
        DuplicateChosen(Data);
        break;
    case ESetAction::DeleteSequence:
    case ESetAction::DeleteNotify:
    case ESetAction::ClearPicture:
        DeleteChosen(Data);
        break;
    case ESetAction::MoveSequenceUp:
        MoveSequence(Data, -1);
        break;
    case ESetAction::MoveSequenceDown:
        MoveSequence(Data, 1);
        break;
    case ESetAction::ChangeHere:
        (void)MakeOwn(Data, false);
        break;
    case ESetAction::Mirror:
        if (FSequencePicture* const Picture = FindOwnPicture(Data, Data.MenuChoice.Layer, Data.MenuChoice.Direction))
        {
            Picture->bMirror = !Picture->bMirror;
            MarkChanged(Data);
        }
        break;
    case ESetAction::FillMirrored:
        FillMirrored(Data, Data.MenuChoice.Layer);
        break;
    case ESetAction::OpenFlipbook:
        if (const FSequencePicture* const Picture = FindOwnPicture(Data, Data.MenuChoice.Layer, Data.MenuChoice.Direction))
        {
            (void)Editor.RunCommand("asset.open", MCommandArguments().SetArgument("asset", Picture->Flipbook.ToString()));
        }
        break;
    case ESetAction::AddNotify:
        AddNotify(Data, Editor, Item.Value, Data.MenuSpot);
        break;
    }
}

void FSetEditor::FillMirrored(FSetEditorData& Data, FStringView Layer)
{
    FAnimationSequence* const Own = MakeOwn(Data, false);
    if (Own == nullptr)
    {
        return;
    }
    const int32 Count = Own->Directions;
    const float Turn = 360.0f / static_cast<float>(FMath::Max(Count, 1));
    const TArray<FSequencePicture> Before = Own->Pictures;
    for (int32 Direction = 0; Direction < Count; ++Direction)
    {
        if (FindOwnPicture(Data, Layer, Direction) != nullptr)
        {
            continue;
        }

        // Mirrored left to right, a way at the angle A points at 180 - A
        const float Angle = Own->FirstAngle + Turn * static_cast<float>(Direction);
        const float Place = (180.0f - Angle - Own->FirstAngle) / Turn;
        const int32 Whole = static_cast<int32>(FMath::Round(Place));
        const int32 Across = ((Whole % Count) + Count) % Count;
        const FSequencePicture* const From = Before.FindByPredicate([Layer, Across](const FSequencePicture& Picture)
        {
            return Picture.Layer == Layer && Picture.Direction == Across;
        });
        if (From != nullptr && Across != Direction && FMath::Abs(Place - static_cast<float>(Whole)) < 0.01f)
        {
            FSequencePicture Mirrored = *From;
            Mirrored.Direction = Direction;
            Mirrored.bMirror = !From->bMirror;
            Own->Pictures.Add(MoveTemp(Mirrored));
            MarkChanged(Data);
        }
    }
}

void FSetEditor::MoveSequence(FSetEditorData& Data, int32 By)
{
    const int32 Place = Data.Set.Sequences.IndexOfByPredicate([&Data](const FAnimationSequence& Sequence) { return Sequence.Name == Data.Choice.Sequence; });
    if (Place != IndexNone && Data.Set.Sequences.IsValidIndex(Place + By))
    {
        FAnimationSequence Moved = MoveTemp(Data.Set.Sequences[Place]);
        Data.Set.Sequences.RemoveAt(Place);
        Data.Set.Sequences.Insert(MoveTemp(Moved), Place + By);
        MarkChanged(Data);
    }
}

float FSetEditor::GetLength(const FSetEditorData& Data, MEditorContext& Editor)
{
    const FAnimationSequence* const Shown = FindShown(Data);
    const float Length = Shown != nullptr ? GetSets(Editor).GetLength(Data.Merged, *Shown) : 0.0f;
    return Length > 0.0f ? Length : 1.0f;
}

float FSetEditor::GetStep(const FSetEditorData& Data, MEditorContext& Editor)
{
    if (IsModel(Data))
    {
        return ClipStep;
    }
    const FAnimationSequence* const Shown = FindShown(Data);
    for (int32 Index = 0; Shown != nullptr && Index < Shown->Pictures.Num(); ++Index)
    {
        if (const FFlipbook* const Flipbook = GetSets(Editor).FindFlipbook(Shown->Pictures[Index].Flipbook))
        {
            return 1.0f / FMath::Max(Flipbook->FramesPerSecond, 0.1f);
        }
    }
    return 0.1f;
}

void FSetEditor::TogglePlay(FSetEditorData& Data, MEditorContext& Editor)
{
    Data.bPlaying = !Data.bPlaying;
    if (Data.bPlaying && Data.Time >= GetLength(Data, Editor))
    {
        Data.Time = 0.0f;
    }
}

void FSetEditor::StepBy(FSetEditorData& Data, MEditorContext& Editor, int32 By)
{
    const float Step = GetStep(Data, Editor);
    const int32 Count = FMath::Max(static_cast<int32>(FMath::Round(GetLength(Data, Editor) / Step)), 1);
    const int32 Now = static_cast<int32>(FMath::Floor(Data.Time / Step + 0.001f));
    GoTo(Data, static_cast<float>(((Now + By) % Count + Count) % Count) * Step);
}

void FSetEditor::GoTo(FSetEditorData& Data, float Time)
{
    Data.bPlaying = false;
    Data.Time = Time;
}

const FSequencePicture* FSetEditor::ShowSprite(const FSetEditorData& Data, MEditorContext& Editor, FStringView Layer, int32 Direction, float Share, FSpriteComponent& Sprite)
{
    const FAnimationSequence* const Shown = FindShown(Data);
    return Shown != nullptr ? MAnimators::ShowLayer(FAnimatorComponent(), Data.Merged, *Shown, Layer, Direction, Share, GetSets(Editor), Sprite) : nullptr;
}

void FSetEditor::MarkChanged(FSetEditorData& Data)
{
    Data.bChanged = true;
    Data.bStale = true;
}

MAnimationSets& FSetEditor::GetSets(MEditorContext& Editor)
{
    return Editor.GetApplication().GetSubsystem<MAnimationSets>();
}
