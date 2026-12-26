#include "Core/Binary/Libraries/LBinaryLibrary.h"

#include <doctest/doctest.h>

// A type the binary tests store
enum class EBinaryTestType : uint8
{
    /** A plain rock */
    Rock,
    /** A rock with crystals */
    Crystal,
};

// Plain numbers, which the binary data copies as they are in memory
struct FBinaryTestPoint final
{
    /** Across */
    float X = 0.0f;

    /** Up */
    int32 Y = 0;

    /** True when both points are the same */
    [[nodiscard]] bool operator==(const FBinaryTestPoint& Other) const = default;
};

// A part with text, which the binary data writes member by member
struct FBinaryTestPart final
{
    /** The part's name */
    FString Name;

    /** Where its corners are */
    TArray<FBinaryTestPoint> Corners;

    /** True when both parts are the same */
    [[nodiscard]] bool operator==(const FBinaryTestPart& Other) const = default;
};

// Every type of member the binary data holds
struct FBinaryTestValue final
{
    /** A bool */
    bool bVisible = false;

    /** A number */
    int64 Count = 0;

    /** An enum */
    EBinaryTestType Type = EBinaryTestType::Rock;

    /** A fixed array */
    TStaticArray<float, 3> Weights;

    /** A C array */
    uint8 Flags[2] = {};

    /** A list of numbers */
    TArray<uint16> Indices;

    /** A list of structs with text */
    TArray<FBinaryTestPart> Parts;

    /** True when both values are the same */
    [[nodiscard]] bool operator==(const FBinaryTestValue& Other) const = default;
};

// The same members as FBinaryTestPoint with one name changed
struct FBinaryTestRenamedPoint final
{
    /** Across */
    float X = 0.0f;

    /** Up, under another name */
    int32 Z = 0;
};

// The same names as FBinaryTestPoint with one type changed
struct FBinaryTestRetypedPoint final
{
    /** Across */
    float X = 0.0f;

    /** Up, as a float */
    float Y = 0.0f;
};

// Data the binary tests share
class LBinaryTestLibrary final
{
public: // Functions
    LBinaryTestLibrary() = delete;

    /** A value with something in every member */
    [[nodiscard]] static FBinaryTestValue MakeValue()
    {
        FBinaryTestValue Value;
        Value.bVisible = true;
        Value.Count = -1234567890123;
        Value.Type = EBinaryTestType::Crystal;
        Value.Weights[0] = 0.25f;
        Value.Weights[2] = 4.0f;
        Value.Flags[1] = 9;
        Value.Indices = {0, 1, 65535};
        Value.Parts = {{"Dish", {{1.0f, 2}, {-3.5f, 4}}}, {"Mast, with ünicode", {}}};
        return Value;
    }
};

TEST_CASE("Binary data reads back exactly as it was written, and plain numbers keep their memory size")
{
    const FBinaryTestValue Value = LBinaryTestLibrary::MakeValue();
    TArray<uint8> Bytes;
    LBinaryLibrary::Write(Bytes, Value);

    LBinaryLibrary::FReader Reader = LBinaryLibrary::FReader(Bytes);
    FBinaryTestValue Copy;
    REQUIRE(LBinaryLibrary::Read(Reader, Copy));
    CHECK(Reader.GetLeft() == 0);
    CHECK(Copy == Value);

    TArray<uint8> PointBytes;
    LBinaryLibrary::Write(PointBytes, FBinaryTestPoint(1.0f, 2));
    CHECK(PointBytes.Num() == static_cast<int32>(sizeof(FBinaryTestPoint)));
}

TEST_CASE("Binary data that is cut short or damaged fails to read")
{
    TArray<uint8> Bytes;
    LBinaryLibrary::Write(Bytes, LBinaryTestLibrary::MakeValue());
    for (int32 Length = 0; Length < Bytes.Num(); ++Length)
    {
        LBinaryLibrary::FReader Reader = LBinaryLibrary::FReader(TArrayView<const uint8>(Bytes.GetData(), Length));
        FBinaryTestValue Copy;
        CHECK_FALSE(LBinaryLibrary::Read(Reader, Copy));
    }

    // A bool is one byte, 0 or 1
    const TArray<uint8> NotBool = {2};
    LBinaryLibrary::FReader BoolReader = LBinaryLibrary::FReader(NotBool);
    bool bValue = false;
    CHECK_FALSE(LBinaryLibrary::Read(BoolReader, bValue));

    // A list longer than the bytes left is refused before anything is made for it
    TArray<uint8> LongList;
    LBinaryLibrary::Write(LongList, int32{1000000});
    LBinaryLibrary::FReader ListReader = LBinaryLibrary::FReader(LongList);
    TArray<uint16> Indices;
    CHECK_FALSE(LBinaryLibrary::Read(ListReader, Indices));

    // Also when the count fits the bytes left but its elements, several bytes each, do not
    TArray<uint8> WideList;
    LBinaryLibrary::Write(WideList, int32{10});
    WideList.SetNum(WideList.Num() + 20);
    LBinaryLibrary::FReader WideReader = LBinaryLibrary::FReader(WideList);
    TArray<FBinaryTestPoint> Points;
    CHECK_FALSE(LBinaryLibrary::Read(WideReader, Points));
    CHECK(Points.Num() == 0);

    // A reader that fails to take bytes stays where it was
    LBinaryLibrary::FReader Short = LBinaryLibrary::FReader(Bytes);
    uint8 Buffer[4] = {};
    Short.Offset = Bytes.Num() - 2;
    CHECK_FALSE(Short.Take(Buffer, 4));
    CHECK(Short.GetLeft() == 2);
    CHECK(Short.GetRest().Num() == 2);
}

TEST_CASE("A type's layout hash is the same each time, differs between types, and keeps a renamed member's bytes")
{
    static constexpr uint64 Point = LBinaryLibrary::HashLayout<FBinaryTestPoint>();
    CHECK(Point == LBinaryLibrary::HashLayout<FBinaryTestPoint>());
    CHECK(Point == LBinaryLibrary::HashLayout<FBinaryTestRenamedPoint>());
    CHECK(Point != LBinaryLibrary::HashLayout<FBinaryTestRetypedPoint>());
    CHECK(LBinaryLibrary::HashLayout<TArray<FBinaryTestPoint>>() != Point);
    CHECK(LBinaryLibrary::HashLayout<FBinaryTestValue>() != LBinaryLibrary::HashLayout<FBinaryTestPart>());
    CHECK(LBinaryLibrary::HashLayout<TStaticArray<float, 3>>() != LBinaryLibrary::HashLayout<TStaticArray<float, 4>>());
    CHECK(LBinaryLibrary::HashLayout<TStaticArray<float, 3>>() != LBinaryLibrary::HashLayout<float[3]>());
}
