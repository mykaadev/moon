#include "AssetViewerPanel/UI/SAssetViewerPanel.h"

#include "Application/MApplication.h"
#include "AssetViewerPanel/Library/FAssetViewer.h"
#include "Common/Library/FEditorText.h"
#include "Common/UI/SMenuList.h"
#include "MEditor.h"
#include "Rendering/Library/FDebugShapes.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MTexture.h"
#include "Rendering/MWorldRenderer.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "ViewportPanel/Library/FViewport.h"
#include "ViewportPanel/Library/FViewportMenus.h"
#include "ViewportPanel/Library/FViewportNavigation.h"
#include "World/FScenePlane.h"

// The side of a square of the checker behind a picture, in UI pixels
static constexpr float CheckerSide = 12.0f;

SAssetViewerPanel::SAssetViewerPanel(MEditor& InEditor)
    : SEditorPanel(InEditor)
{
}

SAssetViewerPanel::~SAssetViewerPanel() = default;

void SAssetViewerPanel::OnStart()
{
    MApplication& Application = Editor.GetApplication();
    WorldRenderer = MakeUnique<MWorldRenderer>(Application.GetRenderAssets(), Application.GetRenderer());
    FAssetViewer::Start(Data, Editor);
}

void SAssetViewerPanel::OnStop()
{
    FAssetViewer::Stop(Data, Editor);
    Picture.Reset();
    WorldRenderer.Reset();
}

TArray<FUIPanelDesc> SAssetViewerPanel::MakeTabs()
{
    return {FUIPanelDesc{
        .Id = FString(FAssetViewer::PanelId),
        .Title = "Asset Viewer",
        .Group = "Assets",
        .Icon = EUIIcon::Package,
        .DefaultDock = EUIDock::Center,
        .Draw = [this]()
    {
        Draw();
    },
    }};
}

void SAssetViewerPanel::Draw()
{
    const TSharedPtr<const FMeshData> Mesh = FAssetViewer::FindMesh(Data, Editor);
    DrawBar(Mesh.Get());

    // The picture
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FVector2 Size = SUI::GetAvailableSize();
    const SUICanvas Canvas("AssetViewerPicture", Size);
    if (!Data.Asset.IsValid() || !Data.Preview.IsValid())
    {
        DrawFlat(Canvas);
        return;
    }
    FAssetViewer::BeginFrame(Data, Editor, Size, SUI::GetPixelDensity());
    bDrawn = true;
    if (Picture.IsValid())
    {
        Canvas.Image(Picture->GetUITextureId(), FVector2::Zero(), Size);
    }

    // The words over it: the sockets' names, then the report
    if (Mesh.IsValid())
    {
        FDebugShapes::DrawTexts(Data.Shapes, TOptional<FCameraView>(Data.View.GetPane().View.GetCameraView()), Canvas,
            Editor.GetApplication().GetUI().GetToolFont(EUIFont::MonoSmall));
        DrawReport(Canvas, *Mesh);
    }
    else
    {
        Canvas.Text({SUI::Scaled(8.0f), SUI::Scaled(6.0f)}, "reading\xE2\x80\xA6", Colors.TextFaint);
    }
    HandleMouse(Canvas);
}

void SAssetViewerPanel::DrawFlat(const SUICanvas& Canvas)
{
    // A texture's picture fitted in the middle, else one line saying what there is to do
    const FVector2 Size = Canvas.GetSize();
    const TSharedPtr<MTexture> Shown = FAssetViewer::FindPicture(Data, Editor);
    if (Shown.IsValid() && Shown->GetSize().X > 0.0f && Shown->GetSize().Y > 0.0f)
    {
        const float Margin = SUI::Scaled(16.0f);
        const float Scale = FMath::Min((Size.X - Margin * 2.0f) / Shown->GetSize().X, (Size.Y - Margin * 2.0f) / Shown->GetSize().Y);
        const FVector2 Fitted = Shown->GetSize() * FMath::Max(Scale, 0.0f);
        const FVector2 At{FMath::Round((Size.X - Fitted.X) * 0.5f), FMath::Round((Size.Y - Fitted.Y) * 0.5f)};
        DrawChecker(Canvas, At, At + Fitted);
        Canvas.Image(Shown->GetUITextureId(), At, At + Fitted);
        return;
    }
    const FStringView Hint = !Data.Asset.IsValid() ? FStringView("Double-click an asset in the Content Browser to open it.")
                                                   : (Data.Type == EAssetType::Sound ? FStringView("Press Play to hear it.") : FStringView("No preview yet."));
    Canvas.Text({FMath::Round((Size.X - SUI::MeasureText(Hint)) * 0.5f), FMath::Round(Size.Y * 0.5f)}, Hint,
        SUI::GetStyle().Colors.TextFaint);
}

void SAssetViewerPanel::DrawChecker(const SUICanvas& Canvas, FVector2 Min, FVector2 Max)
{
    // Squares of two shades, so see-through parts of a picture show
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Side = SUI::Scaled(CheckerSide);
    for (float Y = Min.Y; Y < Max.Y; Y += Side)
    {
        for (float X = Min.X; X < Max.X; X += Side)
        {
            const bool bLight = static_cast<int32>((X - Min.X) / Side + (Y - Min.Y) / Side) % 2 == 0;
            Canvas.FillRect({X, Y}, {FMath::Min(X + Side, Max.X), FMath::Min(Y + Side, Max.Y)}, bLight ? Colors.Chrome : Colors.Base);
        }
    }
}

void SAssetViewerPanel::DrawBar(const FMeshData* Mesh)
{
    const FString Title = FAssetViewer::GetTitle(Data, Editor);
    const FUIColors& Colors = SUI::GetStyle().Colors;
    SUI::Text(Title.IsEmpty() ? FStringView("No asset") : FStringView(Title), Title.IsEmpty() ? EUITone::Faint : EUITone::Normal);
    if (Mesh != nullptr && !Mesh->Warnings.IsEmpty())
    {
        SUI::SameLine();
        const FString Warnings = FString::FormatCount(Mesh->Warnings.Num(), "warning", "warnings");
        if (SUI::ToggleChip("AssetViewer.Warnings", Warnings, Colors.Warning, bShowWarnings))
        {
            bShowWarnings = !bShowWarnings;
        }
    }
    if (Data.Type == EAssetType::Sound && Data.Asset.IsValid())
    {
        SUI::SameLine();
        if (SUI::Button("Play", EUIButton::Ghost))
        {
            SMenuList::Notify(FAssetViewer::PlaySound(Data, Editor));
        }
        SUI::Tooltip("Plays the sound once");
    }
    if (!Data.Preview.IsValid())
    {
        return;
    }
    const FString ShowLabel = FString::Format("Show  {}", SUI::IconText(EUIIcon::ChevronDown));
    SUI::SameLine();
    SUI::AlignRight(SUI::GetButtonWidth(ShowLabel));
    if (SUI::Button(ShowLabel, EUIButton::Ghost))
    {
        SUI::OpenPopupMenu("AssetViewer.Show");
    }
    if (SUI::BeginPopupMenu("AssetViewer.Show"))
    {
        const auto Run = [this](const FMenuItem& Item, const FMenuChoice& Choice)
        {
            return FAssetViewer::RunMenuItem(Data, Editor, Item, Choice);
        };
        const TArray<FMenuItem> Items = FAssetViewer::BuildShowMenu(Data, Editor);
        SMenuList::DrawAndRun(Items, Run);
        SUI::EndPopupMenu();
    }
}

void SAssetViewerPanel::HandleMouse(const SUICanvas& Canvas)
{
    // The mouse moves the view, the left button orbiting without Alt. F over the picture fits the mesh again and runs no command
    FViewportInput Input = FViewportNavigation::ReadInput(Canvas, Editor);
    Input.bAlt = true;
    if (Input.bDraggingLeft || Input.bDraggingRight || Input.bDraggingMiddle)
    {
        Editor.HoldShortcuts();
    }
    if (Canvas.IsHovered())
    {
        Editor.HoldShortcut("F");
    }
    FAssetViewer::HandleInput(Data, Editor, Input, Canvas.IsHovered() && SUI::IsShortcutPressed("F"));
    FViewportNavigation::HoldMouse(Data.View, Editor, Input);
}

void SAssetViewerPanel::DrawReport(const SUICanvas& Canvas, const FMeshData& Mesh)
{
    // One line each, then the warnings' table while it is open
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUIFontScope Font(EUIFont::MonoSmall);
    const float LineHeight = SUI::GetLineHeight(EUIFont::MonoSmall);
    FVector2 At{SUI::Scaled(8.0f), SUI::Scaled(6.0f)};
    for (const FString& Line : FEditorText::DescribeMesh(Mesh))
    {
        Canvas.Text(At, Line, Colors.Text);
        At.Y += LineHeight;
    }
    if (!bShowWarnings)
    {
        return;
    }

    // The table: a row each, on alternating shades
    const float Width = Canvas.GetSize().X - At.X * 2.0f;
    for (int32 Index = 0; Index < Mesh.Warnings.Num(); ++Index)
    {
        Canvas.FillRect({At.X, At.Y}, {At.X + Width, At.Y + LineHeight},
            Index % 2 == 0 ? Colors.Chrome.WithAlpha(215) : Colors.Base.WithAlpha(215));
        Canvas.Text({At.X + SUI::Scaled(4.0f), At.Y}, Mesh.Warnings[Index], Colors.TextFaint);
        At.Y += LineHeight;
    }
}

void SAssetViewerPanel::Render(MRenderer& Renderer)
{
    // Only while the panel shows
    if (!bDrawn)
    {
        return;
    }
    bDrawn = false;
    const FVector2 PictureSize{FMath::Floor(Data.View.GetPane().PictureSize.X), FMath::Floor(Data.View.GetPane().PictureSize.Y)};
    if (PictureSize.X < 1.0f || PictureSize.Y < 1.0f || !Data.Preview.IsValid())
    {
        return;
    }
    if (!Renderer.FitRenderTarget(Picture, PictureSize))
    {
        return;
    }

    // The mesh in the view mode, then its collision, sockets and box and the grid on the ground
    const ESceneViewMode Mode = FRenderViews::FindMode(FViewportMenus::GetMode(Editor));
    Renderer.SetRenderTarget(Picture.Get());
    Renderer.Clear(FRenderViews::GetBackground(Mode, SUI::GetStyle().Colors.Base));
    Renderer.SetCamera(FCameraView());
    const FRenderFrame Frame = FAssetViewer::MakeFrame(Data, Editor, Mode, SUI::GetStyle().Colors.LineSoft);
    WorldRenderer->DrawMeshes(*Data.Preview, Frame);
    WorldRenderer->DrawDebug(Frame);
    Renderer.SetRenderTarget(nullptr);
}
