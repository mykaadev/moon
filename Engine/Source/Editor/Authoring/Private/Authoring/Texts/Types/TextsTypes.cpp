#include "Authoring/Texts/Types/TextsTypes.h"

FString FTextPlace::ToText() const
{
    TArray<FString> Parts = {Owner};
    if (Entity.IsValid())
    {
        // Entities can share a name, and the start of the id tells them apart
        Parts.Add(FString::Format("{} ({})", Name, Entity.ToString().Left(8)));
    }
    else if (!Name.IsEmpty())
    {
        Parts.Add(Name);
    }
    if (!Property.IsEmpty())
    {
        Parts.Add(Property);
    }
    return FString::Join(Parts, ": ");
}

const FProjectText* FProjectTexts::Find(const FString& Id) const
{
    const int32* const Index = Indices.Find(Id);
    return Index != nullptr ? &Texts[*Index] : nullptr;
}

bool FProjectTexts::IsCategoryBefore(FStringView Left, FStringView Right)
{
    for (int32 Index = 0; Index < LMathLibrary::Min(Left.Len(), Right.Len()); ++Index)
    {
        if (Left[Index] != Right[Index])
        {
            // A dot starts what is inside, before a category with a longer name, such as Items-Old
            return Left[Index] == '.' || (Right[Index] != '.' && Left[Index] < Right[Index]);
        }
    }
    return Left.Len() < Right.Len();
}

bool FProjectTexts::IsCategoryInside(FStringView Category, FStringView Around)
{
    return Around.IsEmpty() || Category == Around || (Category.StartsWith(Around) && Category.Len() > Around.Len() && Category[Around.Len()] == '.');
}
