#include "Developer/UI/SFlowsView.h"

#include "UI/Library/FUIStyles.h"
#include "UI/Widgets/SUI.h"

/** The width of the view, and how far a flow stands to the right of the one that waits for it, in UI pixels */
static constexpr float ViewWidth = 360.0f;
static constexpr float DepthWidth = 14.0f;

void SFlowsView::Draw(const FFlowsView& View)
{
    FVector2 Position;
    FVector2 Size;
    if (!SUI::GetGameArea(Position, Size))
    {
        return;
    }
    const float Margin = SUI::Scaled(10.0f);
    const float Width = FMath::Min(SUI::Scaled(ViewWidth), Size.X - Margin * 2.0f);
    SUI::BeginOverlay("Flows", Position + FVector2(Margin, Margin), FVector2(Width, 0.0f), EUIOverlay::Corner, false);
    const float Inside = SUI::GetAvailableSize().X;
    if (View.Runs.IsEmpty())
    {
        SUI::Text("No flow runs", EUITone::Muted);
    }
    for (int32 Index = 0; Index < View.Runs.Num(); ++Index)
    {
        const FFlowRunView& Run = View.Runs[Index];
        const SUIIdScope Scope(FString::Format("{}", Index));
        DrawRun(Run, Inside);
        for (int32 Step = 0; Step < Run.Steps.Num(); ++Step)
        {
            const SUIIdScope StepScope(FString::Format("{}", Step));
            DrawStep(Run.Steps[Step], SUI::Scaled(DepthWidth * static_cast<float>(Run.Depth + 1)), Inside);
        }
    }
    if (View.More > 0)
    {
        SUI::Text(FString::Format("and {} more", View.More), EUITone::Muted);
    }
    SUI::EndOverlay();
}

void SFlowsView::DrawRun(const FFlowRunView& Run, float Width)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Line = SUI::GetLineHeight(EUIFont::Text);
    const SUICanvas Row("Run", FVector2(Width, Line + SUI::Scaled(2.0f)));
    const float Left = SUI::Scaled(DepthWidth * static_cast<float>(Run.Depth));
    const float Note = SUI::MeasureText(Run.Note);
    const float End = Width - Note - SUI::Scaled(8.0f);
    const float About = Left + SUI::MeasureText(Run.Title) + SUI::Scaled(8.0f);
    Row.TextInBox(FVector2(Left, 0.0f), FVector2(End, Line), Run.Title, Colors.Text);
    if (About < End)
    {
        Row.TextInBox(FVector2(About, 0.0f), FVector2(End, Line), Run.About, Colors.TextMuted);
    }
    Row.Text(FVector2(Width - Note, 0.0f), Run.Note, Colors.TextFaint);
}

void SFlowsView::DrawStep(const FFlowStepView& Step, float Left, float Width)
{
    const FUIStyle& Style = SUI::GetStyle();
    const FColor Gold = FUIStyles::GetHueColor(Style, EUIHue::Gold);
    const float Line = SUI::GetLineHeight(EUIFont::Text);
    const float Bar = Step.Progress.IsSet() ? SUI::Scaled(4.0f) : 0.0f;
    const SUICanvas Row("Step", FVector2(Width, Line + Bar + SUI::Scaled(1.0f)));

    // Where the flow is stands in the color that lights its node in the editor
    const float Text = Left + SUI::Scaled(12.0f);
    const FVector2 Dot = FVector2(Left + SUI::Scaled(3.0f), Line * 0.5f);
    Row.FillCircle(Dot, SUI::Scaled(Step.bActive ? 3.0f : 2.0f), Step.bActive ? Gold : Style.Colors.TextFaint);
    Row.TextInBox(FVector2(Text, 0.0f), FVector2(Width, Line), Step.Title, Step.bActive ? Gold : Style.Colors.TextFaint);
    const float More = Text + SUI::MeasureText(Step.Title) + SUI::Scaled(8.0f);
    if (!Step.Text.IsEmpty() && More < Width)
    {
        Row.TextInBox(FVector2(More, 0.0f), FVector2(Width, Line), Step.Text, Style.Colors.TextMuted);
    }
    if (Step.Progress.IsSet())
    {
        const float Top = Line + SUI::Scaled(1.0f);
        const float Low = Top + SUI::Scaled(2.0f);
        Row.FillRect(FVector2(Text, Top), FVector2(Width, Low), Style.Colors.Line);
        Row.FillRect(FVector2(Text, Top), FVector2(FMath::Lerp(Text, Width, *Step.Progress), Low), Gold);
    }
}
