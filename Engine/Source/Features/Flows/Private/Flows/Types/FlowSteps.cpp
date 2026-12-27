#include "Flows/Types/FlowSteps.h"

#include "Audio/Subsystems/SSoundPlayerSubsystem.h"
#include "Conditions/Libraries/LConditionsLibrary.h"
#include "Core/Math/Types/FRandomStream.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Flows/Libraries/LFlowTextLibrary.h"
#include "Flows/Subsystems/SFlowsSubsystem.h"
#include "Particles/Subsystems/SEffectsSubsystem.h"
#include "World/Components/CTransformComponent.h"
#include "World/Libraries/LEntityPropertiesLibrary.h"
#include "World/Objects/MWorld.h"

static constexpr FLogCategory LogFlows = FLogCategory("Flows");

/** Now changed by To as Change says, as text. Texts that are no numbers can only be set */
static FString GetChanged(const FString& Now, EFlowChange Change, const FString& To)
{
    const TOptional<float> Before = Now.ToFloat();
    const TOptional<float> By = To.ToFloat();
    if (Change == EFlowChange::Set || !Before.IsSet() || !By.IsSet())
    {
        return To;
    }
    return LFlowTextLibrary::Write(Change == EFlowChange::Add ? *Before + *By : *Before * *By);
}

/** Done as a share of All, from 0 to 1 */
static float Share(float Done, float All)
{
    return All > 0.0f ? LMathLibrary::Clamp(Done / All, 0.0f, 1.0f) : 1.0f;
}

/** Gives Text at the outputs of a node that gives a value */
static void GiveText(MFlowRun& Flow, const FString& Text)
{
    // True counts as 1, so that a number can stand for a flag
    const TOptional<bool> Flag = Text.ToFloat().IsSet() ? TOptional<bool>() : Text.ToBool();
    Flow.SetOutput("Text", Text);
    Flow.SetOutput("Number", Text.ToFloat().Get(Flag.Get(false) ? 1.0f : 0.0f));
    Flow.SetOutput("Place", LFlowTextLibrary::Read<FVector>(Text).Get(FVector()));
}

/** Adds the input To, and how it changes a value: in front of it, unless it just sets the value */
static void AddChange(FGraphNodeDesc& Out, EFlowChange Change)
{
    FGraphPin& New = Out.AddInput("To", "Float");
    if (Change != EFlowChange::Set)
    {
        New.Before = "Change";
        return;
    }
    Out.AddField("Change").Show = EGraphShow::WhenOpen;
}

/** Adds the entity that a step is about: its name stands behind the title, and its field shows in an open node */
static void AddWho(FGraphNodeDesc& Out, FStringView Who)
{
    Out.Subject = FString(Who);
    Out.AddField("Who").Show = EGraphShow::WhenOpen;
}

/** Adds the outputs of a node that gives a value */
static void AddGiven(FGraphNodeDesc& Out)
{
    // Most of them give a number
    Out.AddOutput("Number", "Float");
    Out.AddOutput("Text", "Text").Show = EGraphShow::WhenOpen;
    Out.AddOutput("Place", "Vector").Show = EGraphShow::WhenOpen;
}

void FFlowStartStep::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Play;
    Out.Hue = EUIHue::Green;
    Out.AddExit();
}

void FFlowEndStep::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Square;
    Out.Hue = EUIHue::Pink;
    Out.AddExecute();
    Out.Subject = Name;
    Out.AddField("Name").Show = EGraphShow::WhenOpen;
}

void FFlowEndStep::Update(MFlowRun& Flow) const
{
    Flow.Finish(Name);
}

void FFlowDelayStep::Describe(FGraphNodeDesc& Out) const
{
    FFlowStep::Describe(Out);
    Out.Icon = EUIIcon::History;
    Out.Hue = EUIHue::Blue;
    Out.AddInput("Seconds");
}

TOptional<float> FFlowDelayStep::GetProgress(MFlowRun& Flow) const
{
    return Share(Flow.GetTime(), Flow.GetInput("Seconds", Seconds));
}

void FFlowDelayStep::Update(MFlowRun& Flow) const
{
    if (Flow.GetTime() >= Flow.GetInput("Seconds", Seconds))
    {
        Flow.Exit();
    }
}

FString FFlowDelayStep::Explain(MFlowRun& Flow) const
{
    return FString::Format("{:.1f} s left", LMathLibrary::Max(Flow.GetInput("Seconds", Seconds) - Flow.GetTime(), 0.0f));
}

void FFlowWaitUntilStep::Describe(FGraphNodeDesc& Out) const
{
    FFlowStep::Describe(Out);
    Out.Icon = EUIIcon::Eye;
    Out.Hue = EUIHue::Blue;
    Out.Summary = LConditionsLibrary::GetText(Conditions);
    const FString Problem = Conditions.IsEmpty() ? FString("has no condition") : LConditionsLibrary::FindProblem(Conditions);
    if (!Problem.IsEmpty())
    {
        Out.Problems.Add(Problem);
    }
}

void FFlowWaitUntilStep::Update(MFlowRun& Flow) const
{
    if (LConditionsLibrary::AreTrue(Conditions, Flow.GetConditionRun()))
    {
        Flow.Exit();
    }
}

FString FFlowWaitUntilStep::Explain(MFlowRun& Flow) const
{
    return LConditionsLibrary::Explain(Conditions, Flow.GetConditionRun());
}

void FFlowWaitUntilStep::AddValueNames(TArray<FString>& Out) const
{
    LConditionsLibrary::AddValueNames(Conditions, Out);
}

void FFlowBranchStep::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Funnel;
    Out.Hue = EUIHue::Violet;
    Out.AddExecute();
    Out.AddExit("Yes");
    Out.AddExit("No");
    Out.Summary = LConditionsLibrary::GetText(Conditions);
    const FString Problem = Conditions.IsEmpty() ? FString("has no condition") : LConditionsLibrary::FindProblem(Conditions);
    if (!Problem.IsEmpty())
    {
        Out.Problems.Add(Problem);
    }
}

void FFlowBranchStep::Update(MFlowRun& Flow) const
{
    Flow.Exit(LConditionsLibrary::AreTrue(Conditions, Flow.GetConditionRun()) ? "Yes" : "No");
}

void FFlowBranchStep::AddValueNames(TArray<FString>& Out) const
{
    LConditionsLibrary::AddValueNames(Conditions, Out);
}

void FFlowCompareStep::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Funnel;
    Out.Hue = EUIHue::Violet;
    Out.AddExecute();
    Out.AddExit("Yes");
    Out.AddExit("No");
    Out.AddInput("Value", "Float");
    Out.AddInput("With", "Float").Before = "Is";
    AddWho(Out, Who);
}

void FFlowCompareStep::Update(MFlowRun& Flow) const
{
    const TOptional<FString> Given = Flow.FindInput("Value");
    const TResult<FString> Now = Given.IsSet() ? TResult<FString>(*Given) : LEntityPropertiesLibrary::ReadText(Flow.FindEntity(Who), Value);
    if (Now.IsError())
    {
        Flow.Warn(FString::Format("Compare goes on at No. {}", Now.GetError().Message));
        Flow.Exit("No");
        return;
    }
    Flow.Exit(LEntityPropertiesLibrary::Compare(*Now, Is, Flow.FindInput("With").Get(With)) ? "Yes" : "No");
}

FFlowRandomStep::FFlowRandomStep()
{
    Ways.SetNum(2);
    Ways[0].Id = "1";
    Ways[1].Id = "2";
}

void FFlowRandomStep::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Star;
    Out.Hue = EUIHue::Violet;
    Out.AddExecute();
    float All = 0.0f;
    for (int32 Index = 0; Index < Ways.Num(); ++Index)
    {
        Out.AddExit(Ways[Index].Id);
        Out.Pins.Last().Label = FString::Format("{}", Index + 1);
        All += LMathLibrary::Max(Ways[Index].Weight, 0.0f);
    }
    if (All <= 0.0f)
    {
        Out.Problems.Add("has no way to go");
    }
}

void FFlowRandomStep::Update(MFlowRun& Flow) const
{
    float All = 0.0f;
    for (const FFlowChance& Way : Ways)
    {
        All += LMathLibrary::Max(Way.Weight, 0.0f);
    }
    static FRandomStream Stream(LSystemLibrary::GetMonotonicNanoseconds());
    float Left = Stream.Fraction() * All;
    for (const FFlowChance& Way : Ways)
    {
        Left -= LMathLibrary::Max(Way.Weight, 0.0f);
        if (Way.Weight > 0.0f && Left <= 0.0f)
        {
            Flow.Exit(Way.Id);
            return;
        }
    }
    Flow.Exit(Ways.IsEmpty() ? FStringView("Exit") : FStringView(Ways.Last().Id));
}

FFlowSideBySideStep::FFlowSideBySideStep()
{
    Lines.SetNum(2);
    Lines[0].Id = "1";
    Lines[1].Id = "2";
}

void FFlowSideBySideStep::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Layers;
    Out.Hue = EUIHue::Teal;
    Out.AddExecute();
    for (int32 Index = 0; Index < Lines.Num(); ++Index)
    {
        Out.AddExit(Lines[Index].Id);
        Out.Pins.Last().Label = Lines[Index].Name.IsEmpty() ? FString::Format("{}", Index + 1) : Lines[Index].Name;
    }
}

void FFlowSideBySideStep::Update(MFlowRun& Flow) const
{
    for (const FFlowLine& Line : Lines)
    {
        Flow.Exit(Line.Id);
    }
}

void FFlowWaitForAllStep::Describe(FGraphNodeDesc& Out) const
{
    FFlowStep::Describe(Out);
    Out.Icon = EUIIcon::Layers;
    Out.Hue = EUIHue::Teal;
}

TOptional<float> FFlowWaitForAllStep::GetProgress(MFlowRun& Flow) const
{
    return Share(static_cast<float>(Flow.GetArrivedCount()), static_cast<float>(Flow.GetArrivingCount()));
}

void FFlowWaitForAllStep::Update(MFlowRun& Flow) const
{
    if (Flow.GetArrivedCount() >= Flow.GetArrivingCount())
    {
        Flow.Exit();
    }
}

FString FFlowWaitForAllStep::Explain(MFlowRun& Flow) const
{
    return FString::Format("{} of {} came", Flow.GetArrivedCount(), Flow.GetArrivingCount());
}

void FFlowRepeatStep::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::RefreshCw;
    Out.Hue = EUIHue::Violet;
    Out.AddExecute();
    Out.AddExit("Again");
    Out.AddExit("Done");
    Out.AddInput("Times");
    Out.AddOutput("Round", "Int").Show = EGraphShow::WhenOpen;
}

void FFlowRepeatStep::Update(MFlowRun& Flow) const
{
    const int32 Round = Flow.FindOutput<int32>("Round").Get(0) + 1;
    const bool bAgain = Round <= Flow.GetInput("Times", Times);
    Flow.SetOutput("Round", bAgain ? Round : 0);
    Flow.Exit(bAgain ? "Again" : "Done");
}

void FFlowRunFlowStep::Describe(FGraphNodeDesc& Out) const
{
    FFlowStep::Describe(Out);
    Out.Icon = EUIIcon::SkipForward;
    Out.Hue = EUIHue::Amber;
    for (const FFlowEnding& Ending : Endings)
    {
        Out.AddExit(Ending.Id);
        Out.Pins.Last().Label = Ending.Name;
    }
    Out.AddField("Other");
    AddWho(Out, Who);
    if (!Other.IsValid())
    {
        Out.Problems.Add("has no flow");
    }
}

/** The name of the run that the step Node of a flow called Name starts, so that a save has both. Empty for a flow without a name */
static FString GetInnerName(const MFlowRun& Flow)
{
    const FString& Name = Flow.GetPlay().Name;
    return Name.IsEmpty() ? FString() : FString::Format("{}/{}", Name, Flow.GetNode());
}

/** The run that the step started, or null. Its number is another one after a save was loaded, but its name is not */
static MFlowRun* FindInner(const SFlowsSubsystem& Flows, const MFlowRun& Flow)
{
    const FString Name = GetInnerName(Flow);
    return Name.IsEmpty() ? Flows.Find(Flow.FindOutput<int32>("Run").Get(0)) : Flows.FindByName(Name);
}

void FFlowRunFlowStep::Update(MFlowRun& Flow) const
{
    SFlowsSubsystem* const Flows = Flow.GetWorld().FindSubsystem<SFlowsSubsystem>();
    if (Flows == nullptr)
    {
        Flow.Exit();
        return;
    }

    // Also starts it again after a save was loaded, where it goes on from where it was
    const MFlowRun* const Inner = Flow.IsFirst() ? nullptr : FindInner(*Flows, Flow);
    if (Inner == nullptr)
    {
        FFlowPlay Settings = Flow.GetPlay();
        Settings.Flow = Other;
        Settings.Entity = Flow.FindEntity(Who);
        Settings.Name = GetInnerName(Flow);
        Settings.Parent = Flow.GetId();
        const TResult<int32> Started = Flows->Play(MoveTemp(Settings));
        if (Started.IsError())
        {
            Flow.Warn(Started.GetError().Message);
            Flow.Exit();
            return;
        }
        Flow.SetOutput("Run", *Started);
        return;
    }
    if (Inner->IsOver())
    {
        const FFlowEnding* const Ending = Endings.FindByPredicate([Inner](const FFlowEnding& Each) { return Each.Name == Inner->GetEnding(); });
        Flow.Exit(Ending != nullptr ? FStringView(Ending->Id) : FStringView("Exit"));
    }
}

void FFlowRunFlowStep::End(MFlowRun& Flow) const
{
    SFlowsSubsystem* const Flows = Flow.GetWorld().FindSubsystem<SFlowsSubsystem>();
    if (const MFlowRun* const Inner = Flows != nullptr ? FindInner(*Flows, Flow) : nullptr)
    {
        Flows->Stop(Inner->GetId());
    }
}

void FFlowSetValueStep::Describe(FGraphNodeDesc& Out) const
{
    FFlowStep::Describe(Out);
    Out.Icon = EUIIcon::Braces;
    Out.Hue = EUIHue::Gold;
    Out.AddField("Name");
    AddChange(Out, Change);
    if (Name.IsEmpty())
    {
        Out.Problems.Add("has no value");
    }
}

void FFlowSetValueStep::Update(MFlowRun& Flow) const
{
    const FNamedValue* const Value = Flow.FindValue(Name);
    const FString New = GetChanged(Value != nullptr ? Value->ToText() : FString(), Change, Flow.FindInput("To").Get(To));
    if (const TResult<void> Set = Flow.SetValue(Name, New); Set.IsError())
    {
        Flow.Warn(Set.GetError().Message);
    }
    Flow.Exit();
}

void FFlowSetValueStep::AddValueNames(TArray<FString>& Out) const
{
    Out.Add(Name);
}

void FFlowGetValueStep::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Braces;
    Out.Hue = EUIHue::Gold;
    Out.AddField("Name");
    AddGiven(Out);
    if (Name.IsEmpty())
    {
        Out.Problems.Add("has no value");
    }
}

void FFlowGetValueStep::Give(MFlowRun& Flow) const
{
    if (const FNamedValue* const Value = Flow.FindValue(Name))
    {
        GiveText(Flow, Value->ToText());
        return;
    }
    Flow.Warn(FString::Format("The flow has no value called '{}'.", Name));
}

void FFlowGetValueStep::AddValueNames(TArray<FString>& Out) const
{
    Out.Add(Name);
}

void FFlowSetPropertyStep::Describe(FGraphNodeDesc& Out) const
{
    FFlowStep::Describe(Out);
    Out.Icon = EUIIcon::Settings;
    Out.Hue = EUIHue::Cyan;
    Out.AddField("Property");
    AddChange(Out, Change);
    Out.AddInput("Seconds").Show = EGraphShow::WhenSet;
    AddWho(Out, Who);
    if (Property.IsEmpty())
    {
        Out.Problems.Add("has no property");
    }
}

TOptional<float> FFlowSetPropertyStep::GetProgress(MFlowRun& Flow) const
{
    return Share(Flow.GetTime(), Flow.GetInput("Seconds", Seconds));
}

void FFlowSetPropertyStep::Update(MFlowRun& Flow) const
{
    const FEntity Entity = Flow.FindEntity(Who);
    if (Flow.IsFirst())
    {
        const TResult<FString> Now = LEntityPropertiesLibrary::ReadText(Entity, Property);
        if (Now.IsError())
        {
            Flow.Warn(Now.GetError().Message);
            Flow.Exit();
            return;
        }
        Flow.SetOutput("From", *Now);
        Flow.SetOutput("Goal", GetChanged(*Now, Change, Flow.FindInput("To").Get(To)));
    }
    const float All = Flow.GetInput("Seconds", Seconds);
    const float Share = All > 0.0f ? LMathLibrary::Min(Flow.GetTime() / All, 1.0f) : 1.0f;
    Apply(Flow, Share);
    if (Share >= 1.0f)
    {
        Flow.Exit();
    }
}

void FFlowSetPropertyStep::Settle(MFlowRun& Flow) const
{
    Apply(Flow, 1.0f);
}

void FFlowSetPropertyStep::Apply(MFlowRun& Flow, float Share) const
{
    const FString Goal = Flow.FindOutput<FString>("Goal").Get(To);
    const TOptional<float> First = Flow.FindOutput<FString>("From").Get(FString()).ToFloat();
    const TOptional<float> Last = Goal.ToFloat();
    const bool bNumbers = First.IsSet() && Last.IsSet();

    // What is no number changes at the end
    if (Share < 1.0f && !bNumbers)
    {
        return;
    }
    const FString Now = Share < 1.0f ? LFlowTextLibrary::Write(LMathLibrary::Lerp(*First, *Last, Share)) : Goal;
    if (const TResult<void> Set = LEntityPropertiesLibrary::WriteText(Flow.FindEntity(Who), Property, Now); Set.IsError())
    {
        Flow.Warn(Set.GetError().Message);
    }
}

void FFlowGetPropertyStep::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Settings;
    Out.Hue = EUIHue::Cyan;
    Out.AddField("Property");
    AddWho(Out, Who);
    AddGiven(Out);
    if (Property.IsEmpty())
    {
        Out.Problems.Add("has no property");
    }
}

void FFlowGetPropertyStep::Give(MFlowRun& Flow) const
{
    const TResult<FString> Now = LEntityPropertiesLibrary::ReadText(Flow.FindEntity(Who), Property);
    if (Now.IsError())
    {
        Flow.Warn(Now.GetError().Message);
        return;
    }
    GiveText(Flow, *Now);
}

void FFlowSwitchStep::Describe(FGraphNodeDesc& Out) const
{
    FFlowStep::Describe(Out);
    Out.Icon = EUIIcon::Eye;
    Out.Hue = EUIHue::Cyan;
    Out.AddInput("bOn");
    AddWho(Out, Who);
}

void FFlowSwitchStep::Update(MFlowRun& Flow) const
{
    Flow.SetOutput("On", Flow.GetInput("bOn", bOn));
    Settle(Flow);
    Flow.Exit();
}

void FFlowSwitchStep::Settle(MFlowRun& Flow) const
{
    const FEntity Entity = Flow.FindEntity(Who);
    if (!Entity.IsValid())
    {
        Flow.Warn(FString::Format("There is no entity called '{}'.", Who));
        return;
    }
    Entity.SetActive(Flow.FindOutput<bool>("On").Get(bOn));
}

void FFlowMoveStep::Describe(FGraphNodeDesc& Out) const
{
    FFlowStep::Describe(Out);
    Out.Icon = EUIIcon::Move;
    Out.Hue = EUIHue::Cyan;
    FGraphPin& Goal = Out.AddField("Target");
    Goal.Label = "To";
    Goal.Show = EGraphShow::WhenSet;
    Out.AddInput("Way").Show = Target.IsEmpty() ? EGraphShow::Always : EGraphShow::WhenSet;
    Out.AddInput("Seconds");
    AddWho(Out, Who);
    FGraphPin& Curve = Out.AddField("Ease");
    Curve.Label = "Ease";
    Curve.Show = EGraphShow::WhenOpen;
    Out.AddField("Turns").Show = EGraphShow::WhenOpen;
    if (Target.IsEmpty() && Way == FVector())
    {
        Out.Problems.Add("has no way to go");
    }
}

TOptional<float> FFlowMoveStep::GetProgress(MFlowRun& Flow) const
{
    return Share(Flow.GetTime(), Flow.GetInput("Seconds", Seconds));
}

void FFlowMoveStep::Update(MFlowRun& Flow) const
{
    const FEntity Entity = Flow.FindEntity(Who);
    if (!Entity.IsValid() || !Entity.HasComponent<CTransformComponent>())
    {
        Flow.Warn(FString::Format("There is no entity called '{}' to move.", Who));
        Flow.Exit();
        return;
    }
    if (Flow.IsFirst())
    {
        const FTransform& Local = Entity.GetComponent<CTransformComponent>().Local;
        Flow.SetOutput("From", Local.Location);
        Flow.SetOutput("Turn", Local.Rotation);
        Flow.SetOutput("Goal", Flow.GetInput("Way", Way));
    }
    const float All = Flow.GetInput("Seconds", Seconds);
    const float Share = All > 0.0f ? LMathLibrary::Min(Flow.GetTime() / All, 1.0f) : 1.0f;
    Apply(Flow, Share);
    if (Share >= 1.0f)
    {
        Flow.Exit();
    }
}

void FFlowMoveStep::Settle(MFlowRun& Flow) const
{
    Apply(Flow, 1.0f);
}

void FFlowMoveStep::Apply(MFlowRun& Flow, float Share) const
{
    const FEntity Entity = Flow.FindEntity(Who);
    if (!Entity.IsValid() || !Entity.HasComponent<CTransformComponent>())
    {
        return;
    }
    const float Eased = Share >= 1.0f ? 1.0f : LEasingLibrary::Apply(Ease, Share);
    const FVector From = Flow.FindOutput<FVector>("From").Get(Entity.GetComponent<CTransformComponent>().Local.Location);
    const FVector Goal = Flow.FindOutput<FVector>("Goal").Get(Way);
    if (Target.IsEmpty())
    {
        Entity.EditComponent<CTransformComponent>().Local.Location = From + Goal * Eased;
        return;
    }
    const FEntity Other = Flow.FindEntity(Target);
    if (!Other.IsValid())
    {
        Flow.Warn(FString::Format("There is no entity called '{}' to go to.", Target));
        return;
    }

    // Seen from the space that it is in, both ends stay right when its parent or the other entity moves meanwhile
    const FTransform Space = Entity.ComputeSpace();
    const FTransform There = Other.ComputeWorldTransform();
    const FQuat Turn = Flow.FindOutput<FQuat>("Turn").Get(Entity.GetComponent<CTransformComponent>().Local.Rotation);
    const FVector Start = Space.TransformPosition(From);
    const FVector End = There.Location + There.Rotation.RotateVector(Goal);
    const FQuat Before = Space.Rotation * Turn;
    Entity.SetWorldPlace(Start + (End - Start) * Eased, bTurns ? FQuat::Slerp(Before, There.Rotation, Eased) : Before);
}

FString FFlowMoveStep::Explain(MFlowRun& Flow) const
{
    return FString::Format("{:.1f} s left", LMathLibrary::Max(Flow.GetInput("Seconds", Seconds) - Flow.GetTime(), 0.0f));
}

void FFlowSendStep::Describe(FGraphNodeDesc& Out) const
{
    FFlowStep::Describe(Out);
    Out.Icon = EUIIcon::ExternalLink;
    Out.Hue = EUIHue::Orange;
    Out.AddField("Signal");
    if (Signal.IsEmpty())
    {
        Out.Problems.Add("has no signal");
    }
}

void FFlowSendStep::Update(MFlowRun& Flow) const
{
    if (SFlowsSubsystem* const Flows = Flow.GetWorld().FindSubsystem<SFlowsSubsystem>())
    {
        Flows->Send(Signal);
    }
    Flow.Exit();
}

void FFlowWaitForSignalStep::Describe(FGraphNodeDesc& Out) const
{
    FFlowStep::Describe(Out);
    Out.Icon = EUIIcon::ExternalLink;
    Out.Hue = EUIHue::Blue;
    Out.AddField("Signal");
    Out.AddInput("Times").Show = EGraphShow::WhenSet;
    Out.AddField("CountsEarlier").Show = EGraphShow::WhenOpen;
    if (Signal.IsEmpty())
    {
        Out.Problems.Add("has no signal");
    }
}

void FFlowWaitForSignalStep::Update(MFlowRun& Flow) const
{
    if (Flow.IsFirst())
    {
        Flow.SetOutput("Before", bCountsEarlier ? 0 : Flow.GetSignalCount(Signal));
    }
    if (Flow.GetSignalCount(Signal) - Flow.FindOutput<int32>("Before").Get(0) >= Flow.GetInput("Times", Times))
    {
        Flow.Exit();
    }
}

FString FFlowWaitForSignalStep::Explain(MFlowRun& Flow) const
{
    return FString::Format("{}: {} of {}", Signal, Flow.GetSignalCount(Signal) - Flow.FindOutput<int32>("Before").Get(0), Flow.GetInput("Times", Times));
}

void FFlowSoundStep::Describe(FGraphNodeDesc& Out) const
{
    FFlowStep::Describe(Out);
    Out.Icon = EUIIcon::Music;
    Out.Hue = EUIHue::Mint;
    Out.AddField("Sound");
    Out.AddInput("Volume").Show = EGraphShow::WhenSet;
    if (!Sound.Id.IsValid())
    {
        Out.Problems.Add("has no sound");
    }
}

void FFlowSoundStep::Update(MFlowRun& Flow) const
{
    if (SSoundPlayerSubsystem* const Player = Flow.GetWorld().FindSubsystem<SSoundPlayerSubsystem>())
    {
        FSoundCue Cue;
        Cue.Sound = Sound;
        Cue.Volume = Flow.GetInput("Volume", Volume);
        (void)Player->Play(Cue);
    }
    Flow.Exit();
}

void FFlowEffectStep::Describe(FGraphNodeDesc& Out) const
{
    FFlowStep::Describe(Out);
    Out.Icon = EUIIcon::Star;
    Out.Hue = EUIHue::Orange;
    Out.AddField("Effect");
    AddWho(Out, Who);
    Out.AddInput("Offset").Show = EGraphShow::WhenSet;
    if (!Effect.IsValid())
    {
        Out.Problems.Add("has no effect");
    }
}

void FFlowEffectStep::Update(MFlowRun& Flow) const
{
    const FEntity Entity = Flow.FindEntity(Who);
    if (!Entity.IsValid())
    {
        Flow.Warn(FString::Format("There is no entity called '{}' to play the effect at.", Who));
    }
    else if (SEffectsSubsystem* const Effects = Flow.GetWorld().FindSubsystem<SEffectsSubsystem>(); Effects != nullptr && Effect.IsValid())
    {
        FTransform Place = Entity.ComputeWorldTransform();
        Place.Location = Place.Location + Flow.GetInput("Offset", Offset);
        Place.Scale = FVector::One();
        (void)Effects->Play(Effect, Place);
    }
    Flow.Exit();
}

void FFlowLogStep::Describe(FGraphNodeDesc& Out) const
{
    FFlowStep::Describe(Out);
    Out.Icon = EUIIcon::Terminal;
    Out.Hue = EUIHue::Gray;
    Out.AddField("Text");
    Out.AddInput("Number").Show = EGraphShow::WhenOpen;
}

void FFlowLogStep::Update(MFlowRun& Flow) const
{
    const TOptional<FString> Given = Flow.FindInput("Number");
    LLogLibrary::Info(LogFlows, "{}{}{}", Text, Given.IsSet() ? " " : "", Given.Get(FString()));
    Flow.Exit();
}
