#include "Authoring/Graphs/Libraries/LGraphTidyLibrary.h"

#include "Authoring/Graphs/Libraries/LGraphLevelsLibrary.h"
#include "Authoring/Graphs/Libraries/LGraphPicturesLibrary.h"

// The space between two columns and between two boxes of a column, and the latter when a comment needs room for its title
static constexpr FVector2 Gap = FVector2(80.0f, 30.0f);
static constexpr float CommentGap = 76.0f;

void LGraphTidyLibrary::Place(const MGraph& Graph, FStringView Level)
{
    const FGraphPicture Picture = LGraphLevelsLibrary::MakePicture(Graph, Level);
    if (Picture.Nodes.IsEmpty())
    {
        return;
    }
    const TArray<FVector2> Places = FindPlaces(Picture);
    for (int32 Index = 0; Graph.GetComments() != nullptr && Index < Graph.GetComments()->Num(); ++Index)
    {
        if (FGraphComment& Comment = (*Graph.GetComments())[Index]; Comment.Inside == Level)
        {
            FitComment(Comment, Picture, Places);
        }
    }
    for (int32 Index = 0; Index < Picture.Nodes.Num(); ++Index)
    {
        // The picture holds only parts that the graph has
        (void)Graph.Move({Picture.Nodes[Index].Id}, Places[Index] - Picture.Nodes[Index].Place);
    }
    for (const FGraphLinkView& Link : Picture.Links)
    {
        Graph.GetLink(Graph.FindLink(Link.Id)).Bends.Clear();
    }
}

TArray<FVector2> LGraphTidyLibrary::FindPlaces(const FGraphPicture& Picture)
{
    TArray<TArray<int32>> Before;
    Before.SetNum(Picture.Nodes.Num());
    for (const FGraphLinkView& Link : Picture.Links)
    {
        if (Link.From != Link.To)
        {
            Before[Link.To].Add(Link.From);
        }
    }
    const TArray<int32> Columns = FindColumns(Before);

    // The top left corner stays. In its column a box goes near the middle of those that link to it
    TArray<FVector2> Places;
    FVector2 Corner = Picture.Nodes[0].Place - Picture.Nodes[0].Size * 0.5f;
    int32 LastColumn = 0;
    for (int32 Index = 0; Index < Picture.Nodes.Num(); ++Index)
    {
        const FVector2 Min = Picture.Nodes[Index].Place - Picture.Nodes[Index].Size * 0.5f;
        Corner = FVector2(LMathLibrary::Min(Corner.X, Min.X), LMathLibrary::Min(Corner.Y, Min.Y));
        LastColumn = LMathLibrary::Max(LastColumn, Columns[Index]);
        Places.Add(Picture.Nodes[Index].Place);
    }
    struct FRow final
    {
        /** The height that its links ask for */
        float Wish = 0.0f;

        /** The index of its box */
        int32 Box = 0;
    };
    const float Below = Picture.Comments.IsEmpty() ? Gap.Y : CommentGap;
    float Left = Corner.X;
    for (int32 Column = 0; Column <= LastColumn; ++Column)
    {
        TArray<FRow> Rows;
        for (int32 Box = 0; Box < Picture.Nodes.Num(); ++Box)
        {
            if (Columns[Box] != Column)
            {
                continue;
            }
            FRow& Row = Rows.Emplace();
            Row.Box = Box;
            int32 Count = 0;
            for (const int32 Other : Before[Box])
            {
                if (Columns[Other] < Column)
                {
                    Row.Wish += Places[Other].Y;
                    ++Count;
                }
            }
            Row.Wish = Count > 0 ? Row.Wish / static_cast<float>(Count) : Picture.Nodes[Box].Place.Y;
        }
        Rows.StableSort([](const FRow& A, const FRow& B)
        {
            return A.Wish < B.Wish;
        });
        float Top = Corner.Y;
        float Width = 0.0f;
        for (const FRow& Row : Rows)
        {
            const FVector2 Size = Picture.Nodes[Row.Box].Size;
            Places[Row.Box] = FVector2(Left, Top) + Size * 0.5f;
            Top += Size.Y + Below;
            Width = LMathLibrary::Max(Width, Size.X);
        }
        Left += Width + Gap.X;
    }
    return Places;
}

void LGraphTidyLibrary::FitComment(FGraphComment& Comment, const FGraphPicture& Picture, const TArray<FVector2>& Places)
{
    const TArray<FString> Inner = LGraphPicturesLibrary::FindWithin(Picture, Comment.Place, Comment.Place + Comment.Size);
    FGraphPicture Old;
    FGraphPicture New;
    for (int32 Index = 0; Index < Picture.Nodes.Num(); ++Index)
    {
        if (Inner.Contains(Picture.Nodes[Index].Id))
        {
            Old.Nodes.Add(Picture.Nodes[Index]);
            New.Nodes.Add(Picture.Nodes[Index]);
            New.Nodes.Last().Place = Places[Index];
        }
    }
    if (Old.Nodes.IsEmpty())
    {
        return;
    }
    FVector2 OldMin;
    FVector2 OldMax;
    FVector2 NewMin;
    FVector2 NewMax;
    LGraphPicturesLibrary::GetBounds(Old, OldMin, OldMax);
    LGraphPicturesLibrary::GetBounds(New, NewMin, NewMax);
    Comment.Place = NewMin - (OldMin - Comment.Place);
    Comment.Size = NewMax - NewMin + (Comment.Size - (OldMax - OldMin));
}

TArray<int32> LGraphTidyLibrary::FindColumns(const TArray<TArray<int32>>& Before)
{
    TArray<int32> Columns;
    TArray<int32> Next;
    TArray<uint8> Open;
    Columns.SetNum(Before.Num(), 0);
    Next.SetNum(Before.Num(), 0);
    Open.SetNum(Before.Num(), 0);
    TArray<int32> Stack;
    for (int32 First = 0; First < Before.Num(); ++First)
    {
        if (Next[First] == 0)
        {
            Stack.Add(First);
            Open[First] = 1;
        }
        while (!Stack.IsEmpty())
        {
            const int32 Slot = Stack.Last();
            if (Next[Slot] < Before[Slot].Num())
            {
                const int32 Other = Before[Slot][Next[Slot]++];
                if (Open[Other] == 0 && Next[Other] == 0)
                {
                    Open[Other] = 1;
                    Stack.Add(Other);
                }
                else if (Open[Other] == 0)
                {
                    Columns[Slot] = LMathLibrary::Max(Columns[Slot], Columns[Other] + 1);
                }
                continue;
            }
            Next[Slot] = Before[Slot].Num() + 1;
            Open[Slot] = 0;
            (void)Stack.Pop();
            if (!Stack.IsEmpty())
            {
                Columns[Stack.Last()] = LMathLibrary::Max(Columns[Stack.Last()], Columns[Slot] + 1);
            }
        }
    }
    return Columns;
}
