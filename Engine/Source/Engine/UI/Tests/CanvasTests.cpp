#include "MUITest.h"
#include "UI/Types/FUICanvasView.h"
#include "UI/Widgets/WUICanvasWidget.h"

TEST_CASE("A bar shows its smallest part too, and tells which part the mouse is over")
{
    ImVec2 Corner;
    int32 Over = IndexNone;
    MUITest Test([&Corner, &Over]()
    {
        const WUICanvasWidget Canvas("Bar", FVector2(400.0f, 20.0f));
        Corner = ImGui::GetItemRectMin();
        const FUIBarPart Parts[] = {FUIBarPart(500.0f, FColor::White()), FUIBarPart(0.0f, FColor::White()), FUIBarPart(0.01f, FColor::White())};
        Over = Canvas.PartBar(FVector2(0.0f, 5.0f), FVector2(400.0f, 15.0f), Parts, 1000.0f);
    });
    if (!Test.IsValid())
    {
        return;
    }
    Test.Draw(2);
    const auto FindAt = [&Test, &Corner, &Over](float X, float Y)
    {
        ImGui::GetIO().AddMousePosEvent(Corner.x + X, Corner.y + Y);
        Test.Draw(2);
        return Over;
    };
    CHECK(FindAt(5.0f, 10.0f) == 0);
    CHECK(FindAt(190.0f, 10.0f) == 0);
    CHECK(FindAt(199.0f, 10.0f) == 2);

    // The rest of the bar is what the parts leave
    CHECK(FindAt(300.0f, 10.0f) == 3);
    CHECK(FindAt(500.0f, 10.0f) == IndexNone);
}

TEST_CASE("The letters that a font has no picture for are found, each once")
{
    FString Known;
    FString Missing;
    MUITest Test([&Known, &Missing]()
    {
        const FUIFont Font = FUIFont(ImGui::GetFont());
        Known = WUICanvasWidget::FindMissingLetters(Font, "Élan vital, 5 %\nœuvre");
        Missing = WUICanvasWidget::FindMissingLetters(Font, "a漢b字漢");
    });
    if (!Test.IsValid())
    {
        return;
    }
    Test.Draw(1);
    CHECK(Known.IsEmpty());
    CHECK(Missing == "漢字");
    CHECK(WUICanvasWidget::FindMissingLetters(FUIFont(), "漢").IsEmpty());
}

TEST_CASE("A canvas draws nothing for a texture that the UI has no room for")
{
    int32 MissingCorners = -1;
    int32 PictureCorners = -1;
    MUITest Test([&MissingCorners, &PictureCorners]()
    {
        const WUICanvasWidget Canvas("Picture", FVector2(64.0f, 64.0f));
        const ImDrawList& Drawn = *ImGui::GetWindowDrawList();
        const FVector2 Corner = FVector2(32.0f, 32.0f);
        const int32 Start = Drawn.VtxBuffer.Size;
        Canvas.Image(0, FVector2::Zero(), Corner);
        Canvas.Image(0, FVector2::Zero(), Corner, FColor::White(), 0.5f);
        Canvas.ImagePart(0, FVector2::Zero(), Corner, FVector2::Zero(), FVector2(1.0f, 1.0f));
        MissingCorners = Drawn.VtxBuffer.Size - Start;
        Canvas.Image(1, FVector2::Zero(), Corner);
        PictureCorners = Drawn.VtxBuffer.Size - Start - MissingCorners;
    });
    if (!Test.IsValid())
    {
        return;
    }
    Test.Draw(2);
    CHECK(MissingCorners == 0);
    CHECK(PictureCorners == 4);
}

TEST_CASE("A canvas keeps the point under the mouse while it zooms, and a drag moves the content with the mouse")
{
    const FVector2 Room = FVector2(800.0f, 600.0f);
    const FVector2 Mouse = FVector2(100.0f, 500.0f);
    FUICanvasView View;
    View.Center = FVector2(40.0f, -20.0f);
    CHECK(View.ToCanvas(View.Center, Room).Equals(Room * 0.5f));
    const FVector2 Under = View.ToContent(Mouse, Room);
    for (const float Zoom : {0.5f, 0.1f, 2.0f, 1.0f})
    {
        View.ZoomAt(Mouse, Room, Zoom);
        CHECK(View.Zoom == Zoom);
        CHECK(View.ToCanvas(Under, Room).Equals(Mouse, 0.01f));
    }
    View.Zoom = 2.0f;
    const FVector2 Grabbed = View.ToContent(Mouse, Room);
    View.Pan(FVector2(30.0f, -10.0f));
    CHECK(View.ToCanvas(Grabbed, Room).Equals(Mouse + FVector2(30.0f, -10.0f), 0.01f));
}
