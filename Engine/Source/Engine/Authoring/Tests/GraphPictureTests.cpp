#include "Graphs/Library/FGraphPictures.h"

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
    FGraphPictures::PlaceColumns(Short, Room);
    CHECK(Short.Nodes[0].Place.Equals(FVector2()));
    CHECK(Short.Nodes[1].Place.X == 300.0f);
    CHECK(Short.Nodes[1].Place.Y == -Short.Nodes[2].Place.Y);

    FGraphPicture Long = MakePicture(3000);
    FGraphPictures::PlaceColumns(Long, Room);
    CHECK(Long.Nodes[0].Place.Equals(FVector2()));
    CHECK(Long.Nodes[1].Place.Y - FGraphPictures::NodeSize.Y * 0.5f >= -Room.Y * 0.5f);
    CHECK(Long.Nodes[1].Place.Y < Long.Nodes[2].Place.Y);

    // Boxes never touch in a room that is too small
    FGraphPictures::PlaceColumns(Short, FVector2(100.0f, 50.0f));
    CHECK(Short.Nodes[1].Place.X - Short.Nodes[0].Place.X > FGraphPictures::NodeSize.X);
}

TEST_CASE("A box is found by its place, its id and its text")
{
    FGraphPicture Picture = MakePicture(3);
    FGraphPictures::PlaceColumns(Picture, FVector2(900.0f, 400.0f));
    CHECK(FGraphPictures::FindAt(Picture, FVector2(5.0f, 5.0f)) == 0);
    CHECK(FGraphPictures::FindAt(Picture, Picture.Nodes[2].Place) == 2);
    CHECK(FGraphPictures::FindAt(Picture, FVector2(150.0f, 0.0f)) == IndexNone);
    CHECK(FGraphPictures::FindNode(Picture, "1") == 2);
    CHECK(FGraphPictures::FindNode(Picture, "9") == IndexNone);

    // Each search goes on after the last box found, and starts again at the end
    CHECK(FGraphPictures::FindText(Picture, "wall tex", IndexNone) == 1);
    CHECK(FGraphPictures::FindText(Picture, "wall tex", 1) == 2);
    CHECK(FGraphPictures::FindText(Picture, "wall tex", 3) == 1);
    CHECK(FGraphPictures::FindText(Picture, "bricks", 0) == 0);
    CHECK(FGraphPictures::FindText(Picture, "roof", IndexNone) == IndexNone);
    CHECK(FGraphPictures::FindText(Picture, "", IndexNone) == IndexNone);
    CHECK(FGraphPictures::FindText(FGraphPicture(), "wall", IndexNone) == IndexNone);

    FVector2 Min;
    FVector2 Max;
    FGraphPictures::GetBounds(Picture, Min, Max);
    CHECK(Min.X == -FGraphPictures::NodeSize.X * 0.5f);
    CHECK(Max.X == 300.0f + FGraphPictures::NodeSize.X * 0.5f);
}

TEST_CASE("A line starts and ends at its boxes, also when it goes back")
{
    for (const FVector2 To : {FVector2(200.0f, 80.0f), FVector2(-300.0f, 20.0f), FVector2()})
    {
        const TArray<FVector2> Points = FGraphPictures::MakeLine(FVector2(), To, 80.0f);
        CHECK(Points[0].Equals(FVector2()));
        CHECK(Points.Last().Equals(To, 0.01f));
        CHECK(Points[1].X >= 0.0f);
    }
}

TEST_CASE("The zoom goes in steps and ends at both ends")
{
    CHECK(FGraphPictures::StepZoom(1.0f, true) == 1.25f);
    CHECK(FGraphPictures::StepZoom(1.0f, false) == 0.85f);
    CHECK(FGraphPictures::StepZoom(2.0f, true) == 2.0f);
    CHECK(FGraphPictures::StepZoom(0.1f, false) == 0.1f);
    CHECK(FGraphPictures::FitZoom(FVector2(100.0f, 100.0f), FVector2(800.0f, 600.0f)) == 1.0f);
    CHECK(FGraphPictures::FitZoom(FVector2(1600.0f, 100.0f), FVector2(800.0f, 600.0f)) == 0.5f);
    CHECK(FGraphPictures::FitZoom(FVector2(100.0f, 900000.0f), FVector2(800.0f, 600.0f)) == 0.1f);
}
