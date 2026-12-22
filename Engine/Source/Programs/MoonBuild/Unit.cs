namespace MoonBuild;

// What a unit becomes
enum UnitKind
{
    Module,
    EditorModule,
    Game,
    Library,
    Program,
    Tests,
}

// The three ways to build: Debug, Development and Shipping
enum Configuration
{
    Debug,
    Development,
    Shipping,
}

// One thing that the build makes, a library or a program, with all that its files need
class Unit
{
    /** The name of its rule, or of the program */
    public readonly string Name;

    public readonly UnitKind Kind;

    /** The folder of its files */
    public readonly string Directory;

    /** The tree it belongs to, which says where its output goes */
    public readonly SourceTree Tree;

    /** What it uses, in the order of its rule */
    public List<Unit> Dependencies = [];

    /** Those of them that its users see too, as a header in Public includes one of theirs */
    public List<Unit> Shown = [];

    /** The files to compile, with what the build wrote for it */
    public List<string> Sources = [];

    /** The folders of headers for all, and for itself */
    public List<string> Include = [];
    public List<string> PrivateInclude = [];

    /** The defines for all, and for itself */
    public List<string> Defines = [];
    public List<string> PrivateDefines = [];

    /** More flags of the compiler for its own files */
    public List<string> Flags = [];

    /** The libraries of Windows it needs */
    public List<string> System = [];

    /** The shaders it compiles into itself */
    public List<string> Shaders = [];

    /** The .natvis files that tell debuggers how to show its types */
    public List<string> Views = [];

    /** The name of the program's file, which is another than Name for a game */
    public string FileName;

    /** True when its headers define components or behaviors, and the build wrote the file that registers them */
    public bool bFoundTypes;

    public Unit(string Name, UnitKind Kind, string Directory, SourceTree Tree)
    {
        this.Name = Name;
        this.Kind = Kind;
        this.Directory = Directory;
        this.Tree = Tree;
        FileName = Name;
    }

    public bool IsLibrary => Kind == UnitKind.Library;

    public bool IsProgram => Kind is UnitKind.Program or UnitKind.Tests;

    /** The units whose headers it sees: what it uses, and what those show, and so on */
    public List<Unit> GetSeen()
    {
        List<Unit> Seen = [];
        foreach (Unit Each in Dependencies)
        {
            Each.AddShown(Seen);
        }
        Seen.Remove(this);
        return Seen;
    }

    /** All it uses, also through others, each after what it uses itself */
    public List<Unit> GetLinked()
    {
        List<Unit> Linked = [];
        foreach (Unit Each in Dependencies)
        {
            Each.AddLinked(Linked, []);
        }
        return Linked;
    }

    void AddShown(List<Unit> Seen)
    {
        if (Seen.Contains(this))
        {
            return;
        }
        Seen.Add(this);
        foreach (Unit Each in Shown)
        {
            Each.AddShown(Seen);
        }
    }

    void AddLinked(List<Unit> Linked, List<Unit> Way)
    {
        if (Way.Contains(this))
        {
            throw new BuildException("These modules use each other in a circle: " + string.Join(" -> ", Way.Append(this).Select(Each => Each.Name)));
        }
        if (Linked.Contains(this))
        {
            return;
        }
        Way.Add(this);
        foreach (Unit Each in Dependencies)
        {
            Each.AddLinked(Linked, Way);
        }
        Way.RemoveAt(Way.Count - 1);
        Linked.Add(this);
    }
}
