#include "AnimationEditor/Sheets/Libraries/LSheetRowsLibrary.h"

#include "Animation/AnimationSets/Libraries/LAnimationSetsLibrary.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"

// The angle between two of the eight directions
static constexpr float AngleStep = 45.0f;

// Two angles this near are one
static constexpr float SameAngle = 1.0f;

TArray<FSheetRow> LSheetRowsLibrary::Find(const FSpriteSheet& Sheet)
{
    // From the top, and pieces that lie beside each other are a row
    TArray<const FSpritePiece*> Pieces;
    for (const FSpritePiece& Piece : Sheet.Pieces)
    {
        Pieces.Add(&Piece);
    }
    Pieces.StableSort([](const FSpritePiece* Left, const FSpritePiece* Right) { return Left->Position.Y < Right->Position.Y; });
    TArray<TArray<const FSpritePiece*>> Groups;
    float Bottom = 0.0f;
    for (const FSpritePiece* const Piece : Pieces)
    {
        if (Groups.IsEmpty() || Piece->Position.Y + Piece->Size.Y * 0.5f >= Bottom)
        {
            Groups.Emplace();
            Bottom = Piece->Position.Y + Piece->Size.Y;
        }
        Groups.Last().Add(Piece);
        Bottom = LMathLibrary::Max(Bottom, Piece->Position.Y + Piece->Size.Y);
    }

    TArray<FSheetRow> Rows;
    for (TArray<const FSpritePiece*>& Group : Groups)
    {
        Group.StableSort([](const FSpritePiece* Left, const FSpritePiece* Right) { return Left->Position.X < Right->Position.X; });
        FSheetRow& Row = Rows.Emplace();
        for (const FSpritePiece* const Piece : Group)
        {
            Row.Pieces.Add(Piece->Name);
        }
    }
    NameRows(Rows);
    return Rows;
}

void LSheetRowsLibrary::NameRows(TArray<FSheetRow>& Rows)
{
    // The words of each row, such as Hero, Walk and Up of Hero_Walk_Up_0
    TArray<TArray<FString>> Words;
    for (const FSheetRow& Row : Rows)
    {
        Words.Add(FString(DropNumber(Row.Pieces[0])).Split("_"));
    }
    const auto IsShared = [&Words](int32 Place)
    {
        return !Words.ContainsByPredicate([&Words, Place](const TArray<FString>& Own) { return Own.Num() <= Place || Own[Place] != Words[0][Place]; });
    };
    int32 Shared = 0;
    while (!Words.IsEmpty() && IsShared(Shared))
    {
        ++Shared;
    }

    // Words that people use for the sides, after the names of the directions
    struct FSide final
    {
        FStringView Word;
        ESheetDirection Direction;
    };
    static constexpr FSide Sides[] = {{"Side", ESheetDirection::Right}, {"Front", ESheetDirection::Down}, {"Back", ESheetDirection::Up}, {"East", ESheetDirection::Right},
        {"North", ESheetDirection::Up}, {"West", ESheetDirection::Left}, {"South", ESheetDirection::Down}};
    const FEnumInfo& Directions = LReflectionLibrary::GetEnum<ESheetDirection>();
    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        FSheetRow& Row = Rows[Index];
        TArray<FString>& Own = Words[Index];
        for (int32 Dropped = LMathLibrary::Min(Shared, Own.Num()); Dropped > 0; --Dropped)
        {
            Own.RemoveAt(0);
        }
        if (Own.Num() > 1)
        {
            for (int32 Place = 1; Place < Directions.Names.Num(); ++Place)
            {
                Row.Direction = Own.Last().Equals(Directions.Names[Place], ECaseSensitivity::Insensitive) ? static_cast<ESheetDirection>(Directions.Values[Place]) : Row.Direction;
            }
            for (const FSide& Side : Sides)
            {
                Row.Direction = Own.Last().Equals(Side.Word, ECaseSensitivity::Insensitive) ? Side.Direction : Row.Direction;
            }
            if (Row.Direction != ESheetDirection::Any)
            {
                Own.RemoveAt(Own.Num() - 1);
            }
        }
        Row.Sequence = FString::Join(Own, "_");
    }

    // Pieces that only have numbers say nothing
    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        if (Rows[Index].Sequence.IsEmpty())
        {
            Rows[Index].Sequence = FString::Format("Animation {}", Index + 1);
        }
    }
}

ESheetOrder LSheetRowsLibrary::FindOrder(const TArray<FSheetRow>& Rows)
{
    for (const int64 Value : LReflectionLibrary::GetEnum<ESheetOrder>().Values)
    {
        const ESheetOrder Order = static_cast<ESheetOrder>(Value);
        TArray<FSheetRow> Trial = Rows;
        SetOrder(Trial, Order);
        bool bSame = true;
        for (int32 Index = 0; Index < Rows.Num(); ++Index)
        {
            bSame &= Trial[Index].Direction == Rows[Index].Direction && Trial[Index].Sequence == Rows[Index].Sequence;
        }
        if (bSame)
        {
            return Order;
        }
    }
    return ESheetOrder::OneRow;
}

TArray<ESheetDirection> LSheetRowsLibrary::GetDirections(ESheetOrder Order)
{
    using enum ESheetDirection;
    switch (Order)
    {
        case ESheetOrder::RightUpDown: return {Right, Up, Down};
        case ESheetOrder::RightDownUp: return {Right, Down, Up};
        case ESheetOrder::DownLeftRightUp: return {Down, Left, Right, Up};
        case ESheetOrder::DownRightUpLeft: return {Down, Right, Up, Left};
        case ESheetOrder::DownUpLeftRight: return {Down, Up, Left, Right};
        case ESheetOrder::AllEight: return {Down, DownLeft, Left, UpLeft, Up, UpRight, Right, DownRight};
        case ESheetOrder::OneRow: break;
    }
    return {Any};
}

void LSheetRowsLibrary::SetOrder(TArray<FSheetRow>& Rows, ESheetOrder Order)
{
    const TArray<ESheetDirection> Directions = GetDirections(Order);
    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        const int32 Place = Index % Directions.Num();
        Rows[Index].Direction = Directions[Place];
        if (Place > 0)
        {
            Rows[Index].Sequence = Rows[Index - Place].Sequence;
            Rows[Index].bLoop = Rows[Index - Place].bLoop;
        }
    }
}

TResult<void> LSheetRowsLibrary::Read(TArray<FSheetRow>& Rows, FStringView Text)
{
    const TArray<FString> Parts = FString(Text).Split(",");
    if (Parts.Num() != Rows.Num())
    {
        return MakeError("The sheet has {} rows, and the names are for {}. Give one for each row, and - for one to leave out.", Rows.Num(), Parts.Num());
    }
    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        FSheetRow& Row = Rows[Index];
        Row.Direction = ESheetDirection::Any;
        FStringView Name = FStringView(Parts[Index]).TrimStartAndEnd();
        const FEnumInfo& Directions = LReflectionLibrary::GetEnum<ESheetDirection>();
        for (int32 Place = 0; Place < Directions.Names.Num(); ++Place)
        {
            const FString End = FString::Format(" {}", Directions.Names[Place]);
            const ESheetDirection Direction = static_cast<ESheetDirection>(Directions.Values[Place]);
            if (Direction != ESheetDirection::Any && Name.EndsWith(End))
            {
                Row.Direction = Direction;
                Name = Name.Left(Name.Len() - End.Len()).TrimStartAndEnd();
                break;
            }
        }
        Row.Sequence = Name == "-" ? FString() : FString(Name);
    }
    return {};
}

TResult<void> LSheetRowsLibrary::AddTo(FAnimationSet& Set, const TArray<FSheetRow>& Rows, FStringView Layer, bool bMirror)
{
    if (!Layer.IsEmpty() && !Set.Layers.Contains(FString(Layer)))
    {
        if (Set.Layers.IsEmpty() && !Set.Sequences.IsEmpty())
        {
            // What it had so far gets a name, as there are two parts now
            Set.Layers.Add(Layer == "Body" ? "Base" : "Body");
        }
        Set.Layers.Add(FString(Layer));
    }
    const FStringView Key = LAnimationSetsLibrary::GetLayerKey(Set, Layer);
    TArray<FString> Done;
    for (const FSheetRow& First : Rows)
    {
        if (First.Sequence.IsEmpty() || Done.Contains(First.Sequence))
        {
            continue;
        }
        Done.Add(First.Sequence);
        int32 Index = Set.Sequences.IndexOfByPredicate([&First](const FAnimationSequence& Sequence) { return Sequence.Name == First.Sequence; });
        if (Index == IndexNone)
        {
            Index = Set.Sequences.Num();
            FAnimationSequence& Added = Set.Sequences.Emplace();
            Added.Name = First.Sequence;
            Added.bLoop = First.bLoop;
        }
        FAnimationSequence& Sequence = Set.Sequences[Index];

        // What it has stays where it looked to, except for pictures that the sheet has too
        TArray<FPlaced> Pictures;
        for (const FSequencePicture& Picture : Sequence.Pictures)
        {
            FPlaced& Old = Pictures.Emplace();
            Old.Picture = Picture;
            Old.Angle = Sequence.FirstAngle + 360.0f * static_cast<float>(Picture.Direction) / static_cast<float>(LMathLibrary::Max(Sequence.Directions, 1));
        }
        TArray<FPlaced> New;
        for (const FSheetRow& Row : Rows)
        {
            if (Row.Sequence == First.Sequence)
            {
                FPlaced& Placed = New.Emplace();
                Placed.Picture.Layer = FString(Key);
                Placed.Picture.Flipbook = Row.Flipbook;
                Placed.Angle = GetAngle(Row.Direction);
            }
        }
        if (bMirror && First.Direction != ESheetDirection::Any)
        {
            AddMirrored(New, Key);
        }
        for (FPlaced& Placed : New)
        {
            Pictures.RemoveAll([&Placed](const FPlaced& Old)
            {
                return Old.Picture.Layer == Placed.Picture.Layer && LMathLibrary::Abs(LMathLibrary::Remainder(Old.Angle - Placed.Angle, 360.0f)) < SameAngle;
            });
            Pictures.Add(MoveTemp(Placed));
        }
        ENGINE_RETURN_IF_ERROR(Place(Sequence, Pictures));
    }
    return {};
}

void LSheetRowsLibrary::AddMirrored(TArray<FPlaced>& Pictures, FStringView Layer)
{
    const TArray<FPlaced> Drawn = Pictures;
    for (const FPlaced& Placed : Drawn)
    {
        const float Other = 180.0f - Placed.Angle;
        const bool bThere = Pictures.ContainsByPredicate([Other](const FPlaced& Old) { return LMathLibrary::Abs(LMathLibrary::Remainder(Old.Angle - Other, 360.0f)) < SameAngle; });
        if (!bThere)
        {
            FPlaced& Mirrored = Pictures.Emplace(Placed);
            Mirrored.Picture.Layer = FString(Layer);
            Mirrored.Picture.bMirror = true;
            Mirrored.Angle = Other;
        }
    }
}

TResult<void> LSheetRowsLibrary::Place(FAnimationSequence& Sequence, const TArray<FPlaced>& Pictures)
{
    // As few directions as all of the pictures need; what the sequence had is enough when they fit
    struct FSpread final
    {
        int32 Directions = 1;
        float FirstAngle = 0.0f;
    };
    const FSpread Spreads[] = {{LMathLibrary::Max(Sequence.Directions, 1), Sequence.FirstAngle}, {1, 0.0f}, {2, 0.0f}, {4, 0.0f}, {4, AngleStep}, {8, 0.0f}};
    for (const FSpread& Spread : Spreads)
    {
        const float Step = 360.0f / static_cast<float>(Spread.Directions);
        const auto FindPlace = [&Spread, Step](float Angle) { return (Angle - Spread.FirstAngle) / Step; };
        const bool bFits = !Pictures.ContainsByPredicate([&FindPlace, Step](const FPlaced& Placed)
        {
            const float Where = FindPlace(Placed.Angle);
            return LMathLibrary::Abs(Where - LMathLibrary::Round(Where)) * Step >= SameAngle;
        });
        if (!bFits)
        {
            continue;
        }
        Sequence.Directions = Spread.Directions;
        Sequence.FirstAngle = Spread.FirstAngle;
        Sequence.Pictures.Clear();
        for (const FPlaced& Placed : Pictures)
        {
            FSequencePicture& Picture = Sequence.Pictures.Emplace(Placed.Picture);
            const int32 Whole = static_cast<int32>(LMathLibrary::Round(FindPlace(Placed.Angle)));
            Picture.Direction = ((Whole % Spread.Directions) + Spread.Directions) % Spread.Directions;
        }
        return {};
    }
    return MakeError("The directions of {} in the set do not go with those of the sheet. Give the sequence 8 directions first.", Sequence.Name);
}

FString LSheetRowsLibrary::MakeName(FStringView Name, const FSheetRow& Row)
{
    // Only what a file can be named
    FString Sequence;
    for (const char Letter : Row.Sequence)
    {
        Sequence.AppendChar(FStringView("\\/:*?\"<>|. ").Contains(FStringView(&Letter, 1)) ? '_' : Letter);
    }
    const FString Whole = FString::Format("{}_{}", Name, Sequence);
    return Row.Direction == ESheetDirection::Any ? Whole : FString::Format("{}_{}", Whole, LReflectionLibrary::GetEnum<ESheetDirection>().Names[static_cast<int32>(Row.Direction)]);
}

float LSheetRowsLibrary::GetAngle(ESheetDirection Direction)
{
    return Direction == ESheetDirection::Any ? 0.0f : AngleStep * static_cast<float>(static_cast<int32>(Direction) - 1);
}

FStringView LSheetRowsLibrary::DropNumber(FStringView Name)
{
    int32 Length = Name.Len();
    while (Length > 0 && Name[Length - 1] >= '0' && Name[Length - 1] <= '9')
    {
        --Length;
    }
    while (Length > 0 && (Name[Length - 1] == '_' || Name[Length - 1] == ' '))
    {
        --Length;
    }
    return Name.Left(Length);
}
