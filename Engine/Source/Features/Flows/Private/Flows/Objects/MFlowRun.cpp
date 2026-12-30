#include "Flows/Objects/MFlowRun.h"

#include "Flows/Libraries/LFlowRunsLibrary.h"

static constexpr FLogCategory LogFlows = FLogCategory("Flows");

MFlowRun::MFlowRun(MWorld& InWorld, FFlow InFlow, FFlowPlay InPlay, int32 InId)
    : World(InWorld)
    , Flow(MoveTemp(InFlow))
    , Play(MoveTemp(InPlay))
    , Id(InId)
{
    bAbout = Play.Entity.IsValid();
    ResetValues();
}

void MFlowRun::ResetValues()
{
    Values.Clear();
    for (const FFlowValue& Value : Flow.Values)
    {
        FNamedValue& Added = Values.Emplace();
        Added.Name = Value.Name;
        Added.Kind = Value.Kind;
        if (const TResult<void> Read = Value.Start.IsEmpty() ? TResult<void>() : Added.Read(Value.Start); Read.IsError())
        {
            Warn(Read.GetError().Message);
        }
    }
}

void MFlowRun::Exit(FStringView Pin)
{
    Exits.AddUnique(FString(Pin));
}

void MFlowRun::Fire(FStringView Pin)
{
    Fired.AddUnique(FString(Pin));
}

TOptional<FString> MFlowRun::FindInput(FStringView Pin)
{
    const FGraphLink* const Link = Flow.Links.FindByPredicate([this, Pin](const FGraphLink& Each) { return Each.To == Node && Each.In == Pin; });
    if (Link == nullptr)
    {
        return {};
    }
    LFlowRunsLibrary::AskGiver(*this, Link->From);
    const FFlowNodeState* const From = LFlowRunsLibrary::FindNode(*this, Link->From);
    const FFlowOutput* const Output = From == nullptr ? nullptr
        : From->Outputs.FindByPredicate([Link](const FFlowOutput& Each) { return Each.Name == Link->Out; });
    return Output != nullptr ? TOptional<FString>(Output->Text) : TOptional<FString>();
}

void MFlowRun::SetOutputText(FStringView Pin, FString Text)
{
    FFlowNodeState& State = LFlowRunsLibrary::EditNode(*this, Node);
    FFlowOutput* Output = State.Outputs.FindByPredicate([Pin](const FFlowOutput& Each) { return Each.Name == Pin; });
    if (Output == nullptr)
    {
        Output = &State.Outputs.Emplace();
        Output->Name = FString(Pin);
    }
    Output->Text = MoveTemp(Text);
}

const FFlowOutput* MFlowRun::FindOutputText(FStringView Pin) const
{
    const FFlowNodeState* const State = LFlowRunsLibrary::FindNode(*this, Node);
    return State == nullptr ? nullptr : State->Outputs.FindByPredicate([Pin](const FFlowOutput& Each) { return Each.Name == Pin; });
}

void MFlowRun::ClearOutput(FStringView Pin)
{
    LFlowRunsLibrary::EditNode(*this, Node).Outputs.RemoveAll([Pin](const FFlowOutput& Each) { return Each.Name == Pin; });
}

float MFlowRun::GetTime() const
{
    const FFlowNodeState* const State = LFlowRunsLibrary::FindNode(*this, Node);
    return State != nullptr ? State->Time : 0.0f;
}

int32 MFlowRun::GetCount() const
{
    const FFlowNodeState* const State = LFlowRunsLibrary::FindNode(*this, Node);
    return State != nullptr ? State->Count : 0;
}

int32 MFlowRun::GetArrivedCount() const
{
    const FFlowNodeState* const State = LFlowRunsLibrary::FindNode(*this, Node);
    return State != nullptr ? State->Arrived.Num() : 0;
}

int32 MFlowRun::GetArrivingCount() const
{
    int32 Count = 0;
    for (const FGraphLink& Link : Flow.Links)
    {
        Count += Link.To == Node && Link.In == "Execute" ? 1 : 0;
    }
    return Count;
}

FConditionRun MFlowRun::GetConditionRun() const
{
    FConditionRun Run;
    Run.Entity = Play.Entity;
    Run.World = &World;
    Run.Values = Values;
    Run.Roles = Play.Roles;
    Run.Known = &Known;
    return Run;
}

FActionRun MFlowRun::GetActionRun() const
{
    FActionRun Run;
    static_cast<FEntitySearch&>(Run) = GetConditionRun();
    return Run;
}

TResult<void> MFlowRun::SetValue(FStringView Name, FStringView Text)
{
    FNamedValue* const Value = Values.FindByPredicate([Name](const FNamedValue& Each) { return Each.Name == Name; });
    return Value != nullptr ? Value->Read(Text) : TResult<void>(MakeError("The flow has no value called '{}'.", Name));
}

int32 MFlowRun::GetSignalCount(FStringView Name) const
{
    const FFlowOutput* const Signal = Signals.FindByPredicate([Name](const FFlowOutput& Each) { return Each.Name == Name; });
    return Signal != nullptr ? LFlowTextLibrary::Read<int32>(Signal->Text).Get(0) : 0;
}

void MFlowRun::Finish(FStringView Name)
{
    Ending = FString(Name);
    bOver = true;
}

void MFlowRun::Warn(FStringView Text)
{
    const FString Said = FString::Format("{}: {}", Node, Text);
    if (!Warned.Contains(Said))
    {
        Warned.Add(Said);
        LLogLibrary::Warning(LogFlows, "The flow {} at the node '{}': {}", Play.Flow.ToString(), Node, Text);
    }
}

FString MFlowRun::GetTitle(FStringView Named) const
{
    const FFlowNode* const Found = Flow.Nodes.FindByPredicate([Named](const FFlowNode& Each) { return Each.Id == Named; });
    if (Found == nullptr || !Found->Value.IsSet())
    {
        return FString(Named);
    }
    FGraphNodeDesc Desc;
    Found->Value.Get()->Describe(Desc);
    const FString Title = Desc.Title.IsEmpty() ? Found->Value.GetStruct()->DisplayName : Desc.Title;
    return Desc.Subject.IsEmpty() ? Title : FString::Format("{} {}", Title, Desc.Subject);
}
