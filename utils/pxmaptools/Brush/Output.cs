// Copyright (C) 2026 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later

using System.Globalization;
using System.Numerics;
using System.Text;
using PxMapTools;

namespace PxBrush;

/// <summary>Writes the map files and textures of a model.</summary>
public static class Output
{
	static string N(float v) => MathF.Round(v, 4).ToString("0.####", CultureInfo.InvariantCulture);
	static string P(Vector3 v) => $"( {N(v.X)} {N(v.Y)} {N(v.Z)} )";
	static string A(Vector3 v, float shift) => $"[ {N(v.X)} {N(v.Y)} {N(v.Z)} {N(shift)} ]";

	static void Brush(StringBuilder text, Solid solid, Vector3 offset)
	{
		text.Append("{\n");
		foreach (Face face in solid.Faces)
		{
			Vector3 a = face.Points[0] + offset, b = face.Points[1] + offset, c = face.Points[2] + offset;
			// the order of the three points says which side is outside
			if (Vector3.Dot(Vector3.Cross(a - b, c - b), face.Normal) < 0)
				(a, c) = (c, a);
			float u = face.ShiftU - Vector3.Dot(offset, face.U) / face.ScaleU, v = face.ShiftV - Vector3.Dot(offset, face.V) / face.ScaleV;
			text.Append($"{P(a)} {P(b)} {P(c)} {face.Texture} {A(face.U, u)} {A(face.V, v)} 0 {N(face.ScaleU)} {N(face.ScaleV)}\n");
		}
		text.Append("}\n");
	}

	/// <summary>The fixed parts and the entity, without the world around them.</summary>
	static void Object(Model model, Recipe recipe, StringBuilder world, StringBuilder entities)
	{
		var fixedParts = model.Solids.Where(s => recipe.Entity == null || !s.Moving).ToList();
		if (fixedParts.Count > 0)
		{
			entities.Append("{\n\"classname\" \"func_detail\"\n");
			foreach (var solid in fixedParts)
				Brush(entities, solid, Vector3.Zero);
			entities.Append("}\n");
		}
		if (recipe.Entity == null)
			return;
		var (className, keys) = model.Entity();
		entities.Append($"{{\n\"classname\" \"{className}\"\n");
		foreach (var (key, value) in keys)
			entities.Append($"\"{key}\" \"{value}\"\n");
		foreach (var solid in model.Solids.Where(s => s.Moving))
			Brush(entities, solid, Vector3.Zero);
		if (className == "func_door_rotating")
		{
			// the origin brush marks the axis
			var box = new MapWriter();
			Vector3 size = new(4, 4, 8);
			box.Box(model.Hinge - size, model.Hinge + size, "ORIGIN");
			entities.Append(box.ToString());
		}
		entities.Append("}\n");
	}

	public static void Write(Model model, Recipe recipe, string folder, string? gameDir)
	{
		Directory.CreateDirectory(folder);
		var wad = new WadWriter();
		foreach (var picture in model.Textures.Values)
			wad.Add(picture.Name, picture.Width, picture.Height, 3, picture.Pixels);
		// the room of the test map
		wad.Add(model.Prefix + "_floor", 64, 64, 3, Checker(70, 62));
		wad.Add(model.Prefix + "_wall", 64, 64, 3, Checker(128, 120));
		wad.Save(Path.Combine(folder, recipe.Name + ".wad"));
		string textures = Path.Combine(folder, "textures");
		Directory.CreateDirectory(textures);
		foreach (var picture in model.Detail.Values)
		{
			Png.Write(Path.Combine(textures, picture.Name + ".png"), picture.Width, picture.Height, 3, 8, picture.Pixels);
			if (gameDir != null)
			{
				Directory.CreateDirectory(Path.Combine(gameDir, "textures"));
				File.Copy(Path.Combine(textures, picture.Name + ".png"), Path.Combine(gameDir, "textures", picture.Name + ".png"), true);
			}
		}

		var world = new StringBuilder();
		var entities = new StringBuilder();
		Object(model, recipe, world, entities);
		string head = $"{{\n\"classname\" \"worldspawn\"\n\"mapversion\" \"220\"\n\"wad\" \"{recipe.Name}.wad;zhlt.wad\"\n";

		// to import in the editor
		File.WriteAllText(Path.Combine(folder, recipe.Name + ".map"), head + "}\n" + entities);
		File.WriteAllText(Path.Combine(folder, recipe.Name + "_test.map"), head + Room(model) + "}\n" + entities + Lights(model));
		if (gameDir != null)
		{
			string maps = Path.Combine(gameDir, "maps");
			Directory.CreateDirectory(maps);
			File.Copy(Path.Combine(folder, recipe.Name + ".wad"), Path.Combine(maps, recipe.Name + ".wad"), true);
			File.Copy(Path.Combine(folder, recipe.Name + ".wad"), Path.Combine(gameDir, recipe.Name + ".wad"), true);
			File.Copy(Path.Combine(folder, recipe.Name + "_test.map"), Path.Combine(maps, recipe.Name + "_test.map"), true);
		}
	}

	static byte[] Checker(byte a, byte b)
	{
		var pixels = new byte[64 * 64 * 3];
		for (int i = 0; i < 64 * 64; i++)
			pixels[i * 3] = pixels[i * 3 + 1] = pixels[i * 3 + 2] = ((i % 64 / 32 + i / 64 / 32) & 1) == 0 ? a : b;
		return pixels;
	}

	static float Size(Model model) => MathF.Ceiling(MathF.Max(256, MathF.Max(model.Max.X - model.Min.X, model.Max.Z) * 2) / 16) * 16;

	static string Room(Model model)
	{
		float s = Size(model), h = MathF.Ceiling((model.Max.Z + 96) / 16) * 16;
		var room = new MapWriter();
		string wall = model.Prefix + "_wall";
		room.Box(new(-s - 16, -s - 16, -16), new(s + 16, s + 16, 0), model.Prefix + "_floor");
		room.Box(new(-s - 16, -s - 16, h), new(s + 16, s + 16, h + 16), wall);
		room.Box(new(-s - 16, -s - 16, 0), new(-s, s + 16, h), wall);
		room.Box(new(s, -s - 16, 0), new(s + 16, s + 16, h), wall);
		room.Box(new(-s, -s - 16, 0), new(s, -s, h), wall);
		room.Box(new(-s, s, 0), new(s, s + 16, h), wall);
		return room.ToString();
	}

	static string Lights(Model model)
	{
		float s = Size(model), z = MathF.Ceiling(model.Max.Z) + 48;
		string Light(float x, float y) => $"{{\n\"classname\" \"light\"\n\"origin\" \"{N(x)} {N(y)} {N(z)}\"\n\"_light\" \"255 244 228 700\"\n}}\n";
		return $"{{\n\"classname\" \"info_player_start\"\n\"origin\" \"0 {N(-s * 0.6f)} 40\"\n\"angle\" \"90\"\n}}\n"
			+ Light(-s / 2, -s / 2) + Light(s / 2, -s / 2) + Light(0, s / 2);
	}
}
