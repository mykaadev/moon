using System.Text.RegularExpressions;

namespace MoonBuild;

// The files of a project's Content folder: which go to the players, and where an asset is
class GameContent
{
    /** One asset: its files, and the ids of others that its text names */
    class Asset
    {
        public required string Id, File;
        public bool bScene;
        public readonly List<string> Files = [];
        public readonly HashSet<string> Uses = [];
    }

    // Files without text to look for ids in
    static readonly string[] Plain = [".png", ".jpg", ".jpeg", ".tga", ".bmp", ".hdr", ".exr", ".glb", ".bin", ".wav", ".ogg", ".mp3", ".flac", ".ttf", ".otf"];
    static readonly Regex IdPattern = new("[0-9a-fA-F]{8}(?:-[0-9a-fA-F]{4}){3}-[0-9a-fA-F]{12}", RegexOptions.Compiled);

    readonly Dictionary<string, Asset> Assets = [];
    readonly string Folder;

    /** Finds the assets of the project in Project, and what each uses */
    public GameContent(string Project)
    {
        Folder = $"{Project}/Content";
        List<string> All = Files.Find(Folder);
        Dictionary<string, Asset> ByFile = [], ByFolder = [];
        foreach (string Meta in All.Where(Each => Each.EndsWith(".meta")))
        {
            string Text = File.ReadAllText(Meta), Name = Meta[..^".meta".Length];
            Match Id = Regex.Match(Text, "^Id\\s*=\\s*\"([^\"]+)\"", RegexOptions.Multiline);
            if (!Id.Success)
            {
                continue;
            }
            Asset Found = new() { Id = Id.Groups[1].Value.ToLowerInvariant(), File = Name, bScene = Name.EndsWith(".scene") };
            Assets[Found.Id] = Found;
            ByFile[Meta] = ByFile[Name] = Found;
            if (Found.bScene || Name.EndsWith(".prefab"))
            {
                ByFolder[Path.GetDirectoryName(Name)!.Replace('\\', '/')] = Found;
            }
        }
        foreach (string Name in All)
        {
            // The objects of a scene or a prefab are in a folder beside it
            int Objects = Name.IndexOf("/Objects/", StringComparison.Ordinal);
            if (!ByFile.TryGetValue(Name, out Asset? Owner) && (Objects < 0 || !ByFolder.TryGetValue(Name[..Objects], out Owner)))
            {
                continue;
            }
            Owner.Files.Add(Name);
            if (!Plain.Contains(Path.GetExtension(Name).ToLowerInvariant()))
            {
                Owner.Uses.UnionWith(IdPattern.Matches(File.ReadAllText(Name)).Select(Each => Each.Value.ToLowerInvariant()));
            }
        }
    }

    /** The file of the asset Id, or null */
    public string? FindFile(string Id) => Assets.TryGetValue(Id, out Asset? Found) ? Found.File : null;

    /** The files that stay out: scenes that Facts does not have, and what only they use */
    public HashSet<string> FindLeftOut(GameFacts Facts, string SourceText, out int Scenes)
    {
        HashSet<Asset> Out = Facts.Scenes.Count == 0 ? [] : [.. Assets.Values.Where(Each => Each.bScene && !Facts.Scenes.Contains(Each.Id))];
        Scenes = Out.Count;
        if (Out.Count == 0)
        {
            return [];
        }
        Dictionary<string, List<Asset>> Users = [];
        foreach (Asset Each in Assets.Values)
        {
            foreach (string Used in Each.Uses.Where(Id => Id != Each.Id && Assets.ContainsKey(Id)))
            {
                (Users.TryGetValue(Used, out List<Asset>? List) ? List : Users[Used] = []).Add(Each);
            }
        }
        foreach (Asset Scene in Out)
        {
            foreach (Asset User in Users.GetValueOrDefault(Scene.Id, []).Where(Each => !Each.bScene || !Out.Contains(Each)))
            {
                Console.WriteLine($"warning: {GetName(User)} uses the scene {GetName(Scene)}, which is not in the game.");
            }
        }

        // What only they use follows; an asset that the project file or the C++ names stays in the game
        string Named = Facts.Text.ToLowerInvariant();
        for (bool bMore = true; bMore;)
        {
            List<Asset> Next = [.. Assets.Values.Where(Each => !Out.Contains(Each) && Users.TryGetValue(Each.Id, out List<Asset>? List) && List.All(Out.Contains)
                && !Named.Contains(Each.Id) && !IsInSource(Each, SourceText))];
            Out.UnionWith(Next);
            bMore = Next.Count > 0;
        }
        return [.. Out.SelectMany(Each => Each.Files)];
    }

    bool IsInSource(Asset Each, string SourceText) =>
        SourceText.Contains(Each.Id, StringComparison.OrdinalIgnoreCase) || SourceText.Contains(Path.GetFileNameWithoutExtension(Each.File), StringComparison.OrdinalIgnoreCase);

    string GetName(Asset Each) => Each.File[(Folder.Length + 1)..];
}
