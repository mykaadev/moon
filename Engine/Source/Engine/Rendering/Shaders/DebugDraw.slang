// Lines and arrows that a shader adds to the debug drawing of a view, for what only the GPU knows. LVulkanShapesLibrary gives a
// pass the list and draws it with the shapes of the CPU
module DebugDraw;

// What a shape is
public static const uint ShapeLine = 0;
public static const uint ShapePoint = 1;
public static const uint ShapeBillboard = 2;
public static const uint ShapeArrow = 3;

// One shape
public struct FShape
{
    // Where it is relative to the eye, then the width of a line or an arrow, or the side of a point or a billboard
    public float3 From;
    public float Size;

    // The end of a line or an arrow, relative to the eye; then its color, eight bits per channel, red lowest
    public float3 To;
    public uint Color;

    // What it is; a billboard's texture; 1 to draw on top of the scene
    public uint Type;
    public uint Texture;
    public uint OnTop;

    // An arrow's head: how long and wide it is and how round its corners are, as many times the width of its line
    public float HeadLength;
    public float HeadWidth;
    public float HeadRound;
    public uint Unused[2];
};

// The shapes that the shaders of a view add in a frame
public struct FDebugShapes
{
    // The draw of all of them, as indirect drawing reads it: Count is how many there are
    uint Corners;
    uint Count;
    uint FirstCorner;
    uint FirstShape;

    // Where they are, and how many there is room for
    FShape* Shapes;
    uint Most;
    uint Unused;
};

// The head of an arrow where nothing else is asked for, as FDebugArrowHead has it
public static const float DefaultHeadLength = 4.3;
public static const float DefaultHeadWidth = 4.6;
public static const float DefaultHeadRound = 0.3;

// Adds the shape Type from From to To, relative to the eye, Thickness pixels wide, to List. What finds no room is not drawn
void AddShape(FDebugShapes* List, uint Type, float3 From, float3 To, uint Color, float Thickness, bool bOnTop, float3 Head)
{
    uint Index;
    InterlockedAdd(List->Count, 1, Index);
    if (Index >= List->Most)
    {
        InterlockedMin(List->Count, List->Most);
        return;
    }
    FShape Shape = {};
    Shape.From = From;
    Shape.Size = Thickness;
    Shape.To = To;
    Shape.Color = Color;
    Shape.Type = Type;
    Shape.OnTop = bOnTop ? 1 : 0;
    Shape.HeadLength = Head.x;
    Shape.HeadWidth = Head.y;
    Shape.HeadRound = Head.z;
    List->Shapes[Index] = Shape;
}

// Adds the line from From to To, relative to the eye, Thickness pixels wide, to List
public void AddDebugLine(FDebugShapes* List, float3 From, float3 To, uint Color, float Thickness, bool bOnTop)
{
    AddShape(List, ShapeLine, From, To, Color, Thickness, bOnTop, float3(0.0, 0.0, 0.0));
}

// The same with a head at To, whose sizes are as many times Thickness
public void AddDebugArrow(FDebugShapes* List, float3 From, float3 To, uint Color, float Thickness, bool bOnTop,
    float HeadLength = DefaultHeadLength, float HeadWidth = DefaultHeadWidth, float HeadRound = DefaultHeadRound)
{
    AddShape(List, ShapeArrow, From, To, Color, Thickness, bOnTop, float3(HeadLength, HeadWidth, HeadRound));
}
