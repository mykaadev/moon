#include "Flows/Widgets/WFlowsViewWidget.h"

#include "UI/Libraries/LUILibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"

/** The width of the view, and how far a flow stands to the right of the one that waits for it, in UI pixels */
static constexpr float ViewWidth = 360.0f;
static constexpr float DepthWidth = 14.0f;

void WFlowsViewWidget::Draw(const FFlowsView& View)
{
    FVector2 Position;
    FVector2 Size;
    if (!LUILibrary::GetGameArea(Position, Size))
    {
        return;
    }
    const float Margin = LUILibrary::Scaled(10.0f);
    const float Width = LMathLibrary::Min(LUILibrary::Scaled(ViewWidth), Size.X - Margin * 2.0f);
    LUILibrary::BeginOverlay("Flows", Position + FVector2(Margin, Margin), FVector2(Width, 0.0f), EUIOverlay::Corner, false);
    const float Inside = LUILibrary::GetAvailableSize().X;
    if (View.Runs.IsEmpty())
    {
        LUILibrary::Text("No flow runs", EUITone::Muted);
    }
    for (int32 Index = 0; Index < View.Runs.Num(); ++Index)
    {
        const FFlowRunView& Run = View.Runs[Index];
        const MUIIdScope Scope(FString::Format("{}", Index));
        DrawRun(Run, Inside);
        for (int32 Step = 0; Step < Run.Steps.Num(); ++Step)
        {
            const MUIIdScope StepScope(FString::Format("{}", Step));
            DrawStep(Run.Steps[Step], LUILibrary::Scaled(DepthWidth * static_cast<float>(Run.Depth + 1)), Inside);
        }
    }
    if (View.More > 0)
    {
        LUILibrary::Text(FString::Format("and {} more", View.More), EUITone::Muted);
    }
    LUILibrary::EndOverlay();
}

void WFlowsViewWidget::DrawRun(const FFlowRunView& Run, float Width)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const float Line = LUILibrary::GetLineHeight(EUIFont::Text);
    const WUICanvasWidget Row("Run", FVector2(Width, Line + LUILibrary::Scaled(2.0f)));
    const float Left = LUILibrary::Scaled(DepthWidth * static_cast<float>(Run.Depth));
    const float Note = LUILibrary::MeasureText(Run.Note);
    const float End = Width - Note - LUILibrary::Scaled(8.0f);
    const float About = Left + LUILibrary::MeasureText(Run.Title) + LUILibrary::Scaled(8.0f);
    Row.TextInBox(FVector2(Left, 0.0f), FVector2(End, Line), Run.Title, Colors.Text);
    if (About < End)
    {
        Row.TextInBox(FVector2(About, 0.0f), FVector2(End, Line), Run.About, Colors.TextMuted);
    }
    Row.Text(FVector2(Width - Note, 0.0f), Run.Note, Colors.TextFaint);
}

void WFlowsViewWidget::DrawStep(const FFlowStepView& Step, float Left, float Width)
{
    const FUIStyle& Style = LUILibrary::GetStyle();
    const FColor Gold = LUIStylesLibrary::GetHueColor(Style, EUIHue::Gold);
    const float Line = LUILibrary::GetLineHeight(EUIFont::Text);
    const float Bar = Step.Progress.IsSet() ? LUILibrary::Scaled(4.0f) : 0.0f;
    const WUICanvasWidget Row("Step", FVector2(Width, Line + Bar + LUILibrary::Scaled(1.0f)));

    // Where the flow is stands in the color that lights its node in the editor
    const float Text = Left + LUILibrary::Scaled(12.0f);
    const FVector2 Dot = FVector2(Left + LUILibrary::Scaled(3.0f), Line * 0.5f);
    Row.FillCircle(Dot, LUILibrary::Scaled(Step.bActive ? 3.0f : 2.0f), Step.bActive ? Gold : Style.Colors.TextFaint);
    Row.TextInBox(FVector2(Text, 0.0f), FVector2(Width, Line), Step.Title, Step.bActive ? Gold : Style.Colors.TextFaint);
    const float More = Text + LUILibrary::MeasureText(Step.Title) + LUILibrary::Scaled(8.0f);
    if (!Step.Text.IsEmpty() && More < Width)
    {
        Row.TextInBox(FVector2(More, 0.0f), FVector2(Width, Line), Step.Text, Style.Colors.TextMuted);
    }
    if (Step.Progress.IsSet())
    {
        const float Top = Line + LUILibrary::Scaled(1.0f);
        const float Low = Top + LUILibrary::Scaled(2.0f);
        Row.FillRect(FVector2(Text, Top), FVector2(Width, Low), Style.Colors.Line);
        Row.FillRect(FVector2(Text, Top), FVector2(LMathLibrary::Lerp(Text, Width, *Step.Progress), Low), Gold);
    }
}
