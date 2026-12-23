using System.Formats.Tar;
using System.IO.Compression;
using System.Security.Cryptography;

namespace MoonBuild;

// Gets third-party code from the web once for all projects, and checks its hash
static class Libraries
{
    static readonly string[] Settings =
    [
        "Address", "Hash", "Files", "Sources", "Without", "Code", "Include", "PrivateInclude", "Defines", "PrivateDefines", "Flags", "System", "Dependencies",
    ];

    static readonly HttpClient Web = new();

    /** Where the files of the library Name are */
    public static string GetFolder(string EngineFolder, string Name) => $"{EngineFolder}/Intermediate/Libraries/{Name}";

    /** The unit of the library Rule, with its files here. Its Dependencies are still names only */
    public static Unit Make(Library Rule, SourceTree Engine)
    {
        RuleLoader.CheckFields(Rule, Settings);
        string Name = Rule.GetType().Name;
        string Folder = GetFolder(Engine.Folder, Name);
        Fetch(Rule, Name, Folder, Engine.Folder);

        Unit Unit = new(Name, UnitKind.Library, Folder, Engine);
        string[] Patterns = RuleLoader.Get<string[]>(Rule, "Sources", []);
        string[] Without = RuleLoader.Get<string[]>(Rule, "Without", []);

        // Listed once for all patterns, as some libraries have thousands of files
        List<string> All = Patterns.Length > 0 ? Files.Find(Folder, ".c", ".cpp") : [];
        foreach (string Pattern in Patterns)
        {
            List<string> Found = [.. All
                .Where(Each => Files.Fits(Each[(Folder.Length + 1)..], Pattern) && !Without.Any(Not => Files.Fits(Each[(Folder.Length + 1)..], Not)))];
            if (Found.Count == 0)
            {
                throw new BuildException($"{Name}: no file fits '{Pattern}'");
            }
            Unit.Sources.AddRange(Found);
        }
        string[] Code = RuleLoader.Get<string[]>(Rule, "Code", []);
        if (Code.Length > 0)
        {
            string CodeFile = $"{Folder}/{Code[0]}";
            Files.WriteIfChanged(CodeFile, string.Join("\n", Code.Skip(1)) + "\n");
            Unit.Sources.Add(CodeFile);
        }
        Unit.Include.AddRange(RuleLoader.Get<string[]>(Rule, "Include", []).Select(Each => Files.Full(Folder, Each)));
        Unit.PrivateInclude.AddRange(RuleLoader.Get<string[]>(Rule, "PrivateInclude", []).Select(Each => Files.Full(Folder, Each)));
        Unit.Defines.AddRange(RuleLoader.Get<string[]>(Rule, "Defines", []));
        Unit.PrivateDefines.AddRange(RuleLoader.Get<string[]>(Rule, "PrivateDefines", []));
        Unit.Flags.AddRange(RuleLoader.Get<string[]>(Rule, "Flags", []).Select(Each => Each.Replace("{Folder}", Folder)));
        Unit.System.AddRange(RuleLoader.Get<string[]>(Rule, "System", []));
        return Unit;
    }

    /** Gets the file at Address with the SHA256 Hash to Target, unless it is there */
    public static void Download(string Address, string Hash, string Target)
    {
        if (File.Exists(Target) && GetHash(Target) == Hash)
        {
            return;
        }
        Console.WriteLine($"Downloading {Address}");
        Directory.CreateDirectory(Path.GetDirectoryName(Target)!);
        string Partial = Target + ".partial";
        try
        {
            using Stream From = Web.GetStreamAsync(Address).GetAwaiter().GetResult();
            using FileStream To = File.Create(Partial);
            From.CopyTo(To);
        }
        catch (Exception Error) when (Error is HttpRequestException or IOException or TaskCanceledException)
        {
            throw new BuildException($"Could not download {Address}: {Error.Message} Check the network, then build again.");
        }
        if (GetHash(Partial) != Hash)
        {
            File.Delete(Partial);
            throw new BuildException($"{Address} is not the file the engine knows: its SHA256 differs.");
        }
        File.Move(Partial, Target, true);
    }

    static void Fetch(Library Rule, string Name, string Folder, string EngineFolder)
    {
        string Address = RuleLoader.Get(Rule, "Address", "");
        string Hash = RuleLoader.Get(Rule, "Hash", "");
        string[] Wanted = RuleLoader.Get<string[]>(Rule, "Files", []);
        string Version = Address + "\n" + Hash + string.Join("\n", Wanted);
        string Mark = $"{Folder}/Version.txt";
        if (File.Exists(Mark) && File.ReadAllText(Mark) == Version)
        {
            return;
        }
        if (Wanted.Length > 0)
        {
            foreach (string Each in Wanted)
            {
                string[] Parts = Each.Split(' ', StringSplitOptions.RemoveEmptyEntries);
                Download($"{Address}/{Parts[0]}", Parts[1], $"{Folder}/{Parts[0]}");
            }
        }
        else
        {
            string Archive = $"{EngineFolder}/Intermediate/Downloads/{Name}-{Hash[..12]}.tar.gz";
            Download(Address, Hash, Archive);
            Unpack(Archive, Folder);
        }
        File.WriteAllText(Mark, Version);
    }

    /** Puts the files of Archive into Folder, without the one folder that most archives start with */
    static void Unpack(string Archive, string Folder)
    {
        Console.WriteLine($"Unpacking {Path.GetFileName(Archive)}");
        string New = Folder + ".new";
        foreach (string Each in new[] { Folder, New }.Where(Directory.Exists))
        {
            Directory.Delete(Each, true);
        }
        Directory.CreateDirectory(New);
        using (GZipStream Bytes = new(File.OpenRead(Archive), CompressionMode.Decompress))
        {
            TarFile.ExtractToDirectory(Bytes, New, true);
        }
        string[] Top = Directory.GetFileSystemEntries(New);
        if (Top.Length == 1 && Directory.Exists(Top[0]))
        {
            Directory.Move(Top[0], Folder);
            Directory.Delete(New);
        }
        else
        {
            Directory.Move(New, Folder);
        }
    }

    static string GetHash(string Name)
    {
        using FileStream Bytes = File.OpenRead(Name);
        return Convert.ToHexStringLower(SHA256.HashData(Bytes));
    }
}
