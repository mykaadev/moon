#include "Launcher/ProjectBrowser/Widgets/WProjectBrowserWidget.h"

#include "Application/Objects/MApplication.h"
#include "Launcher/ProjectBrowser/Libraries/LProjectBrowserLibrary.h"
#include "Launcher/ProjectBrowser/Libraries/LProjectBrowserTextLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"

void WProjectBrowserWidget::DrawNewProjectView(FProjectBrowserData& Data, MApplication& Application)
{
    LUILibrary::Space(4.0f);
    if (LUILibrary::Button("‹ Projects"))
    {
        LProjectBrowserLibrary::SetView(Data, EBrowserView::Projects);
    }
    LUILibrary::Tooltip("Back to projects");
    LUILibrary::SameLine(10.0f);
    LUILibrary::Title("New Project");
    LUILibrary::Space(6.0f);

    if (Data.Templates.IsEmpty())
    {
        LUILibrary::Message(EUITone::Error, FString::Format("No templates found in '{}/Templates'.", Data.EngineDirectory));
        return;
    }

    LUILibrary::TextInFont("Template", EUIFont::Strong, EUITone::Muted);
    DrawTemplateGrid(Data);
    LUILibrary::Space(8.0f);

    // The form on the left, what it makes on the right; one above the other in a narrow window
    const FVector2 Available = LUILibrary::GetAvailableSize();
    const bool bStacked = Available.X < LUILibrary::Scaled(StackedDetailsBelowWidth);
    const float FormWidth = bStacked ? Available.X : Available.X * 0.55f;

    DrawNewProjectForm(Data, Application, FVector2(FormWidth, bStacked ? Available.Y * 0.55f : Available.Y));
    if (!bStacked)
    {
        LUILibrary::SameLine(16.0f);
    }
    DrawNewProjectPreview(Data);
}

void WProjectBrowserWidget::DrawNewProjectForm(FProjectBrowserData& Data, MApplication& Application, FVector2 Size)
{
    const TResult<void> Check = LProjectBrowserLibrary::ValidateNewProject(Data);
    LUILibrary::BeginPanel("Form", Size, EUISurface::Base, false);
    DrawNewProjectName(Data, Check);
    DrawNewProjectFolder(Data, Application);
    LUILibrary::TextInFont("Description", EUIFont::Strong, EUITone::Muted);
    LUILibrary::SameLine(4.0f);
    LUILibrary::Text("(optional)", EUITone::Faint);
    FString Description = Data.NewProjectDescription;
    if (LUILibrary::TextField("Description", Description, "One line about the game"))
    {
        LProjectBrowserLibrary::SetNewProjectDescription(Data, Description);
    }
    LUILibrary::Space(8.0f);
    {
        const bool bBuilding = LProjectBrowserLibrary::IsBuilding(Data);
        const MUIDisabledScope Disabled(Check.IsError() || Data.NewProjectFolder.IsEmpty() || bBuilding);
        if (LUILibrary::Button("Create Project", EUIButton::Primary))
        {
            LProjectBrowserLibrary::CreateProject(Data);
        }
        LUILibrary::Tooltip(bBuilding ? "Create Project\nA build is running. Wait until it ends, or cancel it under Projects."
                               : "Create Project\nCopies the template into the folder. Open it from the list.");
    }
    LUILibrary::SameLine();
    if (LUILibrary::Button("Cancel"))
    {
        LProjectBrowserLibrary::SetView(Data, EBrowserView::Projects);
    }
    LUILibrary::Tooltip("Cancel\nGoes back to the list of projects without making one.");
    LUILibrary::EndPanel();
}

void WProjectBrowserWidget::DrawNewProjectName(FProjectBrowserData& Data, const TResult<void>& Check)
{
    LUILibrary::TextInFont("Name", EUIFont::Strong, EUITone::Muted);
    FString Name = Data.NewProjectName;
    if (LUILibrary::TextField("Name", Name, "MyGame", EUIFont::Text, Check.IsError() ? EUITone::Error : EUITone::Normal))
    {
        LProjectBrowserLibrary::SetNewProjectName(Data, Name);
    }
    if (Check.IsError())
    {
        LUILibrary::Icon(EUIIcon::CircleAlert, EUITone::Error);
        LUILibrary::SameLine(6.0f);
        LUILibrary::TextInFont(Check.GetError().Message, EUIFont::Small, EUITone::Error);
    }
    else
    {
        LUILibrary::Icon(EUIIcon::Check, EUITone::Ok);
        LUILibrary::SameLine(6.0f);
        LUILibrary::TextInFont("Becomes the name of the folder and of the programs.", EUIFont::Small, EUITone::Ok);
    }
    LUILibrary::Space(4.0f);
}

void WProjectBrowserWidget::DrawNewProjectFolder(FProjectBrowserData& Data, MApplication& Application)
{
    LUILibrary::TextInFont("Folder", EUIFont::Strong, EUITone::Muted);
    static constexpr FStringView BrowseLabel = "Browse…";
    LUILibrary::SetNextWidth(LUILibrary::GetAvailableSize().X - LUILibrary::GetButtonWidth(BrowseLabel) - LUILibrary::GetItemSpacing().X);
    FString Folder = Data.NewProjectFolder;
    if (LUILibrary::TextField("Folder", Folder, "", EUIFont::Mono))
    {
        LProjectBrowserLibrary::SetNewProjectFolder(Data, Folder);
    }
    LUILibrary::SameLine();
    {
        const MUIDisabledScope Disabled(LProjectBrowserLibrary::IsChoosingFolder(Data));
        if (LUILibrary::Button(BrowseLabel))
        {
            LProjectBrowserLibrary::BrowseNewProjectFolder(Data, Application);
        }
        LUILibrary::Tooltip("Browse\nPicks the folder the new project goes in.");
    }
    LUILibrary::Space(4.0f);
}

void WProjectBrowserWidget::DrawNewProjectPreview(const FProjectBrowserData& Data)
{
    LUILibrary::BeginPanel("Preview", FVector2(0.0f, 0.0f), EUISurface::Base, false);
    LUILibrary::TextInFont("Will create", EUIFont::Strong, EUITone::Muted);
    const FString Tree = LProjectBrowserTextLibrary::GetNewProjectTree(Data);
    int32 Lines = 1;
    for (const char Character : Tree)
    {
        Lines += Character == '\n' ? 1 : 0;
    }
    const float TreeHeight = LUILibrary::GetLineHeight(EUIFont::Mono) * static_cast<float>(Lines) + LUILibrary::Scaled(16.0f);
    LUILibrary::BeginPanel("Tree", FVector2(0.0f, TreeHeight), EUISurface::Field);
    LUILibrary::TextMono(Tree, EUITone::Normal);
    LUILibrary::EndPanel();
    LUILibrary::Space(4.0f);
    LUILibrary::CommandLine(LProjectBrowserTextLibrary::GetCreateCommand(Data));
    LUILibrary::EndPanel();
}

void WProjectBrowserWidget::DrawTemplatesView(FProjectBrowserData& Data)
{
    LUILibrary::Space(4.0f);
    LUILibrary::Title("Templates");
    LUILibrary::TextWrapped("A new project starts as a copy of Shared and of one template folder, both in Engine/Templates. To make your own template, copy Blank and edit its Template.toml; it shows up here at once.", EUITone::Muted);
    LUILibrary::Space(6.0f);

    // Cards at least 260 px wide fill the width
    const float Available = LUILibrary::GetAvailableSize().X;
    const int32 Columns = GetCardColumns(Available, 260.0f);
    const float CardWidth = GetCardWidth(Available, Columns);
    for (int32 Index = 0; Index < Data.Templates.Num(); ++Index)
    {
        if (Index % Columns != 0)
        {
            LUILibrary::SameLine(CardGap);
        }
        if (DrawTemplateDetails(Data, Data.Templates[Index], CardWidth))
        {
            LProjectBrowserLibrary::SelectTemplate(Data, Index);
            LProjectBrowserLibrary::SetView(Data, EBrowserView::NewProject);
        }
    }
    LUILibrary::Space(6.0f);

    // How a template becomes a project
    const FStringView Rules = "While copying, __ProjectName__ in file and folder names becomes the project name, and the ProjectName, ProjectId and EngineDirectory placeholders inside files are filled in.";
    const float RulesHeight = LUILibrary::MeasureTextHeight(Rules, Available - LUILibrary::Scaled(24.0f)) + LUILibrary::Scaled(20.0f);
    LUILibrary::BeginPanel("Rules", FVector2(Available, RulesHeight), EUISurface::Panel);
    LUILibrary::TextWrapped(Rules, EUITone::Muted);
    LUILibrary::EndPanel();
}

bool WProjectBrowserWidget::DrawTemplateDetails(const FProjectBrowserData& Data, const FProjectTemplate& Template, float Width)
{
    // A card with a larger picture, the folder, and a button that starts a project from it
    const float Padding = LUILibrary::GetStyle().Metrics.WindowPadding.X;
    const float TextWidth = Width - LUILibrary::Scaled(Padding) * 2.0f;
    const FString Folder = LProjectBrowserTextLibrary::ShortenPath(Data, Template.Directory);
    const float Height = LUILibrary::Scaled(Padding * 2.0f + 84.0f) + LUILibrary::GetItemSpacing().Y * 5.0f + LUILibrary::GetLineHeight(EUIFont::Strong)
        + LUILibrary::MeasureTextHeight(Template.Description, TextWidth) + LUILibrary::GetLineHeight(EUIFont::MonoSmall) + LUILibrary::GetFieldHeight();

    LUILibrary::BeginPanel(FString::Format("Template.{}", Template.Name), FVector2(Width, Height), EUISurface::Panel);
    {
        const WUICanvasWidget Canvas("Picture", FVector2(LUILibrary::GetAvailableSize().X, LUILibrary::Scaled(84.0f)));
        DrawTemplatePicture(Canvas, Data, Template, FVector2::Zero(), Canvas.GetSize());
    }
    LUILibrary::Heading(Template.Name);
    LUILibrary::TextWrapped(Template.Description, EUITone::Muted);
    LUILibrary::TextInFont(Folder, EUIFont::MonoSmall, EUITone::Faint);
    LUILibrary::Tooltip(Template.Directory);
    const bool bUse = LUILibrary::Button("New Project from Template");
    LUILibrary::Tooltip(FString::Format("New Project from Template\nStarts a new project as a copy of {}.", Template.Name));
    LUILibrary::EndPanel();
    return bUse;
}

void WProjectBrowserWidget::DrawTemplatePicture(const WUICanvasWidget& Canvas, const FProjectBrowserData& Data, const FProjectTemplate& Template,
    FVector2 Min, FVector2 Max)
{
    const TUniquePtr<ATextureAsset>* const Picture = Data.Pictures.Find(Template.PictureFile);
    if (Picture != nullptr && Picture->IsValid())
    {
        // It fills the card: what is too high or too wide is cut evenly from both sides
        const FVector2 Size = (*Picture)->GetSize();
        const FVector2 Share = FVector2((Max.X - Min.X) / Size.X, (Max.Y - Min.Y) / Size.Y);
        const FVector2 Cut = (FVector2(1.0f, 1.0f) - Share / LMathLibrary::Max(Share.X, Share.Y)) * 0.5f;
        Canvas.ImagePart((*Picture)->GetUITextureId(), Min, Max, Cut, FVector2(1.0f, 1.0f) - Cut);
        return;
    }

    // A little ground and a hero on it, on the picture background
    Canvas.FillRect(Min, Max, LUILibrary::GetStyle().Colors.Picture, LUILibrary::Scaled(3.0f));
    const float Ground = LUILibrary::Scaled(14.0f);
    Canvas.FillRect(FVector2(Min.X, Max.Y - Ground), Max, FColor::FromHex(0x323946));
    const float Hero = LUILibrary::Scaled(14.0f);
    const float HeroLeft = Min.X + (Max.X - Min.X) * 0.44f;
    Canvas.FillRect(FVector2(HeroLeft, Max.Y - Ground - Hero), FVector2(HeroLeft + Hero, Max.Y - Ground),
        FColor::FromHex(0x6FA8FF), LUILibrary::Scaled(2.0f));
}

int32 WProjectBrowserWidget::GetCardColumns(float Available, float MinWidth)
{
    const float Gap = LUILibrary::Scaled(CardGap);
    return LMathLibrary::Max(1, static_cast<int32>((Available + Gap) / (LUILibrary::Scaled(MinWidth) + Gap)));
}

float WProjectBrowserWidget::GetCardWidth(float Available, int32 Columns)
{
    return (Available - LUILibrary::Scaled(CardGap) * static_cast<float>(Columns - 1)) / static_cast<float>(Columns);
}

void WProjectBrowserWidget::DrawTemplateGrid(FProjectBrowserData& Data)
{
    // Cards at least 200 px wide, and at most 320, fill the width
    const float Available = LUILibrary::GetAvailableSize().X;
    const int32 Columns = GetCardColumns(Available, 200.0f);
    const float CardWidth = LMathLibrary::Min(GetCardWidth(Available, Columns), LUILibrary::Scaled(320.0f));
    for (int32 Index = 0; Index < Data.Templates.Num(); ++Index)
    {
        if (Index % Columns != 0)
        {
            LUILibrary::SameLine(CardGap);
        }
        if (DrawTemplateCard(Data, Data.Templates[Index], Index == Data.SelectedTemplate, CardWidth))
        {
            LProjectBrowserLibrary::SelectTemplate(Data, Index);
        }
        LUILibrary::Tooltip("Start a new project from this template.");
    }
}

bool WProjectBrowserWidget::DrawTemplateCard(const FProjectBrowserData& Data, const FProjectTemplate& Template, bool bSelected, float Width)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const float Padding = LUILibrary::Scaled(8.0f);
    const float PictureHeight = LUILibrary::Scaled(64.0f);
    const float TextWidth = Width - Padding * 2.0f;
    const float DescriptionHeight = LUILibrary::MeasureTextHeight(Template.Description, TextWidth);
    const float Height = Padding * 2.0f + PictureHeight + LUILibrary::Scaled(6.0f) + LUILibrary::GetLineHeight(EUIFont::Strong) + LUILibrary::Scaled(4.0f) + DescriptionHeight;

    const WUICanvasWidget Canvas(FString::Format("Template.{}", Template.Name), FVector2(Width, Height));
    const FVector2 Size = Canvas.GetSize();
    const float Rounding = LUILibrary::Scaled(5.0f);
    Canvas.FillRect(FVector2::Zero(), Size, Canvas.IsHovered() ? Colors.Raised : Colors.Panel, Rounding);
    Canvas.StrokeRect(FVector2::Zero(), Size, bSelected ? Colors.Accent : Colors.LineSoft, bSelected ? LUILibrary::Scaled(1.5f) : 1.0f, Rounding);

    const FVector2 PictureMax = FVector2(Size.X - Padding, Padding + PictureHeight);
    DrawTemplatePicture(Canvas, Data, Template, FVector2(Padding, Padding), PictureMax);

    const float NameTop = PictureMax.Y + LUILibrary::Scaled(6.0f);
    {
        const MUIFontScope Strong(EUIFont::Strong);
        Canvas.Text(FVector2(Padding, NameTop), Template.Name, Colors.Text);
    }
    Canvas.TextWrapped(FVector2(Padding, NameTop + LUILibrary::GetLineHeight(EUIFont::Strong) + LUILibrary::Scaled(4.0f)), TextWidth,
        Template.Description, Colors.TextMuted);
    return Canvas.WasClicked();
}
