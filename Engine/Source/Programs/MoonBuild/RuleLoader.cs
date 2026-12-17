using System.Reflection;
using System.Security.Cryptography;
using System.Text;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;

namespace MoonBuild;

// Compiles the rules, which are C#, and reads them. The result is kept until a rule changes
//
//     Dictionary<string, Rule> Rules = RuleLoader.Load(Files, CacheFolder);
static class RuleLoader
{
    const string Usings = "global using MoonBuild;";

    /** The rules in Files, by the name of their class */
    public static Dictionary<string, Rule> Load(IReadOnlyList<string> Files, string CacheFolder)
    {
        StringBuilder All = new(File.GetLastWriteTimeUtc(typeof(Rule).Assembly.Location).Ticks.ToString());
        List<string> Texts = [];
        foreach (string Name in Files)
        {
            Texts.Add(File.ReadAllText(Name));
            All.Append('\n').Append(Name).Append('\n').Append(Texts[^1]);
        }
        string Key = Convert.ToHexString(SHA256.HashData(Encoding.UTF8.GetBytes(All.ToString())))[..16];
        string Compiled = Path.Combine(CacheFolder, $"Rules-{Key}.dll");
        if (!File.Exists(Compiled))
        {
            Compile(Files, Texts, Compiled);
        }

        Dictionary<string, Rule> Rules = [];
        foreach (Type Type in Assembly.LoadFrom(Compiled).GetTypes())
        {
            if (Type.IsSubclassOf(typeof(Rule)) && !Type.IsAbstract)
            {
                Rules[Type.Name] = (Rule)Activator.CreateInstance(Type, true)!;
            }
        }
        return Rules;
    }

    /** The value of the field Name of Rule, or Missing when it has none */
    public static T Get<T>(Rule Rule, string Name, T Missing)
    {
        FieldInfo? Field = Rule.GetType().GetField(Name, BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic);
        if (Field == null)
        {
            return Missing;
        }
        return Field.GetValue(Rule) is T Value ? Value : throw new BuildException($"{Rule.GetType().Name}: {Name} must be a {typeof(T).Name}");
    }

    /** Fails when Rule has a field that is not one of Known, so a wrong spelling does not pass unseen */
    public static void CheckFields(Rule Rule, string[] Known)
    {
        foreach (FieldInfo Field in Rule.GetType().GetFields(BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic))
        {
            if (!Known.Contains(Field.Name))
            {
                throw new BuildException($"{Rule.GetType().Name}: there is no setting '{Field.Name}'. {Names.Suggest(Field.Name, Known)}");
            }
        }
    }

    static void Compile(IReadOnlyList<string> Files, List<string> Texts, string Output)
    {
        List<SyntaxTree> Trees = [CSharpSyntaxTree.ParseText(Usings)];
        for (int Index = 0; Index < Files.Count; ++Index)
        {
            Trees.Add(CSharpSyntaxTree.ParseText(Texts[Index], path: Files[Index]));
        }
        string Runtime = Path.GetDirectoryName(typeof(object).Assembly.Location)!;
        MetadataReference[] References =
        [
            MetadataReference.CreateFromFile(typeof(object).Assembly.Location),
            MetadataReference.CreateFromFile(Path.Combine(Runtime, "System.Runtime.dll")),
            MetadataReference.CreateFromFile(typeof(Rule).Assembly.Location),
        ];
        CSharpCompilationOptions Options = new(OutputKind.DynamicallyLinkedLibrary);
        CSharpCompilation Compilation = CSharpCompilation.Create(Path.GetFileNameWithoutExtension(Output), Trees, References, Options);
        using MemoryStream Bytes = new();
        var Result = Compilation.Emit(Bytes);
        if (!Result.Success)
        {
            IEnumerable<string> Errors = Result.Diagnostics.Where(Each => Each.Severity == DiagnosticSeverity.Error).Select(Each =>
            {
                FileLinePositionSpan Place = Each.Location.GetLineSpan();
                return $"{Place.Path}:{Place.StartLinePosition.Line + 1}: {Each.GetMessage()}";
            });
            throw new BuildException("A rule has a mistake:\n  " + string.Join("\n  ", Errors));
        }

        // Older ones are of no use any more
        Directory.CreateDirectory(Path.GetDirectoryName(Output)!);
        foreach (string Old in Directory.GetFiles(Path.GetDirectoryName(Output)!, "Rules-*.dll"))
        {
            try { if (File.GetLastWriteTimeUtc(Old) < DateTime.UtcNow.AddDays(-7)) File.Delete(Old); } catch (Exception) { }
        }
        File.WriteAllBytes(Output + ".new", Bytes.ToArray());
        File.Move(Output + ".new", Output, true);
    }
}
