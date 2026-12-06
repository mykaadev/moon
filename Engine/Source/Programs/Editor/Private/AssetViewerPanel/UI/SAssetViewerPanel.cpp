#include "AssetViewerPanel/UI/SAssetViewerPanel.h"

#include "Application/MApplication.h"
#include "AssetViewerPanel/Library/FAssetViewer.h"
#include "Common/UI/SMenuList.h"
#include "Debug/MDebugDraw.h"
#include "MEditor.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MTexture.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "ViewportPanel/Library/FViewport.h"
#include "ViewportPanel/Library/FViewportNavigation.h"
#include "World/FScenePlane.h"
#include "World/MWorldRenderer.h"

SAssetViewerPanel::SAssetViewerPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

SAssetViewerPanel::~SAssetViewerPanel() = default;

void SAssetViewerPanel::Start()
{
    MApplication& Application = Editor.GetApplication();
    WorldRenderer = MakeUnique<MWorldRenderer>(Application.GetAssets());
    FAssetViewer::Start(Data, Editor);
    Application.GetUI().GetPanels().Register({
        .Id = FString(FAssetViewer::PanelId),
        .Title = "Asset Viewer",
        .Group = "Assets",
        .Icon = EUIIcon::Package,
        .DefaultDock = EUIDock::Center,
        .Draw = [this]()
        {
            Draw();
        },
    });
}

void SAssetViewerPanel::Stop()
{
    FAssetViewer::Stop(Data, Editor);
    Editor.GetApplication().GetUI().GetPanels().Unregister(FAssetViewer::PanelId);
    Picture.Reset();
    WorldRenderer.Reset();
}

void SAssetViewerPanel::Draw()
{
    // The bar: the asset's name, then the Show menu at the right
    const FString Title = FAssetViewer::GetTitle(Data, Editor);
    SUI::Text(Title.IsEmpty() ? FStringView("No asset") : FStringView(Title), Title.IsEmpty() ? EUITone::Faint : EUITone::Normal);
    const FString ShowLabel = FString::Format("Show  {}", SUI::IconText(EUIIcon::ChevronDown));
    SUI::SameLine();
    SUI::AlignRight(SUI::GetButtonWidth(ShowLabel));
    if (SUI::Button(ShowLabel, EUIButton::Ghost))
    {
        SUI::OpenPopupMenu("AssetViewer.Show");
    }
    if (SUI::BeginPopupMenu("AssetViewer.Show"))
    {
        const TArray<FMenuItem> Items = FAssetViewer::BuildShowMenu(Data, Editor);
        const FMenuChoice Choice = SMenuList::Draw(Items);
        if (Choice.IsSet())
        {
            const FMenus::FRunResult Result = FAssetViewer::RunMenuItem(Data, Editor, Items[Choice.Index], Choice);
            if (!Result.Message.IsEmpty())
            {
                SUI::Notify(Result.Kind, Result.Message);
            }
        }
        SUI::EndPopupMenu();
    }

    // The picture
    const FVector2 Size = SUI::GetAvailableSize();
    const SUICanvas Canvas("AssetViewerPicture", Size);
    FAssetViewer::BeginFrame(Data, Editor, Size, SUI::GetPixelDensity());
    bDrawn = true;
    if (Picture.IsValid())
    {
        Canvas.Image(Picture->GetUITextureId(), FVector2::Zero(), Size);
    }
    const FUIColors& Colors = SUI::GetStyle().Colors;
    if (!Data.Asset.IsValid())
    {
        const FStringView Hint = "Double-click a mesh in the Content Browser, or run asset.view.";
        Canvas.Text({FMath::Round((Size.X - SUI::MeasureText(Hint)) * 0.5f), FMath::Round(Size.Y * 0.5f)}, Hint, Colors.TextFaint);
        return;
    }

    // The words over it: the report, and the sockets' names
    const TSharedPtr<const FMeshData> Mesh = FAssetViewer::FindMesh(Data, Editor);
    const MDebugDraw* const Debug = Editor.GetApplication().GetSession().GetSubsystem<MDebugDraw>();
    Data.Shapes = Mesh.IsValid() ? FAssetViewer::GetShapes(*Mesh, Debug, Data.View.bShowBounds) : TArray<FDebugShape>();
    if (Mesh.IsValid())
    {
        DrawReport(Canvas, *Mesh);
        if (Debug != nullptr && Debug->IsShown(FRenderViews::SocketsCategory))
        {
            const SUIFontScope Font(EUIFont::MonoSmall);
            for (const FOverlayText& Label : FAssetViewer::GetSocketLabels(Data, *Mesh, Colors.Text))
            {
                Canvas.Text(Label.Position + FVector2{SUI::Scaled(6.0f), SUI::Scaled(-6.0f)}, Label.Text, Label.Color);
            }
        }
    }
    else
    {
        Canvas.Text({SUI::Scaled(8.0f), SUI::Scaled(6.0f)}, "reading\xE2\x80\xA6", Colors.TextFaint);
    }

    // The mouse moves the view as in the viewport, the left button orbiting without Alt; F fits the mesh again
    MInput& Devices = Editor.GetApplication().GetInput();
    const FViewportInput Input{
        .Mouse = Canvas.GetMousePosition(),
        .Delta = Devices.IsMouseCaptured() ? Devices.GetMouseMotion() : Canvas.GetMouseDelta(),
        .Wheel = Canvas.GetWheel(),
        .bDraggingLeft = Canvas.IsDragging(EUIMouseButton::Left),
        .bDraggingRight = Canvas.IsDragging(EUIMouseButton::Right),
        .bDraggingMiddle = Canvas.IsDragging(EUIMouseButton::Middle),
        .bAlt = true,
    };
    const bool bDragging = Input.bDraggingLeft || Input.bDraggingRight || Input.bDraggingMiddle;
    if (bDragging)
    {
        Editor.HoldShortcuts();
    }
    FAssetViewer::HandleInput(Data, Editor, Input, Canvas.IsHovered() && SUI::IsShortcutPressed("F"));
    if (FViewportNavigation::WantsMouseCapture(Data.View, Input))
    {
        Devices.CaptureMouse();
    }
}

void SAssetViewerPanel::DrawReport(const SUICanvas& Canvas, const FMeshData& Mesh)
{
    // One line each, then the warnings' line that opens their table
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUIFontScope Font(EUIFont::MonoSmall);
    const float LineHeight = SUI::GetLineHeight(EUIFont::MonoSmall);
    FVector2 At{SUI::Scaled(8.0f), SUI::Scaled(6.0f)};
    for (const FString& Line : FAssetViewer::Describe(Mesh).Split("\n"))
    {
        Canvas.Text(At, Line, Colors.Text);
        At.Y += LineHeight;
    }
    if (Mesh.Warnings.IsEmpty())
    {
        return;
    }
    const FString Toggle = FString::Format("{} {} {}", SUI::IconText(Data.bShowWarnings ? EUIIcon::ChevronDown : EUIIcon::ChevronRight), Mesh.Warnings.Num(), Mesh.Warnings.Num() == 1 ? "warning" : "warnings");
    const FVector2 Mouse = Canvas.GetMousePosition();
    const bool bHovered = Mouse.X >= At.X && Mouse.X <= At.X + SUI::MeasureText(Toggle) && Mouse.Y >= At.Y && Mouse.Y <= At.Y + LineHeight;
    Canvas.Text(At, Toggle, bHovered ? Colors.Text : Colors.Warning);
    if (bHovered && Canvas.WasClicked())
    {
        Data.bShowWarnings = !Data.bShowWarnings;
    }
    if (!Data.bShowWarnings)
    {
        return;
    }

    // The table: a row each, on alternating shades
    const float Width = Canvas.GetSize().X - At.X * 2.0f;
    for (int32 Index = 0; Index < Mesh.Warnings.Num(); ++Index)
    {
        At.Y += LineHeight;
        Canvas.FillRect({At.X, At.Y}, {At.X + Width, At.Y + LineHeight}, Index % 2 == 0 ? Colors.Chrome.WithAlpha(215) : Colors.Base.WithAlpha(215));
        Canvas.Text({At.X + SUI::Scaled(4.0f), At.Y}, Mesh.Warnings[Index], Colors.TextFaint);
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
    const FVector2 PictureSize{FMath::Floor(Data.View.PictureSize.X), FMath::Floor(Data.View.PictureSize.Y)};
    if (PictureSize.X < 1.0f || PictureSize.Y < 1.0f || !Data.Preview.IsValid())
    {
        return;
    }
    if (!Picture.IsValid() || Picture->GetSize().X != PictureSize.X || Picture->GetSize().Y != PictureSize.Y)
    {
        TResult<TUniquePtr<MTexture>> Created = Renderer.CreateRenderTarget(PictureSize);
        if (Created.IsError())
        {
            return;
        }
        Picture = Created.StealValue();
    }

    // The mesh in the view mode, its collision, sockets and box, then the grid on the ground
    const ESceneViewMode Mode = FRenderViews::FindMode(FViewport::GetMode(Editor));
    Renderer.SetRenderTarget(Picture.Get());
    Renderer.Clear(FRenderViews::GetBackground(Mode, SUI::GetStyle().Colors.Base));
    Renderer.SetCamera(FCameraView());
    const FRenderFrame Frame = FAssetViewer::MakeFrame(Data, Editor, Mode);
    WorldRenderer->DrawMeshes(Frame, Renderer);
    WorldRenderer->DrawDebug(Frame, Renderer);
    if (Data.View.bShowGrid)
    {
        for (const FOverlayLine& Line : FViewport::GetGridLines(Data.View, FScenePlane::Of(*Data.Preview), SUI::GetStyle().Colors.LineSoft))
        {
            Renderer.DrawLine3D(Line.From, Line.To, Line.Color, Line.Width * Data.View.Density, Line.DepthTest);
        }
    }
    Renderer.SetRenderTarget(nullptr);
}
