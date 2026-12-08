#include "UI/Widgets/SUICanvas.h"

#include <doctest/doctest.h>
#include <imgui.h>

// Runs one UI frame with no window to show it, for the canvas tests, and reads back what was drawn
class FUICanvasTestLibrary final
{
public: // Functions
    FUICanvasTestLibrary() = delete;

    /** Starts a UI frame of 800 by 600 points with one panel at the top-left corner, its padding zero */
    static void BeginFrame()
    {
        ImGui::CreateContext();
        ImGuiIO& Io = ImGui::GetIO();
        Io.DisplaySize = {800.0f, 600.0f};
        Io.DeltaTime = 1.0f / 60.0f;
        Io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
        ImGui::NewFrame();
        ImGui::SetNextWindowPos({0.0f, 0.0f});
        ImGui::SetNextWindowSize({400.0f, 300.0f});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
        ImGui::Begin("Canvas", nullptr, ImGuiWindowFlags_NoDecoration);
        ImGui::PopStyleVar();
    }

    /** Ends the frame begun by BeginFrame and frees the UI */
    static void EndFrame()
    {
        ImGui::End();
        ImGui::EndFrame();
        ImGui::DestroyContext();
    }

    /** The screen position of the vertex Back places from the end of the panel's shapes */
    static FVector2 GetVertex(int32 Back)
    {
        const ImDrawList* const Shapes = ImGui::GetWindowDrawList();
        const ImDrawVert& Vertex = Shapes->VtxBuffer[Shapes->VtxBuffer.Size - Back];
        return {Vertex.pos.x, Vertex.pos.y};
    }
};

TEST_CASE("A canvas fills a box from its Min to its Max corner, measured from the canvas's top-left corner")
{
    FUICanvasTestLibrary::BeginFrame();
    {
        ImGui::SetCursorScreenPos({10.0f, 20.0f});
        const SUICanvas Canvas("Box", {100.0f, 50.0f});
        CHECK(Canvas.GetOrigin() == FVector2{10.0f, 20.0f});
        Canvas.FillRect({5.0f, 10.0f}, {25.0f, 40.0f}, FColor::White());

        // A filled box is four corners, clockwise from the top-left one
        CHECK(FUICanvasTestLibrary::GetVertex(4) == FVector2{15.0f, 30.0f});
        CHECK(FUICanvasTestLibrary::GetVertex(2) == FVector2{35.0f, 60.0f});
    }
    FUICanvasTestLibrary::EndFrame();
}

TEST_CASE("A canvas turns an image counterclockwise on the screen about the image's center")
{
    FUICanvasTestLibrary::BeginFrame();
    {
        ImGui::SetCursorScreenPos({0.0f, 0.0f});
        const SUICanvas Canvas("Turned", {200.0f, 200.0f});
        Canvas.Image(1, {80.0f, 90.0f}, {120.0f, 110.0f}, FColor::White(), FMath::Pi * 0.5f);

        // Turned a quarter: the image's top-left corner, 20 left of and 10 above the center, goes to 10 left of and
        // 20 below it, as screen y points down
        const FVector2 TopLeft = FUICanvasTestLibrary::GetVertex(4);
        CHECK(TopLeft.X == doctest::Approx(90.0f));
        CHECK(TopLeft.Y == doctest::Approx(120.0f));
        const FVector2 BottomRight = FUICanvasTestLibrary::GetVertex(2);
        CHECK(BottomRight.X == doctest::Approx(110.0f));
        CHECK(BottomRight.Y == doctest::Approx(80.0f));
    }
    FUICanvasTestLibrary::EndFrame();
}

TEST_CASE("A canvas over an area cannot start a drag")
{
    FUICanvasTestLibrary::BeginFrame();
    {
        const SUICanvas Canvas(FVector2{0.0f, 0.0f}, FVector2{100.0f, 100.0f}, EUICanvasLayer::CurrentPanel);
        CHECK_FALSE(Canvas.BeginDragSource("Test", "Payload"));
        CHECK_FALSE(Canvas.IsDragging(EUIMouseButton::Left));
    }
    FUICanvasTestLibrary::EndFrame();
}
