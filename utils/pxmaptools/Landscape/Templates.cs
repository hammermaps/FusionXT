using PxMapTools;

namespace PxLandscape;

/// <summary>Starting points; the seed moves the hills and mountains.</summary>
public static class Templates
{
	public static readonly string[] Names = ["meadow hills", "mountains", "winter peaks", "forest", "lake valley", "island", "canyon", "desert mesas", "volcano"];

	public static Project Make(string name, int seed)
	{
		var random = new Random(seed);
		float Between(float a, float b) => MathF.Round(a + (b - a) * random.NextSingle());
		var project = new Project { Name = name.Replace(' ', '_') };
		var spec = project.Terrain;
		spec.Min = [-3072, -3072];
		spec.Size = [6144, 6144];
		spec.Cell = 96;
		spec.Seed = seed;
		spec.Sky = new SkyBox();

		static Feature F(string type, Action<Feature> set)
		{
			var feature = new Feature { Type = type };
			set(feature);
			return feature;
		}
		static Material M(string texture, float minSlope = 0, float? below = null, float? above = null) => new()
		{
			Texture = texture, Scale = 1.5f, Slope = [minSlope, 90], Height = [above ?? -100000, below ?? 100000]
		};
		Feature Noise(float height, float scale) => F("noise", f => { f.Height = height; f.Scale = scale; f.Octaves = 4; });
		Feature Border(float height, float width) => F("border", f => { f.Height = height; f.Width = width; f.Rough = 0.6f; f.Scale = 900; });
		Feature Erosion(int iterations) => F("erosion", f => { f.Iterations = iterations; f.Amount = 0.35f; });
		Feature Smooth() => F("smooth", f => f.Amount = 0.3f);
		Feature Mountain(string type, float x, float y, float radius, float height, float rough) => F(type, f =>
		{
			f.At = [x, y];
			f.Radius = [radius];
			f.Height = height;
			f.Rough = rough;
			f.Scale = 700;
		});
		Feature Line(string type, int count, Action<Feature> set)
		{
			var feature = F(type, set);
			for (int i = 0; i < count; i++)
				feature.Points.Add([MathF.Round(-2600 + 5200f * i / (count - 1)), Between(-1100, 1100)]);
			return feature;
		}
		void Grow(string texture, string profile, float factor) => project.Vegetation.Add(new Growth { Texture = texture, Profile = profile, Factor = factor });
		void Water(float level) => spec.Water = new WaterLevel { Level = level, Texture = Assets.Water };

		switch (name)
		{
		case "mountains":
			spec.Features = [Noise(90, 1500), F("peaks", f => { f.Count = 9; f.Radius = [1150]; f.Height = 1150; f.Rough = 0.55f; f.Scale = 650; }),
				Border(420, 900), Erosion(2), Line("path", 4, f => { f.Width = 260; f.Falloff = 380; })];
			spec.Materials = [M("ls_snow", 0, above: 640), M("ls_rock", 33), M("ls_grass")];
			Grow("ls_grass", "pine_forest", 0.12f);
			break;
		case "winter peaks":
			spec.Features = [Noise(80, 1400), F("range", f => { f.Points = [[-2800, Between(600, 1800)], [0, Between(900, 2000)], [2800, Between(600, 1800)]]; f.Width = 1500; f.Height = 900; f.Rough = 0.6f; f.Scale = 700; }),
				Mountain("mountain", Between(-2000, 2000), Between(-2200, -1400), 1200, 520, 0.6f), Border(300, 800), Erosion(6), Smooth()];
			spec.Materials = [M("ls_rockdark", 40), M("ls_snow")];
			Grow("ls_snow", "conifer_forest", 0.05f);
			project.Sky = "overcast";
			project.Fog = 7;
			break;
		case "forest":
			spec.Features = [Noise(110, 1700), Noise(30, 420), Border(260, 700), Line("path", 4, f => { f.Width = 220; f.Falloff = 260; })];
			spec.Materials = [M("ls_rock", 38), M("ls_dirt")];
			Grow("ls_dirt", "mixed_forest", 0.7f);
			project.Fog = 7;
			break;
		case "lake valley":
			spec.Features = [Noise(70, 1300), Border(620, 1500), Erosion(5), Smooth(), F("crater", f => { f.At = [Between(-500, 500), Between(-500, 500)]; f.Radius = [1250]; f.Depth = 340; f.Height = 0; f.Rough = 0.4f; f.Scale = 900; })];
			spec.Materials = [M("ls_sand", 0, below: -60), M("ls_rock", 34), M("ls_grass")];
			Water(-90);
			Grow("ls_grass", "park", 0.25f);
			Grow(Assets.Water, "pond", 1);
			project.Start = [0, -1900, 90];
			break;
		case "island":
			spec.Features = [Noise(70, 900), Mountain("mountain", Between(-500, 500), Between(-300, 900), 1500, 620, 0.5f), Border(-520, 1700), Erosion(5), Smooth()];
			spec.Materials = [M("ls_sand", 0, below: 30), M("ls_rock", 34), M("ls_grass")];
			Water(-60);
			Grow("ls_grass", "shrubland", 0.3f);
			break;
		case "canyon":
			spec.Base = 200;
			spec.Features = [Noise(60, 1100), Line("canyon", 5, f => { f.Width = 520; f.Depth = 620; f.Falloff = 300; f.Rough = 0.5f; f.Scale = 800; f.Step = 1; f.Amount = 0.7f; }),
				Erosion(3), Border(260, 600)];
			spec.Materials = [M("ls_rockdark", 45), M("ls_rock", 20), M("ls_sand")];
			Grow("ls_sand", "steppe", 0.15f);
			break;
		case "desert mesas":
			spec.Features = [Noise(70, 1500), Border(330, 800)];
			for (int i = 0; i < 4; i++)
				spec.Features.Add(F("mesa", f => { f.At = [Between(-2400, 2400), Between(-2400, 2400)]; f.Radius = [Between(350, 800)]; f.Height = Between(260, 480); f.Falloff = 420; f.Rough = 0.25f; }));
			spec.Features.AddRange([F("crater", f => { f.At = [Between(-1000, 1000), Between(-1000, 1000)]; f.Radius = [620]; f.Depth = 320; f.Height = 70; f.Rough = 0.45f; f.Scale = 1100; }),
				Noise(30, 330), Erosion(5), Smooth()]);
			spec.Materials = [M("ls_rockdark", 38), M("ls_sand")];
			spec.Rocks = [new Scatter { Texture = "ls_rockdark", Count = 80, Radius = [14, 70], Rect = [-2400, -2400, 2400, 2400] }];
			Grow("ls_sand", "steppe", 0.08f);
			project.Sky = "dusk";
			break;
		case "volcano":
			spec.Features = [Noise(70, 1200), Mountain("volcano", Between(-600, 600), Between(200, 1200), 2100, 1000, 0.5f), Border(260, 700), Erosion(4), Smooth()];
			spec.Features[1].Depth = 420;
			spec.Materials = [M("ls_rockdark", 24), M("ls_dirt")];
			spec.Rocks = [new Scatter { Texture = "ls_rockdark", Count = 120, Radius = [12, 60], Rect = [-2400, -2600, 2400, 600] }];
			Grow("ls_dirt", "steppe", 0.04f);
			project.Sky = "overcast";
			project.Start = [0, -2000, 90];
			break;
		default:	// meadow hills
			spec.Features = [Noise(150, 1900), Noise(30, 450), Border(320, 900), Smooth(), Line("path", 4, f => { f.Width = 240; f.Falloff = 300; })];
			spec.Materials = [M("ls_rock", 36), M("ls_grass")];
			Grow("ls_grass", "summer_meadow", 0.2f);
			break;
		}
		// on the road, if there is one: it is flat and leads somewhere
		if (spec.Features.FirstOrDefault(f => f.Type == "path") is { } road)
			project.Start = [road.Points[1][0], road.Points[1][1], 0];
		return project;
	}
}
