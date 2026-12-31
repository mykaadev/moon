#include "LocalizationEditor/TextFits/Libraries/LTextFitsLibrary.h"

#include "Core/Strings/Libraries/LTextFormatLibrary.h"

TArray<FString> LTextFitsLibrary::GetSamples(FStringView Words)
{
    const auto Fill = [Words](FStringView Chosen, FStringView Form)
    {
        return LTextFormatLibrary::Format(Words, "", [Chosen, Form](FStringView Name)
        {
            FTextValue Value;
            Value.Form = Name == Chosen ? FString(Form) : FString();
            return TOptional<FTextValue>(MoveTemp(Value));
        });
    };
    TArray<FString> Samples = {Fill("", "")};
    for (const FTextPiece& Piece : LTextFormatLibrary::Split(Words))
    {
        for (const FString& Option : FString(Piece.Options).Split("|", true))
        {
            const int32 Colon = Option.Find(":");
            if (Colon != IndexNone)
            {
                Samples.AddUnique(Fill(Piece.Name, Option.Left(Colon)));
            }
        }
    }
    return Samples;
}

TOptional<float> LTextFitsLibrary::GetWidth(const FWidgetTree& Tree, int32 Index)
{
    const FWidgetNode& Node = Tree.Nodes[Index];
    if (Node.Anchor != EWidgetAnchor::Fill)
    {
        return Node.Size.X > 0.0f ? TOptional<float>(Node.Size.X) : TOptional<float>();
    }
    const TOptional<float> Parent = Node.ParentIndex >= 0 ? GetWidth(Tree, Node.ParentIndex) : TOptional<float>();
    if (!Parent.IsSet())
    {
        return {};
    }
    const FWidgetContent* const Around = Tree.Nodes[Node.ParentIndex].What.Get();
    const float Room = Around != nullptr ? Around->GetInsideWidth(*Parent) : *Parent;
    return LMathLibrary::Max(Room - Node.Offset.X * 2.0f, 0.0f);
}
