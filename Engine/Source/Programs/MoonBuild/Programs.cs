namespace MoonBuild;

// The programs that the build makes of a tree: a game, its editor and its command-line tool
static class Programs
{
    /** The programs that open every project without C++, so nobody has to build to make a game */
    public const string ReadyGame = "MoonGame";
    public const string ReadyEditor = "MoonEditor";
    public const string ReadyCommandLine = "MoonCLI";

    /** Adds the programs of Tree to its units, and the code that tells each program what it is made of */
    public static void Add(SourceTree Tree)
    {
        ReflectionTables.Add(Tree, GetFolder(Tree));
        foreach (Unit Each in Tree.Units.ToList())
        {
            Generated.AddFoundTypes(Each, GetFolder(Tree));
        }
        if (Tree.ProjectName != null)
        {
            List<Unit> Game = [.. Tree.GetModules(false)], All = [.. Tree.GetModules(true)];
            AddThree(Tree, $"{Tree.ProjectName}Game", $"{Tree.ProjectName}Editor", $"{Tree.ProjectName}CLI", Tree.ProjectName, Game, All);
        }
        else
        {
            // The ready-made ones have every part of the engine that adds something to a game
            List<Unit> Template = [.. Tree.Units.Where(Each => Each.Name == Templates.ModuleName)];
            List<Unit> Parts = [.. Tree.GetModules(false).Where(Each => Each.Kind == UnitKind.Module && (Generated.HasStartupCode(Each) || Generated.HasContent(Each) || Each.bFoundTypes))];
            AddThree(Tree, ReadyGame, ReadyEditor, ReadyCommandLine, "", Parts, Parts);
            if (Template.Count > 0)
            {
                // A project keeps everything it uses when it gets its first code
                string Lost = string.Join(", ", Parts.Except(Template[0].GetLinked()).Select(Each => $"\"{Each.Name}\""));
                if (Lost != "")
                {
                    throw new BuildException($"The ready-made game has {Lost}, which Templates/Code does not name in its Dependencies.");
                }
                AddGame(Tree, $"{Templates.ModuleName}Game", "", Template);
            }
        }
        string Folder = GetFolder(Tree);
        foreach (Unit Each in Tree.Units.Where(Each => Each.Kind == UnitKind.Tests || (Each.Kind == UnitKind.Program && Directory.Exists($"{Each.Directory}/Private"))))
        {
            Generated.AddModuleList(Each, Each.GetLinked(), Folder, Tree.Configuration);
        }
        if (Tree.ProjectName == null)
        {
            Tree.Known["Projects"].Sources.Add(Generated.WriteReservedNames(Tree.Units.Select(Each => Each.Name), Folder));
        }
    }

    /** Puts the licenses of others, and for players the engine content, beside the programs */
    public static void Ship(SourceTree Tree)
    {
        string Folder = NinjaFile.GetProgramFolder(Tree);
        if (!Directory.Exists(Folder))
        {
            return;
        }
        Generated.WriteNotices(Tree.Engine.Folder, Folder);
        if (Tree.Configuration == Configuration.Shipping)
        {
            foreach (Unit Each in Tree.Units.Where(Each => Each.Kind == UnitKind.Program).SelectMany(Each => Each.GetLinked()).Distinct().Where(Generated.HasContent))
            {
                Files.Mirror($"{Each.Directory}/Content", $"{Folder}/{Generated.ShippedContent}/{Each.Name}");
            }
        }
    }

    /** Puts the ready-made game in the folder of a project without C++ and gives its path */
    public static string ShipReady(SourceTree Engine, string Project, string Name)
    {
        string From = NinjaFile.GetProgramFolder(Engine), To = $"{Project}/Binaries/{Engine.Configuration}";
        Files.Mirror($"{From}/{Generated.ShippedContent}", $"{To}/{Generated.ShippedContent}");
        Generated.WriteNotices(Engine.Folder, To);
        File.Copy($"{From}/{ReadyGame}.exe", $"{To}/{Name}.exe", true);
        return $"{To}/{Name}.exe";
    }

    static string GetFolder(SourceTree Tree) => $"{Tree.BuildFolder}/Generated";

    static void AddThree(SourceTree Tree, string Game, string Editor, string CommandLine, string ProjectName, List<Unit> GameModules, List<Unit> AllModules)
    {
        Unit Made = AddGame(Tree, Game, ProjectName, GameModules);

        // A Shipping build is for players
        if (Tree.Configuration == Configuration.Shipping)
        {
            return;
        }
        List<Unit> Content = Made.GetLinked();
        string Create = GetCreateFunction(GameModules, out string Include);

        // The editor modules of the engine, such as the terrain's brushes, are in every editor
        IEnumerable<Unit> Tools = Tree.Engine.Units.Where(Each => Each.Kind == UnitKind.EditorModule && Each.Directory.Contains("/Source/Editor/"));
        AddOne(Tree, Editor, Editor, "Editor/EditorShell", Include, $"RunEditorShell(ArgumentCount, Arguments, \"{ProjectName}\", &{Create})",
            [Tree.Known["EditorShell"], Tree.Known["ReadyGame"], .. AllModules, .. Tools], Content);
        AddOne(Tree, CommandLine, CommandLine, "CLI/CliProgram", "", $"RunCliProgram(ArgumentCount, Arguments, \"{ProjectName}\")",
            [Tree.Known["CliProgram"], .. AllModules, .. Tools], Content);
    }

    static Unit AddGame(SourceTree Tree, string Name, string ProjectName, List<Unit> Modules)
    {
        string Create = GetCreateFunction(Modules, out string Include);
        return AddOne(Tree, Name, ProjectName == "" ? Name : ProjectName, "Game/GameProgram", Include, $"RunGameProgram(ArgumentCount, Arguments, \"{ProjectName}\", &{Create})",
            [Tree.Known["GameProgram"], Tree.Known["ReadyGame"], .. Modules], null);
    }

    static Unit AddOne(SourceTree Tree, string Name, string FileName, string Entry, string Include, string Call, List<Unit> Modules, List<Unit>? Content)
    {
        string Main = Generated.WriteMain($"{GetFolder(Tree)}/{Name}Main.cpp", $"{Entry}.h", Include, Call);
        Unit Program = Tree.AddProgram(Name, FileName, Main, Modules);
        Generated.AddModuleList(Program, Content ?? Program.GetLinked(), GetFolder(Tree), Tree.Configuration);
        return Program;
    }

    /** The function that makes the game: the module's IMPLEMENT_GAME one, or the engine's */
    static string GetCreateFunction(List<Unit> Modules, out string Include)
    {
        bool bOwn = Modules.Where(Each => Each.Kind == UnitKind.Game).SelectMany(Each => Each.Sources).Any(Each => File.ReadAllText(Each).Contains("\nIMPLEMENT_GAME("));
        Include = bOwn ? "" : "ReadyGame/ReadyGame.h";
        return bOwn ? "CreateGame" : "CreateReadyGame";
    }
}
