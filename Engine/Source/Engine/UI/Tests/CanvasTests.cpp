#include "MUITest.h"
#include "UI/Widgets/SUICanvas.h"

TEST_CASE("A canvas draws nothing for a texture that the UI has no room for")
{
    int32 MissingCorners = -1;
    int32 PictureCorners = -1;
    MUITest Test([&MissingCorners, &PictureCorners]()
    {
        const SUICanvas Canvas("Picture", FVector2(64.0f, 64.0f));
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
