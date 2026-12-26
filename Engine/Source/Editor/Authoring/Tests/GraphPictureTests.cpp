#include "Authoring/Graphs/Libraries/LGraphPicturesLibrary.h"

#include <doctest/doctest.h>

/** A picture with one box in the middle and Rows boxes in the column at its right, all joined with it */
static FGraphPicture MakePicture(int32 Rows)
{
    FGraphPicture Picture;
    Picture.Nodes.Add(FGraphNodeView());
    Picture.Nodes[0].Id = "Middle";
    Picture.Nodes[0].Title = "Bricks";
    for (int32 Row = 0; Row < Rows; ++Row)
    {
        FGraphNodeView Node;
        Node.Id = FString::Format("{}", Row);
        Node.Title = FString::Format("Wall {}", Row);
        Node.Detail = "Texture";
        Node.Column = 1;
        Node.Row = Row;
        Picture.Links.Add(FGraphLinkView(0, Picture.Nodes.Num()));
        Picture.Nodes.Add(MoveTemp(Node));
    }
    return Picture;
}

TEST_CASE("Columns stand around the middle of the room, and a long one starts at its top")
{
    const FVector2 Room = FVector2(900.0f, 400.0f);
    FGraphPicture Short = MakePicture(2);
    LGraphPicturesLibrary::PlaceColumns(Short, Room);
    CHECK(Short.Nodes[0].Place.Equals(FVector2()));
    CHECK(Short.Nodes[1].Place.X == 300.0f);
    CHECK(Short.Nodes[1].Place.Y == -Short.Nodes[2].Place.Y);

    FGraphPicture Long = MakePicture(3000);
    LGraphPicturesLibrary::PlaceColumns(Long, Room);
    CHECK(Long.Nodes[0].Place.Equals(FVector2()));
    CHECK(Long.Nodes[1].Place.Y - LGraphPicturesLibrary::NodeSize.Y * 0.5f >= -Room.Y * 0.5f);
    CHECK(Long.Nodes[1].Place.Y < Long.Nodes[2].Place.Y);

    // Boxes never touch in a room that is too small
    LGraphPicturesLibrary::PlaceColumns(Short, FVector2(100.0f, 50.0f));
    CHECK(Short.Nodes[1].Place.X - Short.Nodes[0].Place.X > LGraphPicturesLibrary::NodeSize.X);
}

TEST_CASE("A box is found by its place, its id and its text")
{
    FGraphPicture Picture = MakePicture(3);
    LGraphPicturesLibrary::PlaceColumns(Picture, FVector2(900.0f, 400.0f));
    CHECK(LGraphPicturesLibrary::FindAt(Picture, FVector2(5.0f, 5.0f)) == 0);
    CHECK(LGraphPicturesLibrary::FindAt(Picture, Picture.Nodes[2].Place) == 2);
    CHECK(LGraphPicturesLibrary::FindAt(Picture, FVector2(150.0f, 0.0f)) == IndexNone);
    CHECK(LGraphPicturesLibrary::FindNode(Picture, "1") == 2);
    CHECK(LGraphPicturesLibrary::FindNode(Picture, "9") == IndexNone);

    // Each search goes on after the last box found, and starts again at the end
    CHECK(LGraphPicturesLibrary::FindText(Picture, "wall tex", IndexNone) == 1);
    CHECK(LGraphPicturesLibrary::FindText(Picture, "wall tex", 1) == 2);
    CHECK(LGraphPicturesLibrary::FindText(Picture, "wall tex", 3) == 1);
    CHECK(LGraphPicturesLibrary::FindText(Picture, "bricks", 0) == 0);
    CHECK(LGraphPicturesLibrary::FindText(Picture, "roof", IndexNone) == IndexNone);
    CHECK(LGraphPicturesLibrary::FindText(Picture, "", IndexNone) == IndexNone);
    CHECK(LGraphPicturesLibrary::FindText(FGraphPicture(), "wall", IndexNone) == IndexNone);

    FVector2 Min;
    FVector2 Max;
    LGraphPicturesLibrary::GetBounds(Picture, Min, Max);
    CHECK(Min.X == -LGraphPicturesLibrary::NodeSize.X * 0.5f);
    CHECK(Max.X == 300.0f + LGraphPicturesLibrary::NodeSize.X * 0.5f);
}

TEST_CASE("A line starts and ends at its boxes, also when it goes back")
{
    for (const FVector2 To : {FVector2(200.0f, 80.0f), FVector2(-300.0f, 20.0f), FVector2()})
    {
        const TArray<FVector2> Points = LGraphPicturesLibrary::MakeLine(FVector2(), To, 80.0f);
        CHECK(Points[0].Equals(FVector2()));
        CHECK(Points.Last().Equals(To, 0.01f));
        CHECK(Points[1].X >= 0.0f);
    }
}

TEST_CASE("The zoom goes in steps and ends at both ends")
{
    CHECK(LGraphPicturesLibrary::StepZoom(1.0f, true) == 1.25f);
    CHECK(LGraphPicturesLibrary::StepZoom(1.0f, false) == 0.85f);
    CHECK(LGraphPicturesLibrary::StepZoom(2.0f, true) == 2.0f);
    CHECK(LGraphPicturesLibrary::StepZoom(0.1f, false) == 0.1f);
    CHECK(LGraphPicturesLibrary::FitZoom(FVector2(100.0f, 100.0f), FVector2(800.0f, 600.0f)) == 1.0f);
    CHECK(LGraphPicturesLibrary::FitZoom(FVector2(1600.0f, 100.0f), FVector2(800.0f, 600.0f)) == 0.5f);
    CHECK(LGraphPicturesLibrary::FitZoom(FVector2(100.0f, 900000.0f), FVector2(800.0f, 600.0f)) == 0.1f);
}

/** Two boxes without pins, 300 points apart, with Count arrows to the right and one back */
static FGraphPicture MakeArrows(int32 Count)
{
    FGraphPicture Picture;
    for (int32 Index = 0; Index < 2; ++Index)
    {
        FGraphNodeView& Node = Picture.Nodes.Emplace();
        Node.Id = FString::Format("{}", Index);
        Node.Place = FVector2(300.0f * static_cast<float>(Index), 0.0f);
        Node.bArrows = true;
    }
    for (int32 Index = 0; Index <= Count; ++Index)
    {
        FGraphLinkView Link = Index < Count ? FGraphLinkView(0, 1) : FGraphLinkView(1, 0);
        Link.Id = FString::Format("Arrow{}", Index);
        Link.bArrow = true;
        Link.Label = "Speed > 5";
        Link.LabelSize = FVector2(80.0f, 20.0f);
        Picture.Links.Add(Link);
    }
    return Picture;
}

TEST_CASE("An arrow goes straight from the edge of one box to that of the other")
{
    const FGraphPicture Picture = MakeArrows(0);
    const TArray<FVector2> Points = LGraphPicturesLibrary::MakeArrow(Picture, Picture.Links[0]);
    REQUIRE(Points.Num() == 2);
    CHECK(Points[0].X == doctest::Approx(300.0f - LGraphPicturesLibrary::NodeSize.X * 0.5f));
    CHECK(Points[1].X == doctest::Approx(LGraphPicturesLibrary::NodeSize.X * 0.5f));
    CHECK(Points[0].Y == 0.0f);
    CHECK(LGraphPicturesLibrary::GetLabelPlace(Picture, Picture.Links[0]).X == doctest::Approx(150.0f));

    // A person finds it by its line and by its text
    CHECK(LGraphPicturesLibrary::FindLinkAt(Picture, FVector2(100.0f, 2.0f), 4.0f) == 0);
    CHECK(LGraphPicturesLibrary::FindLinkAt(Picture, FVector2(180.0f, 9.0f), 4.0f) == 0);
    CHECK(LGraphPicturesLibrary::FindLinkAt(Picture, FVector2(180.0f, 30.0f), 4.0f) == IndexNone);
}

TEST_CASE("Arrows between the same boxes lie beside each other, and their texts do too")
{
    const FGraphPicture Picture = MakeArrows(1);
    const TArray<FVector2> There = LGraphPicturesLibrary::MakeArrow(Picture, Picture.Links[0]);
    const TArray<FVector2> Back = LGraphPicturesLibrary::MakeArrow(Picture, Picture.Links[1]);
    CHECK(There[0].Y == There[1].Y);
    CHECK(There[0].Y == -Back[0].Y);
    CHECK(LMathLibrary::Abs(There[0].Y - Back[0].Y) > 10.0f);
    const float First = LGraphPicturesLibrary::GetLabelPlace(Picture, Picture.Links[0]).Y;
    const float Second = LGraphPicturesLibrary::GetLabelPlace(Picture, Picture.Links[1]).Y;
    CHECK(LMathLibrary::Abs(First - Second) >= 20.0f);
}

TEST_CASE("An arrow passes its bends, and one from a box to itself goes above it")
{
    FGraphPicture Picture = MakeArrows(0);
    Picture.Links[0].Bends = {FVector2(150.0f, 200.0f)};
    const TArray<FVector2> Points = LGraphPicturesLibrary::MakeArrow(Picture, Picture.Links[0]);
    REQUIRE(Points.Num() == 3);
    CHECK(Points[1].Y == 200.0f);
    CHECK(Points[0].Y == doctest::Approx(LGraphPicturesLibrary::NodeSize.Y * 0.5f));
    CHECK(LGraphPicturesLibrary::FindBendPlace(Picture, Picture.Links[0], FVector2(280.0f, 40.0f)) == 0);
    CHECK(LGraphPicturesLibrary::FindBendPlace(Picture, Picture.Links[0], FVector2(20.0f, 40.0f)) == 1);

    FGraphLinkView Own = FGraphLinkView(0, 0);
    Own.bArrow = true;
    for (const FVector2& Point : LGraphPicturesLibrary::MakeArrow(Picture, Own))
    {
        CHECK(Point.Y <= -LGraphPicturesLibrary::NodeSize.Y * 0.5f);
    }
}

TEST_CASE("Arrows start at the edge of a box without pins")
{
    FGraphPicture Picture = MakeArrows(0);
    const FVector2 Half = LGraphPicturesLibrary::NodeSize * 0.5f;
    CHECK(LGraphPicturesLibrary::FindEdgeAt(Picture, FVector2(Half.X - 2.0f, 0.0f)) == 0);
    CHECK(LGraphPicturesLibrary::FindEdgeAt(Picture, FVector2(0.0f, Half.Y - 2.0f)) == 0);
    CHECK(LGraphPicturesLibrary::FindEdgeAt(Picture, FVector2()) == IndexNone);
    Picture.Nodes[0].bArrows = false;
    CHECK(LGraphPicturesLibrary::FindEdgeAt(Picture, FVector2(Half.X - 2.0f, 0.0f)) == IndexNone);
}

TEST_CASE("A graph opens with all of it, or with its start in a size that people can read")
{
    FGraphPicture Picture;
    for (int32 Index = 0; Index < 3; ++Index)
    {
        FGraphNodeView& Node = Picture.Nodes.Emplace();
        Node.Size = FVector2(200.0f, 100.0f);
        Node.Place = FVector2(300.0f * static_cast<float>(Index), 0.0f);
    }
    FVector2 Center;
    CHECK(LGraphPicturesLibrary::FindFirstView(Picture, FVector2(1000.0f, 600.0f), Center) == 1.0f);
    CHECK(Center == FVector2(300.0f, 0.0f));
    Picture.Nodes[2].Place.X = 9000.0f;
    const float Zoom = LGraphPicturesLibrary::FindFirstView(Picture, FVector2(700.0f, 600.0f), Center);
    CHECK(Zoom == 0.7f);
    CHECK(Center.X == doctest::Approx(400.0f));
}

TEST_CASE("A line that goes back runs below the boxes between its ends")
{
    FGraphPicture Picture;
    for (int32 Index = 0; Index < 3; ++Index)
    {
        FGraphNodeView& Node = Picture.Nodes.Emplace();
        Node.Size = FVector2(200.0f, Index == 1 ? 300.0f : 100.0f);
        Node.Place = FVector2(300.0f * static_cast<float>(Index), 0.0f);
    }
    const FGraphLinkView& Link = Picture.Links.Emplace(2, 0);
    float Lowest = 0.0f;
    for (const FVector2& Point : LGraphPicturesLibrary::MakeLine(Picture, Link))
    {
        Lowest = LMathLibrary::Max(Lowest, Point.Y);
    }
    CHECK(Lowest > 150.0f);
}
