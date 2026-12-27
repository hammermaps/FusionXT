using System.Text.Json.Nodes;

namespace PxData;

/// <summary>A kind of data file: what it does and what it may hold.</summary>
public sealed record Kind(string Pattern, string Purpose, Func<Schema> Rules, string Empty = "{}");

/// <summary>A file of a game folder.</summary>
public sealed record DataFile(string Name, Kind Kind, bool Exists);

public static class Catalog
{
	public const string TextureList = "sound/materials.json";

	static Func<Schema> Source(string file, string variable, int occurrence = 0) => () => Schema.FromSource(file, variable, occurrence);

	// the engine reads titles.json without a schema of its own
	const string TitlesSchema = """
		{ "type": "object", "additionalProperties": false, "properties": { "messages": { "type": "object", "additionalProperties": {
			"type": "object", "additionalProperties": false, "required": [ "text" ], "properties": {
				"text": { "type": "string" },
				"position": { "type": "array", "items": { "type": "number" }, "minItems": 2, "maxItems": 2 },
				"color": { "type": "array", "items": { "type": "integer", "minimum": 0, "maximum": 255 }, "minItems": 3, "maxItems": 3 },
				"color2": { "type": "array", "items": { "type": "integer", "minimum": 0, "maximum": 255 }, "minItems": 3, "maxItems": 3 },
				"effect": { "type": "integer" }, "fadein": { "type": "number" }, "fadeout": { "type": "number" },
				"holdtime": { "type": "number" }, "fxtime": { "type": "number" } } } } } }
		""";

	public static readonly Kind[] Kinds =
	[
		new(TextureList, "which material a texture is: sound of steps and hits, decals", Source("material_set.cpp", "schema"), "{ \"textures\": {} }"),
		new("features/materials.json", "materials: step and hit sounds, sparks, dust", Source("material_set.cpp", "SCHEMA")),
		new("sound/sentences.json", "spoken sentences", Source("sentence_set.h", "schema"), "{ \"sentences\": {} }"),
		new("sound/soundscripts.json", "sounds by name, with volume and pitch", Source("sound_scripts.cpp", "SCHEMA")),
		new("templates/entities.json", "templates of monsters and items (key ent_template)", Source("entity_templates.cpp", "SCHEMA")),
		new("templates/visuals.json", "looks: models, sprites, beams and lights by name", Source("visual_set.cpp", "SCHEMA")),
		new("templates/warpball.json", "teleport effects", Source("warpball_set.cpp", "SCHEMA")),
		new("templates/inventory.json", "items the player carries", Source("inventory_set.cpp", "SCHEMA")),
		new("templates/objecthint.json", "marks on usable things", Source("object_hint_set.cpp", "SCHEMA")),
		new("templates/player.json", "what a player starts with", Source("player_templates.cpp", "SCHEMA")),
		new("templates/weapons.json", "templates of weapons, see weapon_templates.md", () => Schema.Any),
		new("sound/captions.json", "subtitles and the colors of the speakers", Source("caption_file.cpp", "CAPTION_SCHEMA")),
		new("sound/captions_*.json", "subtitles of one language", Source("caption_file.cpp", "CAPTION_SCHEMA")),
		new("titles.json", "texts on the screen (env_message, game messages)", () => Schema.Parse(TitlesSchema)),
		new("media/cdaudio.json", "music tracks by number", () => Schema.Parse("""{ "type": "object", "properties": { "tracks": { "type": "array", "items": { "type": "string" }, "maxItems": 32 } }, "additionalProperties": false }""")),
		new("sprites/hud.json", "pictures of the HUD: name, picture and rectangle per resolution", Source("hud_sprite_set.cpp", "HUD_SPRITE_SCHEMA")),
		new("sprites/weapon_*.json", "HUD pictures of a weapon: icons, crosshair, ammunition", Source("hud_sprite_set.cpp", "HUD_SPRITE_SCHEMA")),
		new("sprites/hud_inventory.json", "inventory on the screen", Source("hud_config.cpp", "INVENTORY_SCHEMA")),
		new("journal.json", "objectives and notes of the journal", Source("hud_config.cpp", "JOURNAL_SCHEMA")),
		new("messages.json", "texts of the message window", Source("hud_config.cpp", "MESSAGES_SCHEMA")),
		new("messages.*.json", "texts of the message window in one language", Source("hud_config.cpp", "MESSAGES_SCHEMA")),
		new("displaynames.json", "names of monsters on the screen", Source("monster_info.cpp", "DISPLAYNAMES_SCHEMA")),
		new("features/followers.json", "monsters which follow the player", () => Schema.Any),
		new("scripts/foliage.json", "vegetation profiles and textures (preview: pxfoliage)", Source("foliage_profiles.h", "schema")),
		new("scripts/foliage/*.json", "vegetation preset", Source("foliage_profiles.h", "schema")),
		new("maps/*_foliage.json", "vegetation of one map", Source("foliage_profiles.h", "schema")),
		new("scripts/liquid_colors.json", "colors of water, slime and lava", Source("world_scene.cpp", "schema"), "{ \"liquids\": [] }"),
		new("scripts/effect_lights.json", "light of sprites, models and beams", Source("effect_light_set.cpp", "SCHEMA")),
		new("gfx/grass/grassinfo.json", "grass which grows on textures", Source("gl_grass.cpp", "schema")),
		new("gfx/decals/decalinfo.json", "decals: groups and textures", Source("gl_decals.cpp", "schema")),
		new("gfx/particles/effects.json", "particle effects", Source("gl_rpart.cpp", "schema")),
		new("templates/weapons/*.json", "one weapon template", () => Schema.Any),
	];

	static bool Matches(string pattern, string name)
	{
		int star = pattern.IndexOf('*');
		if (star < 0)
			return pattern.Equals(name, StringComparison.OrdinalIgnoreCase);
		string head = pattern[..star], tail = pattern[(star + 1)..];
		return name.Length >= head.Length + tail.Length && name.StartsWith(head) && name.EndsWith(tail) && !name[head.Length..^tail.Length].Contains('/');
	}

	public static Kind? KindOf(string name) =>
		Kinds.FirstOrDefault(k => Matches(k.Pattern, name))
		// examples of a file have its rules
		?? Kinds.FirstOrDefault(k => Matches(k.Pattern, name.Replace("_example.json", ".json")));

	/// <summary>The data files of a game folder, then those it does not have yet.</summary>
	public static List<DataFile> Scan(string gameDir)
	{
		var files = Directory.GetFiles(gameDir, "*.json", SearchOption.AllDirectories)
			.Select(f => Path.GetRelativePath(gameDir, f).Replace('\\', '/'))
			.Where(f => !f.StartsWith("cache/") && !f.EndsWith(".landscape.json"))
			.Order(StringComparer.Ordinal)
			.Select(f => (name: f, kind: KindOf(f)))
			.Where(f => f.kind != null)
			.Select(f => new DataFile(f.name, f.kind!, true))
			.ToList();
		files.AddRange(Kinds.Where(k => !k.Pattern.Contains('*') && files.All(f => !f.Name.Equals(k.Pattern, StringComparison.OrdinalIgnoreCase)))
			.Select(k => new DataFile(k.Pattern, k, false)));
		return files;
	}

	/// <summary>Errors of a file, empty if the game takes it.</summary>
	public static List<string> Check(string gameDir, DataFile file)
	{
		var errors = new List<string>();
		try
		{
			var node = JsonFile.Parse(File.ReadAllText(Path.Combine(gameDir, file.Name)));
			file.Kind.Rules().Validate(node, "", errors);
			if (file.Kind.Pattern == TextureList && node["textures"] is JsonObject groups)
			{
				var names = Materials.Read(gameDir);
				errors.AddRange(groups.Where(g => !names.Any(m => m.Is(g.Key))).Select(g => $"textures.{g.Key}: there is no material \"{g.Key}\""));
			}
		}
		catch (Exception e) when (e is IOException or InvalidDataException or UnauthorizedAccessException)
		{
			errors.Add(e.Message);
		}
		return errors;
	}
}
