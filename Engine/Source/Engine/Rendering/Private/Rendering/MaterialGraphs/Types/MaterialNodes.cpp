#include "Rendering/MaterialGraphs/Types/MaterialNodes.h"

#include "Rendering/MaterialGraphs/Objects/MMaterialWriter.h"

void FMaterialSurfaceNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Box;
    Out.Hue = EUIHue::Gold;
    Out.AddInput("Color", FMaterialNode::Color);
    Out.AddInput("Metallic", Number);
    Out.AddInput("Roughness", Number);
    Out.AddInput("Normal", Normal);
    Out.AddInput("Glow", FMaterialNode::Color);
    Out.AddInput("GlowStrength", Number).Label = "Glow Strength";
    Out.AddInput("Opacity", Number);
    Out.AddInput("Occlusion", Number).Show = EGraphShow::WhenSet;
    FGraphPin& Glass = Out.AddField("bGlass");
    Glass.Label = "Glass";
    Glass.Show = EGraphShow::WhenSet;
}

void FMaterialSurfaceNode::Write(MMaterialWriter& Writer) const
{
    Writer.WriteCover("Opacity", Opacity, bGlass);
    Writer.Give("Color", FMaterialTerm(Writer.ReadAs(3, "Color", Color), 3));
    Writer.Give("Metallic", FMaterialTerm(Writer.ReadAs(1, "Metallic", Metallic), 1));
    Writer.Give("Roughness", FMaterialTerm(Writer.ReadAs(1, "Roughness", Roughness), 1));
    Writer.Give("Normal", Writer.ReadOr("Normal", FMaterialTerm("float3(0.0, 0.0, 1.0)", 3)));
    const FString Light = Writer.ReadAs(3, "Glow", Glow);
    const FString Strength = Writer.ReadAs(1, "GlowStrength", GlowStrength);
    Writer.Give("Glow", FMaterialTerm(FString::Format("{} * {}", Light, Strength), 3));
    Writer.Give("Occlusion", FMaterialTerm(Writer.ReadAs(1, "Occlusion", Occlusion), 1));
}

void FMaterialNumberNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Type;
    Out.Hue = EUIHue::Green;
    Out.AddField("Name").Show = EGraphShow::WhenSet;
    Out.AddField("Value");
    Out.AddOutput("Number", FMaterialNode::Number);
}

void FMaterialNumberNode::Write(MMaterialWriter& Writer) const
{
    Writer.Give("Number", Writer.Keep(Value, Name));
}

void FMaterialColorNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Palette;
    Out.Hue = EUIHue::Blue;
    Out.AddField("Name").Show = EGraphShow::WhenSet;
    Out.AddField("Value");
    Out.AddOutput("Color", FMaterialNode::Color);
}

void FMaterialColorNode::Write(MMaterialWriter& Writer) const
{
    Writer.Give("Color", Writer.Keep(Value, Name));
}

void FMaterialSceneValueNode::Describe(FGraphNodeDesc& Out) const
{
    // What it gives without the scene, and the pin, are of its kind
    static constexpr FStringView Else[] = {"ElseNumber", "ElseColor", "ElseVector"};
    static constexpr FName Types[] = {Number, Color, Three};
    const int32 Index = static_cast<int32>(Kind);
    Out.Icon = EUIIcon::Settings;
    Out.Hue = EUIHue::Mint;
    Out.AddField("Name");
    Out.AddField(Else[Index]).Label = "Otherwise";
    AddResult(Out, "Value", Types[Index]);
}

void FMaterialSceneValueNode::Write(MMaterialWriter& Writer) const
{
    FMaterialTerm Else;
    switch (Kind)
    {
    case ESceneValueKind::Number:
        Else = Writer.Keep(ElseNumber);
        break;
    case ESceneValueKind::Color:
        Else = Writer.Keep(ElseColor);
        break;
    case ESceneValueKind::Vector:
        Else = Writer.Keep(ElseVector);
        break;
    }
    Writer.Give("Value", Writer.ReadScene(Name, Else));
}

void FMaterialImageNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Image;
    Out.Hue = EUIHue::Teal;
    Out.AddField("Name").Show = EGraphShow::WhenSet;
    Out.AddField("Image");
    FGraphPin& Holds = Out.AddField("bNumbers");
    Holds.Label = "Holds Numbers";
    Holds.Show = EGraphShow::WhenSet;
    Out.AddInput("Place", Two);
    Out.AddField("Tiling").Show = EGraphShow::WhenSet;
    AddResult(Out, "Color", FMaterialNode::Color);
    for (const FStringView Channel : {"Red", "Green", "Blue", "Alpha"})
    {
        AddResult(Out, Channel, Number).Show = bNumbers ? EGraphShow::Always : EGraphShow::WhenOpen;
    }
}

void FMaterialImageNode::Write(MMaterialWriter& Writer) const
{
    const FMaterialPlace Place = Writer.ReadPlace("Place", Tiling);
    const EMaterialImage Colors = Writer.CutsHoles("Alpha") ? EMaterialImage::CutOut : EMaterialImage::Color;
    const FString Texture = Writer.KeepImage(Image, bNumbers ? EMaterialImage::Numbers : Colors, Name);
    const FMaterialTerm Sample = Writer.Set(4, FString::Format("ReadImage({}, {}, {}, {})", Texture, Place.Place, Place.AcrossX, Place.AcrossY));
    Writer.Give("Color", FMaterialTerm(Sample.Code + ".rgb", 3));
    Writer.Give("Red", FMaterialTerm(Sample.Code + ".r", 1));
    Writer.Give("Green", FMaterialTerm(Sample.Code + ".g", 1));
    Writer.Give("Blue", FMaterialTerm(Sample.Code + ".b", 1));
    Writer.Give("Alpha", FMaterialTerm(Sample.Code + ".a", 1));
}

void FMaterialNormalImageNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Image;
    Out.Hue = EUIHue::Violet;
    Out.AddField("Name").Show = EGraphShow::WhenSet;
    Out.AddField("Image");
    Out.AddInput("Place", Two);
    Out.AddInput("Strength", Number);
    Out.AddField("Tiling").Show = EGraphShow::WhenSet;
    AddResult(Out, "Normal", Normal);
}

void FMaterialNormalImageNode::Write(MMaterialWriter& Writer) const
{
    const FMaterialPlace Place = Writer.ReadPlace("Place", Tiling);
    const FString Texture = Writer.KeepImage(Image, EMaterialImage::Numbers, Name);
    const FString Much = Writer.ReadAs(1, "Strength", Strength);
    Writer.Give("Normal", Writer.Set(3, FString::Format("ReadTilt({}, {}, {}, {}, {})", Texture, Place.Place, Place.AcrossX, Place.AcrossY, Much)));
}

void FMaterialTexturePlaceNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Grid;
    Out.Hue = EUIHue::Mint;
    Out.AddInput("Tiling", Two);
    Out.AddInput("Offset", Two);
    AddResult(Out, "Place", Two);
}

void FMaterialTexturePlaceNode::Write(MMaterialWriter& Writer) const
{
    const FString Times = Writer.ReadAs(2, "Tiling", Tiling);
    const FString Moved = Writer.ReadAs(2, "Offset", Offset);
    Writer.Give("Place", Writer.Set(2, FString::Format("At.Texture * {} + {}", Times, Moved)));
}

void FMaterialWorldPlaceNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Map;
    Out.Hue = EUIHue::Sand;
    AddResult(Out, "Place", Three);
}

void FMaterialWorldPlaceNode::Write(MMaterialWriter& Writer) const
{
    Writer.Give("Place", FMaterialTerm("At.World", 3));
}

void FMaterialFacingNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Move;
    Out.Hue = EUIHue::Sand;
    AddResult(Out, "Way", Three);
}

void FMaterialFacingNode::Write(MMaterialWriter& Writer) const
{
    Writer.MarkFacing();
    Writer.Give("Way", FMaterialTerm("At.Normal", 3));
}

void FMaterialDistanceNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Eye;
    Out.Hue = EUIHue::Green;
    Out.AddOutput("Distance", Number);
}

void FMaterialDistanceNode::Write(MMaterialWriter& Writer) const
{
    Writer.MarkMoving();
    Writer.Give("Distance", FMaterialTerm("At.Distance", 1));
}

void FMaterialTimeNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::History;
    Out.Hue = EUIHue::Green;
    Out.AddOutput("Seconds", Number);
}

void FMaterialTimeNode::Write(MMaterialWriter& Writer) const
{
    Writer.MarkMoving();
    Writer.Give("Seconds", FMaterialTerm("At.Time", 1));
}

void FMaterialAddNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Plus;
    Out.Hue = EUIHue::Steel;
    Out.AddInput("First", Any);
    Out.AddInput("Second", Any);
    AddResult(Out, "Result", Any);
}

void FMaterialAddNode::Write(MMaterialWriter& Writer) const
{
    FMaterialTerm One = Writer.Read("First", First);
    FMaterialTerm Other = Writer.Read("Second", Second);
    const int32 Width = Writer.Match(One, Other);
    Writer.Give("Result", Writer.Set(Width, FString::Format("{} + {}", One.Code, Other.Code)));
}

void FMaterialSubtractNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Plus;
    Out.Hue = EUIHue::Steel;
    Out.AddInput("First", Any);
    Out.AddInput("Second", Any);
    AddResult(Out, "Result", Any);
}

void FMaterialSubtractNode::Write(MMaterialWriter& Writer) const
{
    FMaterialTerm One = Writer.Read("First", First);
    FMaterialTerm Other = Writer.Read("Second", Second);
    const int32 Width = Writer.Match(One, Other);
    Writer.Give("Result", Writer.Set(Width, FString::Format("{} - {}", One.Code, Other.Code)));
}

void FMaterialMultiplyNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Plus;
    Out.Hue = EUIHue::Steel;
    Out.AddInput("First", Any);
    Out.AddInput("Second", Any);
    AddResult(Out, "Result", Any);
}

void FMaterialMultiplyNode::Write(MMaterialWriter& Writer) const
{
    FMaterialTerm One = Writer.Read("First", First);
    FMaterialTerm Other = Writer.Read("Second", Second);
    const int32 Width = Writer.Match(One, Other);
    Writer.Give("Result", Writer.Set(Width, FString::Format("{} * {}", One.Code, Other.Code)));
}

void FMaterialDivideNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Plus;
    Out.Hue = EUIHue::Steel;
    Out.AddInput("First", Any);
    Out.AddInput("Second", Any);
    AddResult(Out, "Result", Any);
}

void FMaterialDivideNode::Write(MMaterialWriter& Writer) const
{
    FMaterialTerm One = Writer.Read("First", First);
    FMaterialTerm Other = Writer.Read("Second", Second);
    const int32 Width = Writer.Match(One, Other);
    Writer.Give("Result", Writer.Set(Width, FString::Format("Divide({}, {})", One.Code, Other.Code)));
}

void FMaterialPowerNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Plus;
    Out.Hue = EUIHue::Steel;
    Out.AddInput("Value", Any);
    Out.AddInput("Exponent", Any);
    AddResult(Out, "Result", Any);
}

void FMaterialPowerNode::Write(MMaterialWriter& Writer) const
{
    FMaterialTerm One = Writer.Read("Value", Value);
    FMaterialTerm Other = Writer.Read("Exponent", Exponent);
    const int32 Width = Writer.Match(One, Other);
    Writer.Give("Result", Writer.Set(Width, FString::Format("pow(max({}, 0.0), {})", One.Code, Other.Code)));
}

void FMaterialMixNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Plus;
    Out.Hue = EUIHue::Steel;
    Out.AddInput("First", Any);
    Out.AddInput("Second", Any);
    Out.AddInput("Share", Number);
    AddResult(Out, "Result", Any);
}

void FMaterialMixNode::Write(MMaterialWriter& Writer) const
{
    FMaterialTerm One = Writer.Read("First", First);
    FMaterialTerm Other = Writer.Read("Second", Second);
    const int32 Width = Writer.Match(One, Other);
    const FString Part = Writer.ReadAs(1, "Share", Share);
    Writer.Give("Result", Writer.Set(Width, FString::Format("lerp({}, {}, saturate({}))", One.Code, Other.Code, Part)));
}

void FMaterialClampNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Plus;
    Out.Hue = EUIHue::Steel;
    Out.AddInput("Value", Any);
    Out.AddInput("Least", Number);
    Out.AddInput("Most", Number);
    AddResult(Out, "Result", Any);
}

void FMaterialClampNode::Write(MMaterialWriter& Writer) const
{
    const FMaterialTerm Taken = Writer.Read("Value", Value);
    const FString LeastCode = Writer.ReadAs(1, "Least", Least);
    const FString MostCode = Writer.ReadAs(1, "Most", Most);
    Writer.Give("Result", Writer.Set(Taken.Width, FString::Format("clamp({}, {}, {})", Taken.Code, LeastCode, MostCode)));
}

void FMaterialOneMinusNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Plus;
    Out.Hue = EUIHue::Steel;
    Out.AddInput("Value", Any);
    AddResult(Out, "Result", Any);
}

void FMaterialOneMinusNode::Write(MMaterialWriter& Writer) const
{
    const FMaterialTerm Taken = Writer.Read("Value", Value);
    Writer.Give("Result", Writer.Set(Taken.Width, FString::Format("1.0 - {}", Taken.Code)));
}

void FMaterialSineNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Plus;
    Out.Hue = EUIHue::Steel;
    Out.AddInput("Value", Any);
    AddResult(Out, "Result", Any);
}

void FMaterialSineNode::Write(MMaterialWriter& Writer) const
{
    const FMaterialTerm Taken = Writer.Read("Value", Value);
    Writer.Give("Result", Writer.Set(Taken.Width, FString::Format("sin({} * 6.2831853)", Taken.Code)));
}

void FMaterialRemapNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Plus;
    Out.Hue = EUIHue::Steel;
    Out.AddInput("Value", Any);
    Out.AddInput("FromLow", Number).Label = "From Low";
    Out.AddInput("FromHigh", Number).Label = "From High";
    Out.AddInput("ToLow", Number).Label = "To Low";
    Out.AddInput("ToHigh", Number).Label = "To High";
    AddResult(Out, "Result", Any);
}

void FMaterialRemapNode::Write(MMaterialWriter& Writer) const
{
    const FMaterialTerm Taken = Writer.Read("Value", Value);
    const FString FromLowCode = Writer.ReadAs(1, "FromLow", FromLow);
    const FString FromHighCode = Writer.ReadAs(1, "FromHigh", FromHigh);
    const FString ToLowCode = Writer.ReadAs(1, "ToLow", ToLow);
    const FString ToHighCode = Writer.ReadAs(1, "ToHigh", ToHigh);
    Writer.Give("Result", Writer.Set(Taken.Width, FString::Format("Remap({}, {}, {}, {}, {})", Taken.Code, FromLowCode, FromHighCode, ToLowCode, ToHighCode)));
}

void FMaterialStepNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Plus;
    Out.Hue = EUIHue::Steel;
    Out.AddInput("Value", Any);
    Out.AddInput("From", Number);
    Out.AddInput("To", Number);
    AddResult(Out, "Result", Any);
}

void FMaterialStepNode::Write(MMaterialWriter& Writer) const
{
    const FMaterialTerm Taken = Writer.Read("Value", Value);
    const FString FromCode = Writer.ReadAs(1, "From", From);
    const FString ToCode = Writer.ReadAs(1, "To", To);
    Writer.Give("Result", Writer.Set(Taken.Width, FString::Format("StepBetween({}, {}, {})", Taken.Code, FromCode, ToCode)));
}

void FMaterialSplitNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Plus;
    Out.Hue = EUIHue::Steel;
    Out.AddInput("Value", Any);
    AddResult(Out, "X", Number);
    AddResult(Out, "Y", Number);
    AddResult(Out, "Z", Number);
}

void FMaterialSplitNode::Write(MMaterialWriter& Writer) const
{
    const FMaterialTerm Taken = Writer.ReadOr("Value", FMaterialTerm());
    static constexpr FStringView Letters = "XYZ";
    for (int32 Index = 0; Index < Letters.Len(); ++Index)
    {
        // One number is the same in each place, and what is not there is 0
        const FString Code = Taken.Width == 1 ? Taken.Code : FString::Format("{}.{}", Taken.Code, FStringView("xyz").Mid(Index, 1));
        Writer.Give(Letters.Mid(Index, 1), FMaterialTerm(Index < Taken.Width || Taken.Width == 1 ? Code : FString("0.0"), 1));
    }
}

void FMaterialJoinNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Plus;
    Out.Hue = EUIHue::Steel;
    Out.AddInput("X", Number);
    Out.AddInput("Y", Number);
    Out.AddInput("Z", Number);
    AddResult(Out, "Two", FMaterialNode::Two);
    AddResult(Out, "Three", FMaterialNode::Three);
}

void FMaterialJoinNode::Write(MMaterialWriter& Writer) const
{
    const FString First = Writer.ReadAs(1, "X", X);
    const FString Second = Writer.ReadAs(1, "Y", Y);
    const FString Third = Writer.ReadAs(1, "Z", Z);
    Writer.Give("Two", FMaterialTerm(FString::Format("float2({}, {})", First, Second), 2));
    Writer.Give("Three", FMaterialTerm(FString::Format("float3({}, {}, {})", First, Second, Third), 3));
}

void FMaterialNoiseNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Layers;
    Out.Hue = EUIHue::Orange;
    Out.AddInput("Place", Any);
    Out.AddInput("Size", Number);
    Out.AddField("Detail");
    AddResult(Out, "Result", Number);
}

void FMaterialNoiseNode::Write(MMaterialWriter& Writer) const
{
    const FMaterialTerm Place = Writer.ReadOr("Place", FMaterialTerm("At.World", 3));
    const FString Large = Writer.ReadAs(1, "Size", Size);
    const FString Layers = Writer.Keep(static_cast<float>(Detail)).Code;
    const FString Whole = Place.Width == 2 ? FString::Format("float3({}, 0.0)", Place.Code) : Place.Width == 1 ? FString::Format("float3({}, 0.0, 0.0)", Place.Code) : Place.Code;
    Writer.Give("Result", Writer.Set(1, FString::Format("GetNoise({} / max({}, 0.001), {})", Whole, Large, Layers)));
}

void FMaterialEdgeNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Moon;
    Out.Hue = EUIHue::Orange;
    Out.AddInput("Power", Number);
    AddResult(Out, "Result", Number);
}

void FMaterialEdgeNode::Write(MMaterialWriter& Writer) const
{
    Writer.MarkMoving();
    Writer.MarkFacing();
    const FString Close = Writer.ReadAs(1, "Power", Power);
    Writer.Give("Result", Writer.Set(1, FString::Format("GetEdge(At, {})", Close)));
}

void FMaterialSetValueNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Save;
    Out.Hue = EUIHue::Pink;
    Out.bPicture = true;
    Out.AddField("Name");
    Out.AddInput("Value", Any);
}

void FMaterialSetValueNode::Write(MMaterialWriter& Writer) const
{
    Writer.Give("Value", Writer.Read("Value", Value));
}

void FMaterialGetValueNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Link;
    Out.Hue = EUIHue::Pink;
    Out.AddField("Name");
    AddResult(Out, "Value", Any);
}

void FMaterialGetValueNode::Write(MMaterialWriter& Writer) const
{
    Writer.Give("Value", Writer.ReadNamed(Name));
}

void FMaterialCodeNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Code;
    Out.Hue = EUIHue::Violet;
    Out.Subject = Name;
    for (const FString& Input : Inputs)
    {
        Out.AddInput(Input, Any);
    }
    static constexpr FName Types[] = {Number, Two, FMaterialNode::Color};
    AddResult(Out, "Result", Types[static_cast<int32>(Result)]);
}

void FMaterialCodeNode::Write(MMaterialWriter& Writer) const
{
    TArray<FMaterialTerm> Terms;
    for (const FString& Input : Inputs)
    {
        Terms.Add(Writer.ReadOr(Input, FMaterialTerm()));
    }
    Writer.Give("Result", Writer.Call(static_cast<int32>(Result) + 1, Code, Inputs, Terms));
}
