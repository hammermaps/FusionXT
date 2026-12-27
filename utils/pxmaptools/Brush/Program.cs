// Copyright (C) 2026 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later

using System.Text.Json;
using PxBrush;
using PxMapTools;

const string Usage = """
	pxbrush make <picture.png>     a language model describes the picture, the brushes are built from it
	pxbrush prompt <picture.png>   print the question, to ask a model in a chat by hand
	pxbrush build <recipe.json>    build again after changing the recipe or with an answer from a chat

	--llm claude|openai   the model to ask (default claude: the command line of Claude Code)
	--model <name>        its model
	--rounds <n>          let the model compare the preview with the picture and correct it, n times (default 1)
	--out <folder>        default: a folder with the name of the object next to the picture
	--image <png>         picture of the recipe (build)
	--game <folder>       copy textures and the test map into this game
	--compile             compile the test map (needs --game)
	""";

var values = new Dictionary<string, string>();
var names = new List<string>();
bool compile = false;
for (int i = 0; i < args.Length; i++)
{
	if (args[i] == "--compile")
		compile = true;
	else if (args[i] is "--llm" or "--model" or "--rounds" or "--out" or "--image" or "--game" && i + 1 < args.Length)
		values[args[i]] = args[++i];
	else if (!args[i].StartsWith('-'))
		names.Add(args[i]);
	else
	{
		Console.WriteLine(Usage);
		return args[i] is "-h" or "--help" ? 0 : 2;
	}
}
if (names.Count != 2 || names[0] is not ("make" or "prompt" or "build"))
{
	Console.WriteLine(Usage);
	return 2;
}

try
{
	string input = Path.GetFullPath(names[1]);
	string? gameDir = values.TryGetValue("--game", out var game) ? Path.GetFullPath(game) : null;
	if (compile && gameDir == null)
		throw new InvalidDataException("--compile needs --game");

	if (names[0] == "prompt")
	{
		var picture = Png.Read(input);
		Console.WriteLine(Llm.Prompt(picture.width, picture.height));
		return 0;
	}

	Recipe recipe;
	Model model;
	string folder;
	if (names[0] == "build")
	{
		recipe = Recipe.Parse(File.ReadAllText(input));
		string image = values.GetValueOrDefault("--image") ?? (recipe.Image.Length > 0 ? Path.Combine(Path.GetDirectoryName(input)!, recipe.Image)
			: throw new InvalidDataException("say which picture belongs to the recipe: --image <png>"));
		recipe.Image = Path.GetFullPath(image);
		model = Make(recipe, recipe.Image);
		folder = values.GetValueOrDefault("--out") ?? Path.GetDirectoryName(input)!;
	}
	else
	{
		(int width, int height, _, int bits, _) = Png.Read(input);
		string backend = values.GetValueOrDefault("--llm") ?? "claude", question = Llm.Prompt(width, height);
		string? name = values.GetValueOrDefault("--model");
		Console.WriteLine($"asking {backend} about {Path.GetFileName(input)} …");
		string answer = await Llm.Ask(backend, name, question, [input]);
		// a wrong answer goes back once with what is wrong
		try
		{
			recipe = Recipe.Parse(answer);
			model = Make(recipe, input);
		}
		catch (InvalidDataException e)
		{
			Console.WriteLine($"the answer can't be built, asking again:\n{e.Message}");
			answer = await Llm.Ask(backend, name, $"{question}\n\nYour last answer was:\n{answer}\n\nIt is wrong:\n{e.Message}\nAnswer with the corrected JSON.", [input]);
			recipe = Recipe.Parse(answer);
			model = Make(recipe, input);
		}
		folder = values.GetValueOrDefault("--out") ?? Path.Combine(Path.GetDirectoryName(input)!, recipe.Name);
		Directory.CreateDirectory(folder);

		int rounds = int.TryParse(values.GetValueOrDefault("--rounds") ?? "1", out int r) ? r : 1;
		for (int round = 0; round < rounds; round++)
		{
			string preview = Path.Combine(folder, "preview.png");
			Preview.Write(model, recipe, preview);
			Console.WriteLine($"comparing, round {round + 1} …");
			answer = await Llm.Ask(backend, name, $"{question}\n\nThis recipe was built from your description of picture1:\n{JsonSerializer.Serialize(recipe, Recipe.Json)}\n\n"
				+ "picture2 shows the result: from the front, turned, and opened. Compare it with picture1 (its pixels are the ones meant in the recipe). "
				+ "Correct rectangles, depths and missing or wrong parts. Answer with the whole JSON.", [input, preview]);
			try
			{
				var better = Recipe.Parse(answer);
				model = Make(better, input);
				recipe = better;
			}
			catch (InvalidDataException e)
			{
				Console.WriteLine($"the correction can't be built, keeping the last one:\n{e.Message}");
				break;
			}
		}
		recipe.Image = input;
	}

	Directory.CreateDirectory(folder);
	string copy = Path.Combine(folder, "picture.png");
	if (Path.GetFullPath(recipe.Image) != Path.GetFullPath(copy))
		File.Copy(recipe.Image, copy, true);
	recipe.Image = "picture.png";
	File.WriteAllText(Path.Combine(folder, "recipe.json"), JsonSerializer.Serialize(recipe, Recipe.Json) + "\n");
	Output.Write(model, recipe, folder, gameDir);
	Preview.Write(model, recipe, Path.Combine(folder, "preview.png"));
	Report(model);
	Console.WriteLine($"written to {Path.GetFullPath(folder)}: {recipe.Name}.map and .wad (editor), preview.png, recipe.json, textures/");

	if (compile)
	{
		string compilers = Compiler.FindCompilers(gameDir!) ?? throw new IOException("the map compilers were not found");
		if (!await Compiler.Compile(compilers, Path.Combine(gameDir!, "maps", recipe.Name + "_test.map"), Console.WriteLine))
			return 1;
	}
	return 0;
}
catch (Exception e) when (e is InvalidDataException or IOException or UnauthorizedAccessException or HttpRequestException or System.ComponentModel.Win32Exception or TaskCanceledException)
{
	Console.Error.WriteLine(e.Message);
	return 1;
}

static Model Make(Recipe recipe, string image)
{
	var (width, height, channels, bits, pixels) = Png.Read(image);
	if (bits != 8 || channels < 3)
		throw new IOException("the picture must be a color PNG with 8 bits");
	recipe.Check(width, height);
	return Model.Build(recipe, width, height, channels, pixels);
}

static void Report(Model model) =>
	Console.WriteLine($"{model.Solids.Count} brushes, {model.Textures.Count} textures, {model.Max.X - model.Min.X:0} x {model.Max.Y - model.Min.Y:0} x {model.Max.Z - model.Min.Z:0} units");
