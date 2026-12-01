#include "EditorStatusBar.h"

#include "Application/Application.h"
#include "AssetRegistry.h"
#include "Assets/AssetManager.h"
#include "Editor.h"
#include "FileSystem/FileSystem.h"
#include "FileSystem/Path.h"
#include "LevelDocument.h"
#include "ProjectBuildTask.h"
#include "UI/UI.h"
#include "UI/UICanvas.h"

// The bar's height, in pixels before scaling
static constexpr float BarHeight = 22.0f;

SEditorStatusBar::SEditorStatusBar(MEditor& InEditor)
    : Editor(InEditor)
{
    Branch = FindBranch(FPath::GetDirectory(FPath::Normalize(Editor.GetApplication().GetAssets().GetRegistry().GetContentDirectory())));
}

void SEditorStatusBar::Draw()
{
    if (SUI::BeginBottomBar("StatusBar", BarHeight, EUISurface::Chrome))
    {
        // What the editor does now, in a chip of its color
        const FUIColors& Colors = SUI::GetStyle().Colors;
        FString State = "Ready";
        FColor Background = Colors.ChipAccent;
        FColor Foreground = Colors.ChipAccentText;
        if (const MProjectBuildTask* const Build = Editor.GetBuild(); Build != nullptr && Build->IsBuilding())
        {
            State = FString::Format("Building {:.0f}%", Build->GetProgress() * 100.0f);
        }
        else if (Build != nullptr && Build->GetState() == MProjectBuildTask::EState::Failed)
        {
            State = "Build failed";
            Background = Colors.ChipError;
            Foreground = Colors.ChipErrorText;
        }
        else if (Editor.IsPlaying())
        {
            State = Editor.IsPaused() ? "Paused" : "Playing";
            Background = Colors.ChipWarning;
            Foreground = Colors.ChipWarningText;
        }
        {
            const SUIFontScope Font(EUIFont::Small);
            const float Width = SUI::MeasureText(State, EUIFont::Small) + SUI::Scaled(14.0f);
            const SUICanvas Chip("StatusBar.State", {Width, SUI::Scaled(BarHeight - 6.0f)});
            const FVector2 Size = Chip.GetSize();
            Chip.FillRect({0.0f, 0.0f}, Size, Background, SUI::Scaled(3.0f));
            Chip.Text({SUI::Scaled(7.0f), (Size.Y - SUI::GetLineHeight(EUIFont::Small)) * 0.5f}, State, Foreground);
        }

        // The level and its entities, then the editor's build and the branch at the end
        SUI::SameLine(10.0f);
        // The level's settings object is not one of the entities people placed
        const int32 Entities = Editor.GetTransactions().GetWorld().GetEntityCount() - (Editor.GetLevel().GetSettings().IsValid() ? 1 : 0);
        SUI::TextInFont(FString::Format("{} \xC2\xB7 {} {}", Editor.GetLevel().GetName(), Entities, Entities == 1 ? "entity" : "entities"), EUIFont::Small, EUITone::Muted);
        const FString BuildText = GetBuildText();
        const float EndWidth = SUI::MeasureText(BuildText, EUIFont::Small) + (Branch.IsEmpty() ? 0.0f : SUI::MeasureText(Branch, EUIFont::MonoSmall) + SUI::Scaled(30.0f)) + SUI::Scaled(8.0f);
        SUI::SameLine();
        SUI::AlignRight(EndWidth);
        SUI::TextInFont(BuildText, EUIFont::Small, EUITone::Faint);
        SUI::Tooltip("The configuration and the compiler that built this editor");
        if (!Branch.IsEmpty())
        {
            SUI::SameLine(16.0f);
            SUI::TextInFont(Branch, EUIFont::MonoSmall, EUITone::Muted);
            SUI::Tooltip("The branch of the project's repository");
        }
    }
    SUI::EndBottomBar();
}

FString SEditorStatusBar::GetBuildText()
{
#if ENGINE_BUILD_DEBUG
    static constexpr FStringView Configuration = "Debug";
#elif ENGINE_BUILD_SHIPPING
    static constexpr FStringView Configuration = "Shipping";
#else
    static constexpr FStringView Configuration = "Development";
#endif
#if defined(__clang__)
    return FString::Format("{} \xC2\xB7 Clang {}.{}", Configuration, __clang_major__, __clang_minor__);
#elif defined(__GNUC__)
    return FString::Format("{} \xC2\xB7 GCC {}.{}", Configuration, __GNUC__, __GNUC_MINOR__);
#else
    return FString(Configuration);
#endif
}

FString SEditorStatusBar::FindBranch(FStringView Directory)
{
    // The nearest .git/HEAD above the folder: "ref: refs/heads/<branch>", or a commit when detached
    FString Folder(Directory);
    for (int32 Depth = 0; Depth < 16 && !Folder.IsEmpty(); ++Depth)
    {
        const FString Head = FPath::Combine(Folder, ".git/HEAD");
        if (FFileSystem::IsFile(Head))
        {
            const TResult<FString> Text = FFileSystem::ReadTextFile(Head);
            if (Text.IsError())
            {
                return FString();
            }
            const FString Line = Text->TrimStartAndEnd();
            static constexpr FStringView Prefix = "ref: refs/heads/";
            return Line.StartsWith(Prefix) ? Line.Mid(Prefix.Len()) : Line.Left(8);
        }
        const FString Parent = FPath::GetDirectory(Folder);
        if (Parent == Folder)
        {
            break;
        }
        Folder = Parent;
    }
    return FString();
}
