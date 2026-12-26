#include "Editor/Builds/Libraries/LShareStepsLibrary.h"

TArray<FShareStep> LShareStepsLibrary::Make()
{
    static constexpr FStringView Texts[][2] = {
        {Check, "Saves everything and looks for problems"},
        {"Build", "Makes the program that players get"},
        {"Pack", "Collects the files and adds the icon"},
        {"Try", "Starts the copy from its own folder"},
        {"Zip", "Makes one file to send"},
    };
    TArray<FShareStep> Steps;
    for (const auto& Text : Texts)
    {
        FShareStep Step;
        Step.Name = FString(Text[0]);
        Step.Description = FString(Text[1]);
        Steps.Add(MoveTemp(Step));
    }
    return Steps;
}

void LShareStepsLibrary::Begin(TArray<FShareStep>& Steps, FStringView Name, double Now)
{
    End(Steps, EShareState::Done, {}, Now);
    if (FShareStep* const Step = Steps.FindByPredicate([Name](const FShareStep& Each) { return Each.Name == Name; }))
    {
        Step->State = EShareState::Running;
        Step->StartedAt = Now;
    }
}

void LShareStepsLibrary::End(TArray<FShareStep>& Steps, EShareState State, FStringView Note, double Now)
{
    if (FShareStep* const Step = Steps.FindByPredicate([](const FShareStep& Each) { return Each.State == EShareState::Running; }))
    {
        Step->State = State;
        Step->Note = FString(Note);
        Step->Seconds = Now - Step->StartedAt;
    }
}

void LShareStepsLibrary::ReadLine(TArray<FShareStep>& Steps, FStringView Line, double Now)
{
    const FString Text = FString(Line).TrimStartAndEnd();
    if (Text.StartsWith(StepPrefix))
    {
        Begin(Steps, Text.Mid(StepPrefix.Len()), Now);
    }
    else if (Text.StartsWith(ResultPrefix))
    {
        End(Steps, EShareState::Done, Text.Mid(ResultPrefix.Len()), Now);
    }
}
