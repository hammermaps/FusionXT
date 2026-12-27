using System.Text.Json;
using System.Text.Json.Nodes;

namespace PxFoliage;

/// <summary>One of the files with profiles. The comment in front of the data is kept when saving.</summary>
public sealed class ProfileFile
{
	public required string Path;
	public required string Name;	// relative to the game folder
	public string Header = "";
	public JsonObject Root = new();
	public bool Changed;

	public JsonObject Profiles => Child("profiles");
	public JsonObject Textures => Child("textures");
	public bool IsBase => Name == "scripts/foliage.json";
	public bool IsPreset => Name.StartsWith("scripts/foliage/");

	public string Use
	{
		get => Root["use"]?.GetValue<string>() ?? "";
		set
		{
			if (value.Length > 0)
				Root["use"] = value;
			else Root.Remove("use");
			Changed = true;
		}
	}

	JsonObject Child(string key)
	{
		if (Root[key] is not JsonObject child)
			Root[key] = child = new JsonObject();
		return child;
	}

	public static ProfileFile Load(string gameDir, string name)
	{
		var file = new ProfileFile { Path = System.IO.Path.Combine(gameDir, name), Name = name };
		if (!File.Exists(file.Path))
			return file;
		string text = File.ReadAllText(file.Path);
		int start = 0;
		while (start < text.Length)	// leading comment lines
		{
			int end = text.IndexOf('\n', start);
			string line = text[start..(end < 0 ? text.Length : end)].Trim();
			if (line.Length > 0 && !line.StartsWith("//"))
				break;
			start = end < 0 ? text.Length : end + 1;
		}
		file.Header = text[..start];
		var options = new JsonDocumentOptions { CommentHandling = JsonCommentHandling.Skip, AllowTrailingCommas = true };
		file.Root = JsonNode.Parse(text, null, options)?.AsObject() ?? new JsonObject();
		return file;
	}

	public void Save()
	{
		// the game reads an empty object, but it is noise in the file
		foreach (string key in new[] { "profiles", "textures" })
		{
			if (Root[key] is JsonObject { Count: 0 })
				Root.Remove(key);
		}
		var options = new JsonSerializerOptions { WriteIndented = true, IndentCharacter = '\t', IndentSize = 1 };
		Directory.CreateDirectory(System.IO.Path.GetDirectoryName(Path)!);
		File.WriteAllText(Path, Header + Root.ToJsonString(options) + "\n");
		Changed = false;
	}
}

public record struct Plant(string Model, float Density, float MinScale, float MaxScale, int Seed, float Groups, bool Floating = false);

/// <summary>All files with profiles of a game folder.</summary>
public sealed class Library
{
	public readonly string GameDir;
	public readonly List<ProfileFile> Files = [];
	public readonly List<string> Models = [];	// "models/foliage/....mdl"
	readonly Dictionary<string, StudioModel?> loaded = [];

	public Library(string gameDir)
	{
		GameDir = gameDir;
		Files.Add(ProfileFile.Load(gameDir, "scripts/foliage.json"));
		foreach (var (folder, pattern) in new[] { ("scripts/foliage", "*.json"), ("maps", "*_foliage.json") })
		{
			string path = System.IO.Path.Combine(gameDir, folder);
			if (!Directory.Exists(path))
				continue;
			foreach (string file in Directory.GetFiles(path, pattern).Order())
				Files.Add(ProfileFile.Load(gameDir, folder + "/" + System.IO.Path.GetFileName(file)));
		}
		string models = System.IO.Path.Combine(gameDir, "models/foliage");
		if (Directory.Exists(models))
			Models.AddRange(Directory.GetFiles(models, "*.mdl").Order().Select(f => "models/foliage/" + System.IO.Path.GetFileName(f)));
	}

	public StudioModel? Model(string name)
	{
		lock (loaded)
		{
			if (!loaded.TryGetValue(name, out var model))
			{
				try { model = StudioModel.Load(System.IO.Path.Combine(GameDir, name)); }
				catch (Exception e) when (e is IOException or InvalidDataException or ArgumentException or IndexOutOfRangeException)
				{
					Console.Error.WriteLine($"{name}: {e.Message}");
					model = null;
				}
				loaded[name] = model;
			}
			return model;
		}
	}

	/// <summary>The profiles which are visible while a file is edited: the base file, then the file itself.</summary>
	public SortedDictionary<string, JsonArray> Visible(ProfileFile file)
	{
		var found = new SortedDictionary<string, JsonArray>(StringComparer.OrdinalIgnoreCase);
		foreach (var source in new[] { Files[0], file })
		{
			foreach (var (name, value) in source.Profiles)
			{
				if (value is JsonArray plants)
					found[name] = plants;
			}
		}
		return found;
	}

	/// <summary>All plants of a profile with its includes, as game_shared/foliage_profiles.h does.</summary>
	public List<Plant> Resolve(ProfileFile file, string profile, List<string>? problems = null)
	{
		var profiles = Visible(file);
		var plants = new List<Plant>();
		void Add(string name, float factor, int depth)
		{
			if (depth > 8 || !profiles.TryGetValue(name, out var entries))
			{
				problems?.Add($"profile \"{name}\" doesn't exist or includes itself");
				return;
			}
			int count = 0;
			foreach (var entry in entries.OfType<JsonObject>())
			{
				if (entry["include"] is { } include)
				{
					Add(include.GetValue<string>(), factor * Number(entry, "factor", 1), depth + 1);
					continue;
				}
				if (entry["model"] is not { } model)
					continue;
				float min = Number(entry, "minScale", 1);
				plants.Add(new Plant(model.GetValue<string>(), factor * Number(entry, "density", 1), min,
					Number(entry, "maxScale", min), (int)Number(entry, "seed", ++count), Number(entry, "groups", 0),
					entry["floating"] is JsonValue on && on.TryGetValue(out bool floats) && floats));
			}
		}
		Add(profile, 1, 0);
		return plants;
	}

	public static float Number(JsonObject entry, string key, float value)
		=> entry[key] is JsonValue number && float.TryParse(number.ToJsonString(), out float result) ? result : value;
}
