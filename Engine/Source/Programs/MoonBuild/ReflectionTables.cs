using System.Text;
using System.Text.RegularExpressions;

namespace MoonBuild;

// The reflection tables of each unit, written from what its headers mark with MPROPERTY and MSTRUCT
static partial class ReflectionTables
{
    const string Header = "// Generated file. Changes are overwritten on the next build.\n\n";

    /** The types of every unit of a tree, by their own name */
    sealed class TypeIndex
    {
        public readonly Dictionary<string, List<(HeaderType Type, Unit Unit)>> ByName = [];

        public void Add(HeaderType Type, Unit Unit)
        {
            if (!ByName.TryGetValue(Type.Name, out List<(HeaderType, Unit)>? Found))
            {
                Found = [];
                ByName[Type.Name] = Found;
            }
            Found.Add((Type, Unit));
        }

        /** The type that the base Name of Type means: one in the same file or unit first, and one inside another type last */
        public HeaderType? Find(string Name, HeaderType From, Unit Unit)
        {
            if (!ByName.TryGetValue(Name, out List<(HeaderType Type, Unit Unit)>? Found))
            {
                return null;
            }
            Found = [.. Found.OrderBy(Each => Each.Type.bInner)];
            return Found.FirstOrDefault(Each => Each.Type.File == From.File).Type
                ?? Found.FirstOrDefault(Each => Each.Unit == Unit && !Each.Type.bInner).Type
                ?? Found.FirstOrDefault(Each => Each.Unit.Kind != UnitKind.Tests).Type;
        }
    }

    /** The headers of Unit that the build reads for reflection */
    public static List<string> GetHeaders(Unit Unit)
    {
        if (Unit.IsLibrary || (Unit.Kind == UnitKind.Program && !Directory.Exists($"{Unit.Directory}/Private")))
        {
            return [];
        }
        bool bShipping = Unit.Tree.Configuration == Configuration.Shipping;
        string[] Roots = Unit.Kind == UnitKind.Tests ? [$"{Unit.Directory}/Tests"] : [$"{Unit.Directory}/Public", $"{Unit.Directory}/Private"];
        return [.. Roots.SelectMany(Root => Files.Find(Root, ".h")).Where(Each => !bShipping || !Each.Contains("/Private/Developer/")).Order(StringComparer.Ordinal)];
    }

    /** Writes the tables of every unit of Tree that has reflected types or enums, and adds each to its unit */
    public static void Add(SourceTree Tree, string Folder)
    {
        Index = new();
        foreach (Unit Each in Tree.Known.Values.Concat(Tree.Units).Distinct())
        {
            foreach (string File in GetHeaders(Each))
            {
                foreach (HeaderType Type in HeaderReader.Get(File).Types)
                {
                    Index.Add(Type, Each);
                }
            }
        }
        List<string> Wrong = [];
        foreach (Unit Each in Tree.Units)
        {
            CheckSources(Each, Wrong);
        }
        if (Wrong.Count > 0)
        {
            throw new BuildException(string.Join("\n", Wrong));
        }
        foreach (Unit Each in Tree.Units.ToList())
        {
            Write(Each, Folder);
        }
    }

    /** The types of the tree whose tables are being written */
    static TypeIndex Index = new();

    /** True when Type is BBehavior or derives from it */
    public static bool IsBehavior(HeaderType Type, Unit Unit) => DerivesFrom(Type, "BBehavior", Unit, 0);

    /** True when Type derives from SSubsystem */
    public static bool IsSubsystem(HeaderType Type, Unit Unit) => !Type.bTemplate && DerivesFrom(Type, "SSubsystem", Unit, 0);

    /** True when the build writes a table for Type: it has properties, an MSTRUCT, or is a behavior */
    public static bool HasTable(HeaderType Type, Unit Unit) => !Type.bTemplate && (GetMembers(Type, Unit).Count > 0 || Type.Specifiers != null || IsBehavior(Type, Unit));

    /** The bases of Type that MSTRUCT(Kind) marks, whose kinds Type belongs to */
    public static List<HeaderType> GetKinds(HeaderType Type, Unit Unit, int Depth = 0)
    {
        List<HeaderType> Kinds = [];
        foreach (string Base in Depth < 32 ? Type.Bases : [])
        {
            if (Index.Find(Base, Type, Unit) is HeaderType Found && Found != Type)
            {
                Kinds.AddRange(Found.Specifiers?.Contains("Kind") == true ? [Found] : []);
                Kinds.AddRange(GetKinds(Found, Unit, Depth + 1));
            }
        }
        return [.. Kinds.Distinct()];
    }

    /** The names that files had for Type before, which MSTRUCT(Redirect("Old")) gives */
    public static List<string> GetOldNames(HeaderType Type) => [.. (Type.Specifiers ?? []).Select(Each => OldName().Match(Each)).Where(Each => Each.Success).Select(Each => Each.Groups[1].Value)];

    static bool DerivesFrom(HeaderType Type, string Name, Unit Unit, int Depth)
    {
        if (Type.Name == Name)
        {
            return true;
        }
        return Depth < 32 && Type.Bases.Any(Base => Base == Name || (Index.Find(Base, Type, Unit) is HeaderType Found && Found != Type && DerivesFrom(Found, Name, Unit, Depth + 1)));
    }

    /** The members of Type with those of its bases first, each with the type that declares it */
    static List<(HeaderType Owner, HeaderMember Member)> GetMembers(HeaderType Type, Unit Unit, int Depth = 0)
    {
        List<(HeaderType, HeaderMember)> Members = [];
        if (Depth < 32)
        {
            foreach (string Base in Type.Bases)
            {
                if (Index.Find(Base, Type, Unit) is HeaderType Found && Found != Type)
                {
                    Members.AddRange(GetMembers(Found, Unit, Depth + 1));
                }
            }
        }
        Members.AddRange(Type.Members.Select(Each => (Type, Each)));
        return Members;
    }

    /** Stops at an MPROPERTY in a .cpp file, which the build does not read */
    static void CheckSources(Unit Unit, List<string> Wrong)
    {
        foreach (string Source in Unit.Sources.Where(Each => Each.StartsWith(Unit.Directory + "/")))
        {
            string Text = File.ReadAllText(Source);
            Match Found = MarkedLine().Match(Text);
            if (Found.Success)
            {
                int Line = Text[..Found.Index].Count(Each => Each == '\n') + 1;
                Wrong.Add($"{Source}({Line}): MPROPERTY and MSTRUCT work in headers only. Move the type to a .h file beside it.");
            }
        }
    }

    static void Write(Unit Unit, string Folder)
    {
        List<string> Headers = GetHeaders(Unit);
        if (Headers.Count == 0 || (Unit.Name != "Core" && !Unit.GetLinked().Any(Each => Each.Name == "Core")))
        {
            return;
        }
        StringBuilder Includes = new(), Tags = new(), Bodies = new();
        foreach (string File in Headers)
        {
            HeaderFacts Facts = HeaderReader.Get(File);
            bool bUsed = false;
            foreach (HeaderType Type in Facts.Types.Where(Each => HasTable(Each, Unit)))
            {
                bUsed = true;
                WriteType(Type, GetMembers(Type, Unit), Unit.Tree.Configuration != Configuration.Shipping, Tags, Bodies);
            }
            foreach (HeaderEnum Enum in Facts.Enums)
            {
                bUsed = true;
                WriteEnum(Enum, Bodies);
            }
            if (bUsed)
            {
                string Root = new[] { "Public", "Private/Developer", "Private", "Tests" }.Select(Each => $"{Unit.Directory}/{Each}/").First(File.StartsWith);
                Includes.Append($"#include \"{File[Root.Length..]}\"\n");
            }
        }
        if (Bodies.Length == 0)
        {
            return;
        }
        string TablesFile = $"{Folder}/{Unit.Name}Reflection.cpp";
        Files.WriteIfChanged(TablesFile, $"{Header}#include \"Core/Reflection/Libraries/LReflectionLibrary.h\"\n{Includes}\n{Tags}{Bodies}");
        Unit.Sources.Add(TablesFile);
    }

    /** Writes the table of Type; with bComments, the comment above a member that the editor shows is its Tooltip when it has none */
    static void WriteType(HeaderType Type, List<(HeaderType Owner, HeaderMember Member)> Members, bool bComments, StringBuilder Tags, StringBuilder Bodies)
    {
        string Key = Type.Qualified.Replace("::", "_");
        Bodies.Append(Begin(Type.Condition)).Append($"template <>\nvoid LReflectionLibrary::DescribeMembers<{Type.Qualified}>(FMemberList& List)\n{{\n");
        Bodies.Append($"    SetType(List, \"{Type.Name}\"{GetSpecifiers(Type.Specifiers ?? [])});\n");
        foreach ((HeaderType Owner, HeaderMember Member) in Members)
        {
            string Tag = $"FReflected_{Key}_{Member.Name}";
            string? Condition = Member.Condition != Type.Condition ? Member.Condition : null;
            Tags.Append(Begin(Type.Condition)).Append(Begin(Condition));
            Tags.Append($"struct {Tag} final\n{{\n    friend FPropertyInfo& ReachMember({Tag}, FMemberList& List);\n}};\n");
            Tags.Append($"template struct TReflectedMember<{Tag}, {Type.Qualified}, &{Owner.Qualified}::{Member.Name}>;\n");
            Tags.Append(End(Condition)).Append(End(Type.Condition)).Append('\n');
            Bodies.Append(Begin(Condition));
            Bodies.Append($"    SetProperty(List, ReachMember({Tag}(), List), \"{Member.Name}\"{GetSpecifiers(Member.Specifiers)}{(bComments ? GetCommentTooltip(Member) : "")});\n");
            Bodies.Append(End(Condition));
        }
        Bodies.Append("}\n").Append(End(Type.Condition)).Append('\n');
    }

    static void WriteEnum(HeaderEnum Enum, StringBuilder Bodies)
    {
        Bodies.Append(Begin(Enum.Condition)).Append($"template <>\nvoid LReflectionLibrary::DescribeEnumerators<{Enum.Qualified}>(FEnumInfo& Info)\n{{\n    Info.Name = \"{Enum.Name}\";\n");
        for (int Index = 0; Index < Enum.Values.Count; ++Index)
        {
            if (Enum.Values[Index] != "Count")
            {
                string? Condition = Enum.ValueConditions[Index] != Enum.Condition ? Enum.ValueConditions[Index] : null;
                Bodies.Append(Begin(Condition));
                Bodies.Append($"    Info.Names.Add(\"{Enum.Values[Index]}\");\n    Info.Values.Add(static_cast<int64>({Enum.Qualified}::{Enum.Values[Index]}));\n");
                Bodies.Append(End(Condition));
            }
        }
        Bodies.Append("}\n").Append(End(Enum.Condition)).Append('\n');
    }

    /** The #if line of Condition, as its header has it; nothing without one; an inner one only when it differs */
    public static string Begin(string? Condition) => Condition != null ? $"#if {Condition}\n" : "";

    public static string End(string? Condition) => Condition != null ? "#endif\n" : "";

    /** The specifiers as arguments, each named in FPropertySpecifiers */
    static string GetSpecifiers(List<string> Specifiers) => string.Concat(Specifiers.Select(Each => $", FPropertySpecifiers::{Each}"));

    /** The comment above Member as its Tooltip; nothing when it has one, does not show, or is a setting, which Shipping builds describe too */
    static string GetCommentTooltip(HeaderMember Member)
    {
        bool bShows = Member.Specifiers.Any(Each => Each is "EditAnywhere" or "VisibleAnywhere");
        if (Member.Comment == "" || !bShows || Member.Specifiers.Any(Each => Each == "Setting" || Each.StartsWith("Tooltip(")))
        {
            return "";
        }
        return $", FPropertySpecifiers::Tooltip(\"{Member.Comment.Replace("\\", "\\\\").Replace("\"", "\\\"")}\")";
    }

    [GeneratedRegex(@"^[ \t]*(?:MPROPERTY\(|(?:struct|class)[ \t]+MSTRUCT\()", RegexOptions.Multiline)]
    private static partial Regex MarkedLine();

    [GeneratedRegex(@"^Redirect\(\s*""([^""]+)""\s*\)$")]
    private static partial Regex OldName();
}
