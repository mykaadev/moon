#include "ProjectBrowser/UI/SProjectBrowser.h"

#include "Application/MApplication.h"
#include "ProjectBrowser/Library/FProjectBrowser.h"
#include "ProjectBrowser/Library/FProjectBrowserText.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

void SProjectBrowser::DrawNewProjectView(FProjectBrowserData& Data, MApplication& Application)
{
    SUI::Space(4.0f);
    if (SUI::Button("‹ Projects"))
    {
        FProjectBrowser::SetView(Data, EBrowserView::Projects);
    }
    SUI::Tooltip("Back to projects");
    SUI::SameLine(10.0f);
    SUI::Title("New Project");
    SUI::Space(6.0f);

    if (Data.Templates.IsEmpty())
    {
        SUI::Message(EUITone::Error, FString::Format("No templates found in '{}/Templates'.", Data.EngineDirectory));
        return;
    }

    SUI::TextInFont("Template", EUIFont::Strong, EUITone::Muted);
    DrawTemplateGrid(Data);
    SUI::Space(8.0f);

    // The form on the left, what it makes on the right; one above the other in a narrow window
    const FVector2 Available = SUI::GetAvailableSize();
    const bool bStacked = Available.X < SUI::Scaled(StackedDetailsBelowWidth);
    const float FormWidth = bStacked ? Available.X : Available.X * 0.55f;

    DrawNewProjectForm(Data, Application, FVector2(FormWidth, bStacked ? Available.Y * 0.55f : Available.Y));
    if (!bStacked)
    {
        SUI::SameLine(16.0f);
    }
    DrawNewProjectPreview(Data);
}

void SProjectBrowser::DrawNewProjectForm(FProjectBrowserData& Data, MApplication& Application, FVector2 Size)
{
    const TResult<void> Check = FProjectBrowser::ValidateNewProject(Data);
    SUI::BeginPanel("Form", Size, EUISurface::Base, false);
    DrawNewProjectName(Data, Check);
    DrawNewProjectFolder(Data, Application);
    SUI::TextInFont("Description", EUIFont::Strong, EUITone::Muted);
    SUI::SameLine(4.0f);
    SUI::Text("(optional)", EUITone::Faint);
    FString Description = Data.NewProjectDescription;
    if (SUI::TextField("Description", Description, "One line about the game"))
    {
        FProjectBrowser::SetNewProjectDescription(Data, Description);
    }
    SUI::Space(8.0f);
    {
        const bool bBuilding = FProjectBrowser::IsBuilding(Data);
        const SUIDisabledScope Disabled(Check.IsError() || Data.NewProjectFolder.IsEmpty() || bBuilding);
        if (SUI::Button("Create Project", EUIButton::Primary))
        {
            FProjectBrowser::CreateProject(Data);
        }
        SUI::Tooltip(bBuilding ? "Create Project\nA build is running. Wait until it ends, or cancel it under Projects."
                               : "Create Project\nCopies the template into the folder. Open it from the list.");
    }
    SUI::SameLine();
    if (SUI::Button("Cancel"))
    {
        FProjectBrowser::SetView(Data, EBrowserView::Projects);
    }
    SUI::Tooltip("Cancel\nGoes back to the list of projects without making one.");
    SUI::EndPanel();
}

void SProjectBrowser::DrawNewProjectName(FProjectBrowserData& Data, const TResult<void>& Check)
{
    SUI::TextInFont("Name", EUIFont::Strong, EUITone::Muted);
    FString Name = Data.NewProjectName;
    if (SUI::TextField("Name", Name, "MyGame", EUIFont::Text, Check.IsError() ? EUITone::Error : EUITone::Normal))
    {
        FProjectBrowser::SetNewProjectName(Data, Name);
    }
    if (Check.IsError())
    {
        SUI::Icon(EUIIcon::CircleAlert, EUITone::Error);
        SUI::SameLine(6.0f);
        SUI::TextInFont(Check.GetError().Message, EUIFont::Small, EUITone::Error);
    }
    else
    {
        SUI::Icon(EUIIcon::Check, EUITone::Ok);
        SUI::SameLine(6.0f);
        SUI::TextInFont(FString::Format("Becomes the folder, module, executable and the class M{}Game.", Data.NewProjectName), EUIFont::Small, EUITone::Ok);
    }
    SUI::Space(4.0f);
}

void SProjectBrowser::DrawNewProjectFolder(FProjectBrowserData& Data, MApplication& Application)
{
    SUI::TextInFont("Folder", EUIFont::Strong, EUITone::Muted);
    static constexpr FStringView BrowseLabel = "Browse…";
    SUI::SetNextWidth(SUI::GetAvailableSize().X - SUI::GetButtonWidth(BrowseLabel) - SUI::GetItemSpacing().X);
    FString Folder = Data.NewProjectFolder;
    if (SUI::TextField("Folder", Folder, "", EUIFont::Mono))
    {
        FProjectBrowser::SetNewProjectFolder(Data, Folder);
    }
    SUI::SameLine();
    {
        const SUIDisabledScope Disabled(FProjectBrowser::IsChoosingFolder(Data));
        if (SUI::Button(BrowseLabel))
        {
            FProjectBrowser::BrowseNewProjectFolder(Data, Application);
        }
        SUI::Tooltip("Browse\nPicks the folder the new project goes in.");
    }
    SUI::Space(4.0f);
}

void SProjectBrowser::DrawNewProjectPreview(const FProjectBrowserData& Data)
{
    SUI::BeginPanel("Preview", FVector2(0.0f, 0.0f), EUISurface::Base, false);
    SUI::TextInFont("Will create", EUIFont::Strong, EUITone::Muted);
    const FString Tree = FProjectBrowserText::GetNewProjectTree(Data);
    int32 Lines = 1;
    for (const char Character : Tree)
    {
        Lines += Character == '\n' ? 1 : 0;
    }
    const float TreeHeight = SUI::GetLineHeight(EUIFont::Mono) * static_cast<float>(Lines) + SUI::Scaled(16.0f);
    SUI::BeginPanel("Tree", FVector2(0.0f, TreeHeight), EUISurface::Field);
    SUI::TextMono(Tree, EUITone::Normal);
    SUI::EndPanel();
    SUI::Space(4.0f);
    SUI::CommandLine(FProjectBrowserText::GetCreateCommand(Data));
    SUI::EndPanel();
}

void SProjectBrowser::DrawTemplatesView(FProjectBrowserData& Data)
{
    SUI::Space(4.0f);
    SUI::Title("Templates");
    SUI::TextWrapped("A new project starts as a copy of Shared and of one template folder, both in Engine/Templates. To make your own template, copy Blank and edit its Template.toml; it shows up here at once.", EUITone::Muted);
    SUI::Space(6.0f);

    // Cards at least 260 px wide fill the width
    const float Available = SUI::GetAvailableSize().X;
    const int32 Columns = GetCardColumns(Available, 260.0f);
    const float CardWidth = GetCardWidth(Available, Columns);
    for (int32 Index = 0; Index < Data.Templates.Num(); ++Index)
    {
        if (Index % Columns != 0)
        {
            SUI::SameLine(CardGap);
        }
        if (DrawTemplateDetails(Data, Data.Templates[Index], CardWidth))
        {
            FProjectBrowser::SelectTemplate(Data, Index);
            FProjectBrowser::SetView(Data, EBrowserView::NewProject);
        }
    }
    SUI::Space(6.0f);

    // How a template becomes a project
    const FStringView Rules = "While copying, __ProjectName__ in file and folder names becomes the project name, and the ProjectName, ProjectId and EngineDirectory placeholders inside files are filled in.";
    const float RulesHeight = SUI::MeasureTextHeight(Rules, Available - SUI::Scaled(24.0f)) + SUI::Scaled(20.0f);
    SUI::BeginPanel("Rules", FVector2(Available, RulesHeight), EUISurface::Panel);
    SUI::TextWrapped(Rules, EUITone::Muted);
    SUI::EndPanel();
}

bool SProjectBrowser::DrawTemplateDetails(const FProjectBrowserData& Data, const FProjectTemplate& Template, float Width)
{
    // A card with a larger picture, the folder, and a button that starts a project from it
    const float Padding = SUI::GetStyle().Metrics.WindowPadding.X;
    const float TextWidth = Width - SUI::Scaled(Padding) * 2.0f;
    const FString Folder = FProjectBrowserText::ShortenPath(Data, Template.Directory);
    const float Height = SUI::Scaled(Padding * 2.0f + 84.0f) + SUI::GetItemSpacing().Y * 5.0f + SUI::GetLineHeight(EUIFont::Strong)
        + SUI::MeasureTextHeight(Template.Description, TextWidth) + SUI::GetLineHeight(EUIFont::MonoSmall) + SUI::GetFieldHeight();

    SUI::BeginPanel(FString::Format("Template.{}", Template.Name), FVector2(Width, Height), EUISurface::Panel);
    {
        const SUICanvas Canvas("Picture", FVector2(SUI::GetAvailableSize().X, SUI::Scaled(84.0f)));
        DrawTemplatePicture(Canvas, Data, Template, FVector2::Zero(), Canvas.GetSize());
    }
    SUI::Heading(Template.Name);
    SUI::TextWrapped(Template.Description, EUITone::Muted);
    SUI::TextInFont(Folder, EUIFont::MonoSmall, EUITone::Faint);
    SUI::Tooltip(Template.Directory);
    const bool bUse = SUI::Button("New Project from Template");
    SUI::Tooltip(FString::Format("New Project from Template\nStarts a new project as a copy of {}.", Template.Name));
    SUI::EndPanel();
    return bUse;
}

void SProjectBrowser::DrawTemplatePicture(const SUICanvas& Canvas, const FProjectBrowserData& Data, const FProjectTemplate& Template,
    FVector2 Min, FVector2 Max)
{
    const TUniquePtr<MTexture>* const Picture = Data.Pictures.Find(Template.PictureFile);
    if (Picture != nullptr && Picture->IsValid())
    {
        // It fills the card: what is too high or too wide is cut evenly from both sides
        const FVector2 Size = (*Picture)->GetSize();
        const FVector2 Share = FVector2((Max.X - Min.X) / Size.X, (Max.Y - Min.Y) / Size.Y);
        const FVector2 Cut = (FVector2(1.0f, 1.0f) - Share / FMath::Max(Share.X, Share.Y)) * 0.5f;
        Canvas.ImagePart((*Picture)->GetUITextureId(), Min, Max, Cut, FVector2(1.0f, 1.0f) - Cut);
        return;
    }

    // A little ground and a hero on it, on the picture background
    Canvas.FillRect(Min, Max, SUI::GetStyle().Colors.Picture, SUI::Scaled(3.0f));
    const float Ground = SUI::Scaled(14.0f);
    Canvas.FillRect(FVector2(Min.X, Max.Y - Ground), Max, FColor::FromHex(0x323946));
    const float Hero = SUI::Scaled(14.0f);
    const float HeroLeft = Min.X + (Max.X - Min.X) * 0.44f;
    Canvas.FillRect(FVector2(HeroLeft, Max.Y - Ground - Hero), FVector2(HeroLeft + Hero, Max.Y - Ground),
        FColor::FromHex(0x6FA8FF), SUI::Scaled(2.0f));
}

int32 SProjectBrowser::GetCardColumns(float Available, float MinWidth)
{
    const float Gap = SUI::Scaled(CardGap);
    return FMath::Max(1, static_cast<int32>((Available + Gap) / (SUI::Scaled(MinWidth) + Gap)));
}

float SProjectBrowser::GetCardWidth(float Available, int32 Columns)
{
    return (Available - SUI::Scaled(CardGap) * static_cast<float>(Columns - 1)) / static_cast<float>(Columns);
}

void SProjectBrowser::DrawTemplateGrid(FProjectBrowserData& Data)
{
    // Cards at least 200 px wide, and at most 320, fill the width
    const float Available = SUI::GetAvailableSize().X;
    const int32 Columns = GetCardColumns(Available, 200.0f);
    const float CardWidth = FMath::Min(GetCardWidth(Available, Columns), SUI::Scaled(320.0f));
    for (int32 Index = 0; Index < Data.Templates.Num(); ++Index)
    {
        if (Index % Columns != 0)
        {
            SUI::SameLine(CardGap);
        }
        if (DrawTemplateCard(Data, Data.Templates[Index], Index == Data.SelectedTemplate, CardWidth))
        {
            FProjectBrowser::SelectTemplate(Data, Index);
        }
        SUI::Tooltip("Start a new project from this template.");
    }
}

bool SProjectBrowser::DrawTemplateCard(const FProjectBrowserData& Data, const FProjectTemplate& Template, bool bSelected, float Width)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Padding = SUI::Scaled(8.0f);
    const float PictureHeight = SUI::Scaled(64.0f);
    const float TextWidth = Width - Padding * 2.0f;
    const float DescriptionHeight = SUI::MeasureTextHeight(Template.Description, TextWidth);
    const float Height = Padding * 2.0f + PictureHeight + SUI::Scaled(6.0f) + SUI::GetLineHeight(EUIFont::Strong) + SUI::Scaled(4.0f) + DescriptionHeight;

    const SUICanvas Canvas(FString::Format("Template.{}", Template.Name), FVector2(Width, Height));
    const FVector2 Size = Canvas.GetSize();
    const float Rounding = SUI::Scaled(5.0f);
    Canvas.FillRect(FVector2::Zero(), Size, Canvas.IsHovered() ? Colors.Raised : Colors.Panel, Rounding);
    Canvas.StrokeRect(FVector2::Zero(), Size, bSelected ? Colors.Accent : Colors.LineSoft, bSelected ? SUI::Scaled(1.5f) : 1.0f, Rounding);

    const FVector2 PictureMax = FVector2(Size.X - Padding, Padding + PictureHeight);
    DrawTemplatePicture(Canvas, Data, Template, FVector2(Padding, Padding), PictureMax);

    const float NameTop = PictureMax.Y + SUI::Scaled(6.0f);
    {
        const SUIFontScope Strong(EUIFont::Strong);
        Canvas.Text(FVector2(Padding, NameTop), Template.Name, Colors.Text);
    }
    Canvas.TextWrapped(FVector2(Padding, NameTop + SUI::GetLineHeight(EUIFont::Strong) + SUI::Scaled(4.0f)), TextWidth,
        Template.Description, Colors.TextMuted);
    return Canvas.WasClicked();
}
