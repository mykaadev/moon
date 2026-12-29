#include "Rendering/MaterialGraphs/Objects/MSceneValuePlaces.h"

#include "Core/Math/Types/FLinearColor.h"
#include "World/Types/FSceneValue.h"

int32 MSceneValuePlaces::FindOrAdd(FStringView Name)
{
    const FString Key(Name);
    if (const int32* const Known = Places.Find(Key))
    {
        return *Known;
    }
    const int32 Place = Places.Num();
    Places.Add(Key, Place);
    return Place;
}

TArray<FDrawSceneValue> MSceneValuePlaces::Arrange(TArrayView<const FSceneValue> Values) const
{
    TArray<FDrawSceneValue> Arranged;
    Arranged.SetNum(Places.Num());
    for (const FSceneValue& Value : Values)
    {
        const int32* const Place = Places.Find(Value.Name);
        if (Place == nullptr)
        {
            continue;
        }
        FDrawSceneValue& Given = Arranged[*Place];
        Given.bGiven = 1;
        switch (Value.Kind)
        {
        case ESceneValueKind::Number:
            Given.Value = FVector(Value.Number, Value.Number, Value.Number);
            break;
        case ESceneValueKind::Color:
        {
            const FLinearColor Color = FLinearColor::FromColor(Value.Color);
            Given.Value = FVector(Color.R, Color.G, Color.B);
            break;
        }
        case ESceneValueKind::Vector:
            Given.Value = Value.Vector;
            break;
        }
    }
    return Arranged;
}
