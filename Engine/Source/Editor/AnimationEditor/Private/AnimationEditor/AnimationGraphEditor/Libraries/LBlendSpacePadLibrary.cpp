#include "AnimationEditor/AnimationGraphEditor/Libraries/LBlendSpacePadLibrary.h"

#include "AnimationEditor/AnimationGraphEditor/Libraries/LAnimationGraphPaneLibrary.h"
#include "AnimationEditor/AnimationGraphEditor/Types/FAnimationGraphPaneData.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"

FBlendSpaceView LBlendSpacePadLibrary::Find(const FAnimationGraphPaneData& Data)
{
    FBlendSpaceView View;
    const CAnimationGraphStateComponent* const State = LAnimationGraphPaneLibrary::FindState(Data);
    if (State == nullptr)
    {
        return View;
    }
    int32 Best = 0;
    for (int32 Index = 0; Index < State->Program->Nodes.Num(); ++Index)
    {
        const FAnimationProgramNode& Node = State->Program->Nodes[Index];
        const FBlendSpaceNode* const Space = dynamic_cast<const FBlendSpaceNode*>(Node.Value);
        const FAnimationMemory& Memory = State->Memories[Index];
        const bool bRuns = Memory.LastRun == State->Step && !Memory.bUnseen;
        const int32 Rank = Space == nullptr ? 0 : Data.Chosen.Contains(Node.Id) ? 3 : bRuns ? 2 : 1;
        if (Rank > Best)
        {
            Best = Rank;
            View.Place = Index;
            View.Node = Space;
        }
    }
    if (View.Node == nullptr)
    {
        return View;
    }
    const TArray<FBlendPoint>& Points = View.Node->Points;
    View.Low = !Points.IsEmpty() ? Points[0].At : FVector2();
    View.High = View.Low;
    for (const FBlendPoint& Point : Points)
    {
        View.Low = FVector2(LMathLibrary::Min(View.Low.X, Point.At.X), LMathLibrary::Min(View.Low.Y, Point.At.Y));
        View.High = FVector2(LMathLibrary::Max(View.High.X, Point.At.X), LMathLibrary::Max(View.High.Y, Point.At.Y));
    }
    const int32 First = FindValue(Data, View.Node->Value);
    View.bAhead = First != IndexNone && State->Program->Source.Values[First].Kind == EValueKind::Direction;
    View.bPlane = View.bAhead || !View.Node->SecondValue.IsEmpty() || View.High.Y > View.Low.Y;
    return View;
}

FVector2 LBlendSpacePadLibrary::ToPad(const FBlendSpaceView& View, FVector2 At)
{
    const float X = View.High.X > View.Low.X ? (At.X - View.Low.X) / (View.High.X - View.Low.X) : 0.5f;
    const float Y = View.High.Y > View.Low.Y ? (At.Y - View.Low.Y) / (View.High.Y - View.Low.Y) : 0.5f;
    return View.bAhead ? FVector2(Y, 1.0f - X) : FVector2(X, 1.0f - Y);
}

FVector2 LBlendSpacePadLibrary::FromPad(const FBlendSpaceView& View, FVector2 On)
{
    const FVector2 Part = View.bAhead ? FVector2(1.0f - On.Y, On.X) : FVector2(On.X, 1.0f - On.Y);
    const FVector2 Range = View.High - View.Low;
    return FVector2(Round(View.Low.X + Range.X * Part.X, Range.X), Round(View.Low.Y + Range.Y * Part.Y, Range.Y));
}

float LBlendSpacePadLibrary::Round(float Number, float Range)
{
    // A hundredth of the range or a little less: 1, 0.1, 10
    const float Step = Range > 0.0f ? LMathLibrary::Pow(10.0f, LMathLibrary::Floor(LMathLibrary::Log(Range / 100.0f) / LMathLibrary::Log(10.0f) + 0.001f)) : 0.0f;
    return Step >= 1.0f ? LMathLibrary::Round(Number / Step) * Step : Step > 0.0f ? LMathLibrary::Round(Number * LMathLibrary::Round(1.0f / Step)) / LMathLibrary::Round(1.0f / Step) : Number;
}

FVector2 LBlendSpacePadLibrary::GetNow(const FAnimationGraphPaneData& Data, const FBlendSpaceView& View)
{
    const CAnimationGraphStateComponent& State = *LAnimationGraphPaneLibrary::FindState(Data);
    if (State.Memories[View.Place].LastRun != 0)
    {
        return State.Memories[View.Place].Way;
    }
    return View.Node->FindPlace([&State](FStringView Name) { return State.Values.FindByPredicate([Name](const FNamedValue& Each) { return !Name.IsEmpty() && Each.Name == Name; }); });
}

int32 LBlendSpacePadLibrary::FindValue(const FAnimationGraphPaneData& Data, FStringView Name)
{
    const TArray<FAnimationValue>& Values = LAnimationGraphPaneLibrary::FindState(Data)->Program->Source.Values;
    return Name.IsEmpty() ? IndexNone : Values.IndexOfByPredicate([Name](const FAnimationValue& Each) { return Each.Name == Name; });
}

bool LBlendSpacePadLibrary::CanSet(const FAnimationGraphPaneData& Data, const FBlendSpaceView& View)
{
    const int32 First = FindValue(Data, View.Node->Value);
    return First != IndexNone && (!Data.Live.IsValid() || LAnimationGraphPaneLibrary::FindState(Data)->Program->Source.Values[First].From.IsEmpty());
}

void LBlendSpacePadLibrary::SetNow(FAnimationGraphPaneData& Data, const FBlendSpaceView& View, FVector2 At)
{
    FNamedValue Value;
    Value.Number = View.bAhead ? At : FVector2(At.X, 0.0f);
    const int32 First = FindValue(Data, View.Node->Value);
    const int32 Second = View.bAhead ? IndexNone : FindValue(Data, View.Node->SecondValue);
    if (First != IndexNone)
    {
        LAnimationGraphPaneLibrary::SetValue(Data, First, Value);
    }
    if (Second != IndexNone)
    {
        Value.Number = FVector2(At.Y, 0.0f);
        LAnimationGraphPaneLibrary::SetValue(Data, Second, Value);
    }
}

void LBlendSpacePadLibrary::MovePoint(const FAnimationGraphPaneData& Data, IEditorContext& Editor, const FBlendSpaceView& View, int32 Index, FVector2 At)
{
    const FString Id = LAnimationGraphPaneLibrary::FindState(Data)->Program->Nodes[View.Place].Id;
    (void)Editor.RunCommand("graph.set", FCommandArguments().SetArgument("graph", Data.Asset.ToString()).SetArgument("part", Id)
        .SetArgument("path", FString::Format("Points[{}].At", Index)).SetArgument("value", FString::Format("[{}, {}]", At.X, At.Y)));
}
