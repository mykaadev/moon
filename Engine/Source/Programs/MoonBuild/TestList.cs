using System.Text.RegularExpressions;

namespace MoonBuild;

// Finds the tests of a tree and runs them
static partial class TestList
{
    // The check that is no program: the engine makes no value with braces
    const string Initializers = "Engine.Initializers";

    /** Writes the name of each test of Tree, as the Tests panel of the editor reads it */
    public static void Print(SourceTree Tree)
    {
        foreach (string Name in GetNames(Tree, Find(Tree)))
        {
            Console.WriteLine($"Test: {Name}");
        }
    }

    static List<string> GetNames(SourceTree Tree, List<Test> Tests) => [.. Tree.ProjectName == null ? [Initializers] : Array.Empty<string>(), .. Tests.Select(Each => Each.Name)];

    /** The names that Filter asks for: names after commas, or parts of names */
    static HashSet<string> Choose(List<string> Names, string Filter)
    {
        HashSet<string> Chosen = [];
        foreach (string Part in Filter.Split(',', StringSplitOptions.TrimEntries))
        {
            Chosen.UnionWith(Names.Contains(Part) ? [Part] : Names.Where(Each => Each.Contains(Part, StringComparison.OrdinalIgnoreCase)));
        }
        return Chosen;
    }

    /** Runs the tests of Tree that Filter asks for, all for an empty one. True when all are good */
    public static bool Run(SourceTree Tree, string Filter)
    {
        List<Test> All = Find(Tree);
        HashSet<string> Chosen = Choose(GetNames(Tree, All), Filter);
        List<Test> Tests = [.. All.Where(Each => Chosen.Contains(Each.Name))];
        List<string> Failed = [];
        int Done = 0;
        bool bBraces = Chosen.Contains(Initializers);
        int Count = Tests.Count + (bBraces ? 1 : 0);
        void Show(string Name, string? Wrong, TimeSpan Took)
        {
            lock (Failed)
            {
                Console.WriteLine($"[{++Done}/{Count}] {(Wrong == null ? "good  " : "FAILED")} {Name} ({Took.TotalSeconds:0.0} s)");
                if (Wrong != null)
                {
                    Failed.Add(Name);
                    Console.WriteLine(Wrong);
                }
            }
        }
        void RunOne(Test Each)
        {
            long Start = System.Diagnostics.Stopwatch.GetTimestamp();
            string? Wrong = Each.Run();
            Show(Each.Name, Wrong, System.Diagnostics.Stopwatch.GetElapsedTime(Start));
        }

        if (bBraces)
        {
            long Start = System.Diagnostics.Stopwatch.GetTimestamp();
            List<string> Wrong = SourceCheck.Run(Tree.Folder);
            Show(Initializers, Wrong.Count == 0 ? null : "Make these values with a constructor, or a variable that is written to:\n"
                + string.Join("\n", Wrong), System.Diagnostics.Stopwatch.GetElapsedTime(Start));
        }
        Parallel.ForEach(Tests.Where(Each => Each.IsQuick), RunOne);
        foreach (Test Each in Tests.Where(Each => !Each.IsQuick))
        {
            RunOne(Each);
        }
        Console.WriteLine(Failed.Count == 0 ? $"All {Count} tests are good." : $"{Failed.Count} of {Count} tests failed: {string.Join(", ", Failed)}");
        return Failed.Count == 0;
    }

    static List<Test> Find(SourceTree Tree)
    {
        List<Test> Tests = [.. Tree.Units.Where(Each => Each.Kind == UnitKind.Tests).Select(Each => new Test(Each.Name, NinjaFile.GetProgram(Each), []))];
        if (Tree.ProjectName == null)
        {
            AddEngineTests(Tree, Tests);
        }
        else
        {
            AddProjectTests(Tree, Tests);
        }
        return Tests;
    }

    static void AddEngineTests(SourceTree Tree, List<Test> Tests)
    {
        foreach (Unit Each in Tree.Units.Where(Each => Each.Kind == UnitKind.Program && Directory.Exists($"{Each.Directory}/Private")))
        {
            Tests.Add(new Test($"{Each.Name}.Smoke", NinjaFile.GetProgram(Each), ["-ExitAfterFrames=10", "-NoSettings"], "dummy"));
        }

        // The Launcher makes a project of each template, and the game plays it for a second
        string Programs = NinjaFile.GetProgramFolder(Tree);
        string Made = $"{Tree.BuildFolder}/TemplateProjects";
        foreach (string File in Directory.GetFiles($"{Tree.Folder}/Templates", "Template.toml", SearchOption.AllDirectories).Order())
        {
            string Name = Path.GetFileName(Path.GetDirectoryName(File)!);
            string Title = TemplateName().Match(System.IO.File.ReadAllText(File)).Groups[1].Value;
            Tests.Add(new Test($"Templates.{Name}.Make", $"{Programs}/Launcher.exe", [$"-NewProject={Name}", $"-Location={Made}/{Name}", $"-Template={Title}"],
                "dummy", $"{Made}/{Name}"));
            Tests.Add(new Test($"Templates.{Name}.Play", $"{Programs}/{Programs_Game}.exe", [$"-Project={Made}/{Name}/{Name}/{Name}.project", "-ExitAfterFrames=60"],
                "dummy", null, Text => Complaint().IsMatch(Text) ? "A new project must start without a warning." : null));
        }
    }

    static void AddProjectTests(SourceTree Tree, List<Test> Tests)
    {
        string Name = Tree.ProjectName!;
        string Programs = NinjaFile.GetProgramFolder(Tree);
        string Output = $"{Tree.BuildFolder}/Tests";
        string Game = $"{Programs}/{Name}.exe", Editor = $"{Programs}/{Name}Editor.exe";
        Tests.Add(new Test($"{Name}Game.Smoke", Game, ["-ExitAfterFrames=10"], "dummy"));
        List<string> Started = [.. Tree.GetModules(false).Where(Generated.HasStartupCode).Select(Each => Each.Name)];
        Tests.Add(new Test($"{Name}Game.Modules", Game, ["-ExitAfterFrames=1"], "dummy", null, Text =>
        {
            string Line = Text.Split('\n').FirstOrDefault(Each => Each.Contains("Registered the modules:")) ?? "";
            string? Missing = Started.FirstOrDefault(Each => !Regex.IsMatch(Line, $"[ ,]{Each}[,.]"));
            return Missing == null ? null : $"The game does not start its module {Missing}.";
        }));
        Tests.Add(new Test($"{Name}Game.Benchmark", Game, ["-Benchmark=1", "-assets.ReadCooked=false", $"-BenchmarkReport={Output}/Benchmark/Benchmark.toml"],
            "dummy", $"{Output}/Benchmark"));

        // Meshes with Selene on draw whole until they are cooked, so those are cooked before the first picture
        string Cli = $"{Programs}/{Name}CLI.exe";
        Lazy<string?> Cooked = new(() => File.Exists(Cli) ? new Test($"{Name}CLI.Cook", Cli, ["asset.cook --selene"]).Run() : null);

        // Each Tests/Golden/<Test>.toml draws a scene and compares it with <Test>.png beside it
        foreach (string Golden in Files.Find($"{Tree.Folder}/Tests/Golden", ".toml"))
        {
            // A Shipping game has no console and takes no test options
            if (Tree.Configuration == Configuration.Shipping && NeedsDeveloper().IsMatch(File.ReadAllText(Golden)))
            {
                continue;
            }
            Tests.Add(new Test($"{Name}Game.Golden.{Path.GetFileNameWithoutExtension(Golden)}", Game, [$"-Golden={Golden}", $"-GoldenOutput={Output}/Golden"],
                "offscreen", null, null, Cooked));
        }
        if (Tree.Configuration == Configuration.Shipping)
        {
            return;
        }
        Tests.Add(new Test($"{Name}Editor.Smoke", Editor, ["-ExitAfterFrames=10"], "dummy"));

        // Each Tests/Editor/<Test>.commands drives the hidden editor, whose report must match
        foreach (string File in Files.Find($"{Tree.Folder}/Tests/Editor", ".commands"))
        {
            string Script = Path.GetFileNameWithoutExtension(File);
            string Report = $"{Output}/Editor/{Script}/Report.json";
            string Baseline = $"{Tree.Folder}/Tests/Editor/Baselines/{Script}.json";
            Tests.Add(new Test($"{Name}Editor.Script.{Script}", Editor, [$"-RunFile={File}", $"-RunReport={Report}"], "offscreen", $"{Output}/Editor/{Script}",
                _ => Test.CompareReport(Report, Baseline), Cooked));
        }
        Tests.Add(new Test($"{Name}CLI.Smoke", Cli, ["help", "entity.list"]));
    }

    const string Programs_Game = "MoonGame";

    [GeneratedRegex("^Name = \"(.*)\"", RegexOptions.Multiline)]
    private static partial Regex TemplateName();

    [GeneratedRegex("(Warning|Error): ")]
    private static partial Regex Complaint();

    [GeneratedRegex(@"^(Exec\s*=|Arguments\s*=|NeedsConsole\s*=\s*true)", RegexOptions.Multiline)]
    private static partial Regex NeedsDeveloper();
}
