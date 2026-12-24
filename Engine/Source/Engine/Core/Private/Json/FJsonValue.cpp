#include "Json/FJsonValue.h"

#include "Json/Library/FJsonWriter.h"

const FJsonValue* FJsonValue::Find(FStringView Key) const
{
    for (int32 Index = Keys.Num() - 1; Index >= 0; --Index)
    {
        if (Keys[Index] == Key)
        {
            return &Items[Index];
        }
    }
    return nullptr;
}

FString FJsonValue::FindText(FStringView Key) const
{
    const FJsonValue* const Found = Find(Key);
    return Found != nullptr && Found->Type == EJsonType::String ? Found->Text : FString();
}

FString FJsonValue::ToText() const
{
    switch (Type)
    {
    case EJsonType::Null:   return FJsonWriter::Null();
    case EJsonType::Bool:   return Text;
    case EJsonType::Number: return Text;
    case EJsonType::String: return FJsonWriter::String(Text);
    case EJsonType::Array:
    {
        TArray<FString> Values;
        for (const FJsonValue& Item : Items)
        {
            Values.Add(Item.ToText());
        }
        return FJsonWriter::Array(Values);
    }
    case EJsonType::Object:
    {
        TArray<FJsonField> Fields;
        for (int32 Index = 0; Index < Items.Num(); ++Index)
        {
            Fields.Add(FJsonField(Keys[Index], Items[Index].ToText()));
        }
        return FJsonWriter::Object(Fields);
    }
    }
    return FJsonWriter::Null();
}
