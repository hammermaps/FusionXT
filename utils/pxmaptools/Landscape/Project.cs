using System.Text.Json;
using System.Text.Json.Serialization;
using PxMapTools;

namespace PxLandscape;

/// <summary>Vegetation on one of the textures, see scripts/foliage.json.</summary>
public sealed class Growth
{
	public string Texture { get; set; } = "";
	public string Profile { get; set; } = "none";
	public float Factor { get; set; } = 0.3f;
}

/// <summary>Everything that makes a map: the landscape of pxterrain and what surrounds it.</summary>
public sealed class Project
{
	public string Name { get; set; } = "landscape";
	public string Sky { get; set; } = "day";
	/// <summary>Place of the player and view direction in degrees.</summary>
	public float[] Start { get; set; } = [0, 0, 90];
	/// <summary>Density of the haze, 0 is none.</summary>
	public float Fog { get; set; } = 4;
	public List<Growth> Vegetation { get; set; } = [];
	public TerrainSpec Terrain { get; set; } = new();

	static readonly JsonSerializerOptions Options = new()
	{
		PropertyNamingPolicy = JsonNamingPolicy.CamelCase,
		ReadCommentHandling = JsonCommentHandling.Skip,
		AllowTrailingCommas = true,
		WriteIndented = true,
		IndentCharacter = '\t',
		IndentSize = 1,
		DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull,
	};

	/// <summary>Reads a project, or a description of pxterrain alone.</summary>
	public static Project Load(string path)
	{
		string text = File.ReadAllText(path);
		using var document = JsonDocument.Parse(text, new JsonDocumentOptions { CommentHandling = JsonCommentHandling.Skip, AllowTrailingCommas = true });
		if (document.RootElement.TryGetProperty("terrain", out _))
			return JsonSerializer.Deserialize<Project>(text, Options) ?? throw new InvalidDataException($"{path} is empty");
		var spec = TerrainSpec.Read<TerrainSpec>(path);
		return new Project { Name = Path.GetFileNameWithoutExtension(path), Terrain = spec };
	}

	public void Save(string path) => File.WriteAllText(path, JsonSerializer.Serialize(this, Options) + "\n");

	public Project Clone() => JsonSerializer.Deserialize<Project>(JsonSerializer.Serialize(this, Options), Options)!;
}
