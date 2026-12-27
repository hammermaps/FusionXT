// Copyright (C) 2026 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later

using System.Text.Json;
using System.Text.Json.Serialization;

namespace PxBrush;

/// <summary>What the language model reads from the picture. All rectangles and points are pixels of the picture,
/// depths are map units from the front of the object to the back.</summary>
public sealed class Recipe
{
	public string Name { get; set; } = "";
	public string Image { get; set; } = "";
	[JsonPropertyName("front_view")] public float[] FrontView { get; set; } = [];
	public float Height { get; set; }
	public Dictionary<string, float[]> Materials { get; set; } = [];
	public List<Part> Parts { get; set; } = [];
	public EntitySpec? Entity { get; set; }

	public static readonly JsonSerializerOptions Json = new()
	{
		PropertyNamingPolicy = JsonNamingPolicy.SnakeCaseLower, AllowTrailingCommas = true, ReadCommentHandling = JsonCommentHandling.Skip,
		WriteIndented = true, DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull, UnmappedMemberHandling = JsonUnmappedMemberHandling.Disallow,
	};

	/// <summary>Reads a recipe; text around the JSON, as a model may write it, is left out.</summary>
	public static Recipe Parse(string text)
	{
		int start = text.IndexOf('{'), end = text.LastIndexOf('}');
		if (start < 0 || end < start)
			throw new InvalidDataException("there is no JSON object in the answer");
		try
		{
			return JsonSerializer.Deserialize<Recipe>(text[start..(end + 1)], Json) ?? throw new InvalidDataException("the recipe is empty");
		}
		catch (JsonException e)
		{
			throw new InvalidDataException($"the recipe is not valid: {e.Message}");
		}
	}

	public void Check(int imageWidth, int imageHeight)
	{
		var errors = new List<string>();
		void Rect(float[]? r, string what)
		{
			if (r is not { Length: 4 } || r[2] - r[0] < 1 || r[3] - r[1] < 1 || r[0] < 0 || r[1] < 0 || r[2] > imageWidth || r[3] > imageHeight)
				errors.Add($"{what}: needs [left, top, right, bottom] inside the picture of {imageWidth} x {imageHeight} pixels");
		}
		Name = new string([.. Name.ToLowerInvariant().Where(c => char.IsAsciiLetterOrDigit(c) || c == '_')]);
		if (Name.Length == 0)
			errors.Add("name is missing");
		Rect(FrontView, "front_view");
		if (!(Height >= 1 && Height <= 4096))
			errors.Add("height: the height of the object in map units, 1 to 4096");
		foreach (var (name, rect) in Materials)
			Rect(rect, $"material \"{name}\"");
		if (Parts.Count is 0 or > 200)
			errors.Add("parts: 1 to 200 parts are needed");
		foreach (var part in Parts)
		{
			string what = $"part \"{part.Name}\"";
			if ((part.Rect == null) == (part.Polygon == null))
				errors.Add($"{what}: needs either rect or polygon");
			else if (part.Rect != null)
				Rect(part.Rect, what);
			else if (part.Polygon!.Length is < 3 or > 32 || part.Polygon.Any(p => p.Length != 2))
				errors.Add($"{what}: a polygon has 3 to 32 points [x, y]");
			else if (!IsConvex(part.Polygon))
				errors.Add($"{what}: the polygon is not convex, split it into several parts");
			if (part.Depth is not { Length: 2 } || !(part.Depth[1] - part.Depth[0] >= 1) || part.Depth.Any(d => MathF.Abs(d) > 2048))
				errors.Add($"{what}: depth needs [front, back] in units, at least 1 apart");
			if (part.Side != null && !Materials.ContainsKey(part.Side))
				errors.Add($"{what}: there is no material \"{part.Side}\"");
			if (part.Round is not (null or "vertical" or "horizontal" or "front"))
				errors.Add($"{what}: round is \"vertical\", \"horizontal\" or \"front\"");
			if (part.Round != null && part.Rect == null)
				errors.Add($"{what}: a round part needs a rect");
		}
		if (Entity != null)
		{
			string[] classes = ["func_door_rotating", "func_door", "func_button", "func_breakable", "func_pushable", "func_wall", "func_illusionary", "func_detail"];
			if (!classes.Contains(Entity.Class))
				errors.Add($"entity class is one of {string.Join(", ", classes)}");
			if (Entity.Hinge is not (null or "left" or "right") || Entity.Opens is not (null or "front" or "back"))
				errors.Add("entity: hinge is left or right, opens is front or back");
			if (Entity.Slide is not (null or "up" or "down" or "left" or "right"))
				errors.Add("entity: slide is up, down, left or right");
			if (!Parts.Any(p => p.Moving))
				errors.Add("entity: no part has \"moving\": true");
		}
		if (errors.Count > 0)
			throw new InvalidDataException(string.Join("\n", errors));
	}

	static bool IsConvex(float[][] p)
	{
		int turn = 0;
		for (int i = 0; i < p.Length; i++)
		{
			float[] a = p[i], b = p[(i + 1) % p.Length], c = p[(i + 2) % p.Length];
			float cross = (b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0]);
			if (MathF.Abs(cross) < 0.01f)
				continue;
			if (turn != 0 && MathF.Sign(cross) != turn)
				return false;
			turn = MathF.Sign(cross);
		}
		return turn != 0;
	}
}

public sealed class Part
{
	public string Name { get; set; } = "";
	public float[]? Rect { get; set; }
	public float[][]? Polygon { get; set; }
	public float[] Depth { get; set; } = [];
	/// <summary>Material of the faces which are not seen from the front.</summary>
	public string? Side { get; set; }
	/// <summary>A cylinder along this direction of the picture instead of a box.</summary>
	public string? Round { get; set; }
	public bool Moving { get; set; }
}

public sealed class EntitySpec
{
	public string Class { get; set; } = "";
	public string? Hinge { get; set; }
	public string? Opens { get; set; }
	public string? Slide { get; set; }
	public Dictionary<string, string>? Keys { get; set; }
}
