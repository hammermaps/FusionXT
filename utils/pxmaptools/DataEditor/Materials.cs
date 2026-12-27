using System.Text.Json.Nodes;
using System.Text.RegularExpressions;

namespace PxData;

/// <summary>A material which textures can have: its letter and the name of its sounds and decals.</summary>
public sealed record MaterialName(string Letter, string Name)
{
	public bool Is(string key) => key.Equals(Name, StringComparison.OrdinalIgnoreCase) || key.Length == 1 && key.Equals(Letter, StringComparison.OrdinalIgnoreCase);
	public override string ToString() => Letter.Length > 0 ? $"{Letter}  {Name}" : Name;
}

public static class Materials
{
	// the letters of Half-Life, in case there is no materials.def
	static readonly (string, string)[] Known =
	[
		("C", "concrete"), ("M", "metal"), ("D", "dirt"), ("V", "vent"), ("G", "grate"), ("T", "tile"), ("S", "slosh"),
		("W", "wood"), ("P", "computer"), ("Y", "glass"), ("F", "flesh"),
	];

	public static List<MaterialName> Read(string gameDir)
	{
		var found = new List<MaterialName>();
		void Add(string letter, string name)
		{
			if (!found.Any(m => m.Name.Equals(name, StringComparison.OrdinalIgnoreCase) || name.Length == 1 && m.Is(name)))
				found.Add(new MaterialName(letter.ToUpperInvariant(), name));
		}
		string definitions = Path.Combine(gameDir, "scripts/materials.def");
		if (File.Exists(definitions))
		{
			string text = Regex.Replace(File.ReadAllText(definitions), "//.*", "");
			foreach (Match m in Regex.Matches(text, @"""?([A-Za-z_]\w*)""?\s*\{([^}]*)\}"))
			{
				var type = Regex.Match(m.Groups[2].Value, @"""type""\s+""(\w)""");
				Add(type.Success ? type.Groups[1].Value : "", m.Groups[1].Value);
			}
		}
		foreach (var (letter, name) in Known)
			if (!found.Any(m => m.Is(letter)))
				Add(letter, name);
		string features = Path.Combine(gameDir, "features/materials.json");
		if (File.Exists(features))
		{
			try
			{
				foreach (var (key, _) in JsonFile.Parse(File.ReadAllText(features))["materials"] as JsonObject ?? [])
					Add(key.Length == 1 ? key : "", key);
			}
			catch (InvalidDataException)
			{
				// its own check reports it
			}
		}
		return found;
	}

	/// <summary>The form in which the game compares names: without the signs of animated or special textures.</summary>
	public static string TextureKey(string name, int length = int.MaxValue)
	{
		if (name.Length > 2 && name[0] is '-' or '+')
			name = name[2..];
		if (name.Length > 0 && name[0] is '{' or '!' or '~' or ' ')
			name = name[1..];
		return name[..Math.Min(length, name.Length)].ToUpperInvariant();
	}
}
