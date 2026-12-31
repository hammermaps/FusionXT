---
sidebar_position: 5
description: Guide to the FusionXT material system for level-designers and 3D-modellers — physical materials, visual properties, texture binding, and texture naming conventions.
---

# Working with Materials

FusionXT uses a simple file-based material system. All settings live in text files under the `scripts/` folder — no coding required.

There are two kinds of materials:

- **Physical materials** — define how a surface behaves on interaction: footstep sounds, impact sounds, decals, particles. Declared in `scripts/materials.def`.
- **Visual materials** — define how a surface looks: smoothness, reflections, normal maps, parallax, etc. Declared in `scripts/*.mat` files. These also link to a physical material.

---

## Physical Materials (`scripts/materials.def`)

This file lists all physical materials. Each entry connects a surface type to sounds and effects.

```
"default"
{
    "impact_decal"    "shot"
    "impact_parts"    "test_impact" "test_smoke" "concrete_chips"
    "impact_sound"    "debris/concrete1.wav" "debris/concrete2.wav" "debris/concrete3.wav" "debris/concrete4.wav"
    "step_sound"      "materials/pstep_1.wav" "materials/pstep_2.wav" "materials/pstep_3.wav"
}

"metal"
{
    "impact_decal"    "shot_metal"
    "impact_parts"    "metal_flash" "metal_spark"
    "impact_sound"    "debris/metal1.wav" "debris/metal2.wav" "debris/metal3.wav"
    "step_sound"      "player/pl_metal1.wav" "player/pl_metal2.wav" "player/pl_metal3.wav" "player/pl_metal4.wav"
}
```

### Properties

| Property | What it does | Max count |
|----------|-------------|-----------|
| `impact_decal` | Decal group name (defined in `gfx/decals/decalinfo.json`) | 1 |
| `impact_parts` | Particle effects spawned on impact | 16 |
| `impact_sound` | Sound files played when something hits this surface (path relative to `sound/`) | 16 |
| `impact_volume` | Volume of the impact sound, 0–1 (default 1) | 1 |
| `impact_attenuation` | How fast the impact sound fades with distance, 0–4 (default 1) | 1 |
| `impact_sparks` | `1`: every second hit makes sparks, like computers in Half-Life | 1 |
| `bounce` | Speed a thrown hand grenade keeps after hitting this surface, 0–2 (default 1): dirt and snow swallow it, metal gives it back | 1 |
| `crowbar_volume` | Volume of the crowbar itself on this surface, 0–1 (default 0.2) | 1 |
| `step_sound` | Sound files played when walking on this surface. The right and the left foot take turns: right, left, right, left, ... | 16 |
| `step_volume` | Volume when walking and when running (default `"0.2" "0.5"`) | 2 |
| `step_time` | Milliseconds between two steps when walking and when running (default `"400" "300"`) | 2 |
| `type` | Letters of this material in `sound/materials.json`, see below | 7 |
| `base` | Copies all values from a material further up in the file. Must be the first property | 1 |

All values of a property must be on the same line. You can add any number of custom materials — just add a new block with a unique name, then bind it to textures via `.mat` files.

```
"snow"
{
    "base"          "dirt"
    "type"          "NO"
    "step_sound"    "player/pl_snow1.wav" "player/pl_snow2.wav" "player/pl_snow3.wav" "player/pl_snow4.wav"
}
```

Sounds that do not exist are skipped. If none of a list exists, the material keeps the sounds of its `base`, or takes those of `default`. That is why `snow` sounds like dirt until you add sounds for it: Half-Life has none.

If no `"default"` block exists in the file, a built-in fallback with concrete sounds is used. Four materials are used by the game itself and have built-in values as well: `slosh` (shallow water), `wade` (deeper water), `ladder` and `flesh` (hits on characters).

### Impact particles (`gfx/particles/effects.json`)

The names in `impact_parts` are effects of this file. A bullet or a crowbar that hits the surface plays all of them.
A shot from the air into water adds `water_spray` and `water_mist` and a splash sound.

Each effect sets `count`, `texture`, `velocity`, `accel`, `color`, `alpha`, `radius`, `length`, their changes per
second (`...Velocity`), `flags` (`Bounce`, `Stretch`, `Friction`, `Additive`, `Light`, `NotInWater`, `Underwater`,
`Instant`) and `useNormal`. A range is written as `"a..b"`. Two more keys:

| Key | What it does |
|-----|--------------|
| `normalSpeed` | Added speed away from the surface that was hit |
| `light` | A short light: `[ red, green, blue, radius, seconds ]`, colours 0–1 |

The path of a particle is `velocity * t + accel * 13.3 * t²` with the default gravity, so `accel` -30 falls about
like a real object.

### Texture list (`sound/materials.json`)

Textures without a material in a `.mat` file are looked up in `sound/materials.json`: one array of texture names for
each material. The key is the name of a material or its letter: `C` default, `M` metal, `D` dirt, `V` vent, `G`
grate, `T` kafel (tile), `S` shlak, `W` wood, `P` electronic, `Y` glass, `F` flesh, `N` and `O` snow.

```json
{
	"textures": {
		"metal": [ "DUCT_FLR01", "my_very_long_metal_floor_01" ],
		"W": [ "planks_dark" ]
	}
}
```

Prefixes like `+0`, `-0`, `{` and `!` are ignored. A name which ends in `*` stands for all textures with the same
first 12 characters; the lists of Half-Life know no more. Comments and trailing commas are allowed, mistakes are
reported in the console.

Half-Life and its mods have the list as `sound/materials.txt`, which the game does not read.
`scripts/stage_json_data.sh` converts it when the game is staged, by hand:
`scripts/txt_to_json.py materials <materials.txt> sound/materials.json`.

## Visual Materials (`scripts/*.mat`)

`.mat` files in the `scripts/` directory are loaded automatically. You can have one file or many — they all get merged. Each block in a `.mat` file describes the visual properties of a specific texture, and can also link it to a physical material.

### Full Property Reference

```
"texture_name"
{
    "material"       "metal"       // links to a physical material from materials.def
    "smoothness"     "0.8"         // how smooth the surface is: 0.0 (rough) to 1.0 (mirror-like)
    "reflectScale"   "0.3"         // reflection brightness: 0.0 to 1.0
    "refractScale"   "0.5"         // refraction strength (only for transparent surfaces): 0.0 to 1.0
    "aberrationScale" "0.01"       // chromatic aberration effect (transparent surfaces): 0.0 to 0.1
    "gloss"          "1.0"         // models: share of the glossy light, 0 turns the pale rim off (matte)
    "reliefScale"    "0.02"        // parallax mapping height: 0.0 to 1.0 (requires a heightmap texture)
    "swayHeight"     "10"          // height from model origin where vegetation swaying starts; 0 = disabled
    "detailScale"    "4 4"         // tiling scale of the detail texture (X Y)
    "detailmap"      "textures/grunge_detail"  // custom detail texture path
    "diffuseMap"     "textures/my_diffuse"     // custom diffuse (albedo) texture path
    "normalMap"      "textures/my_normal"      // custom normal map path
    "glossMap"       "textures/my_gloss"       // custom gloss / ORM texture path

    // old format — automatically converted to smoothness
    "glossExp"       "32"          // gloss exponent (0-256)
}
```

### Default Values

| Property | Default | Notes |
|----------|---------|-------|
| `smoothness` | 0.0 | |
| `detailScale` | 10.0 10.0 | |
| `reflectScale` | 0.0 | |
| `refractScale` | 0.0 | |
| `aberrationScale` | 0.0 | |
| `reliefScale` | 0.0 | |
| `swayHeight` | 0 | disabled |
| `material` | built-in default | concrete-like material |

### `glossExp` (old) → `smoothness` (new)

If you have old content using `glossExp` (0–256 range), it is converted automatically:  
`smoothness = sqrt(glossExp / 256.0)`

---

## Binding Materials to Textures

### Brush (world) textures

Use the exact texture name as the block name:

```
"WALL_CONCRETE01"
{
    "material"    "concrete"
    "smoothness"  "0.3"
    "reliefScale" "0.01"
}
```

### Studiomodel textures

Use the format `"modelname/texturename"`:

```
"box/body"
{
    "material"    "wood"
}

"v_9mmAR/body"
{
    "material"    "metal"
    "reflectScale" "0.3"
}
```

The engine first tries the model-specific key (`box/body`), then falls back to the bare texture name (`body`).

---

## Texture Map Naming Conventions

For each texture, FusionXT automatically looks for additional map files using suffixes. If you specify `diffuseMap`, `normalMap`, `glossMap`, or `detailmap` in a `.mat` file, those paths are used directly. Otherwise, the engine looks up these suffixes:

| Suffix | Map type | Example |
|--------|----------|---------|
| `_norm` | Normal map | `wall1_norm.dds` |
| `_gloss` or `_pbr` | Gloss / ORM texture | `wall1_gloss.dds` |
| `_luma` | Self-illumination (emissive) | `wall1_luma.dds` |
| `_hmap` | Heightmap (parallax) | `wall1_hmap.dds` |
| `_detail` | Detail texture | `wall1_detail.dds` |

For studiomodels, place external textures at: `textures/modelname/texturename[_suffix].[tga|dds]`

---

## Terrain / Landscape Layers

FusionXT supports multi-layer terrain blending. A single brush face can have up to **16 texture layers** controlled by a heightmap.

### Setup

1. **Heightmap image** — a grayscale `.tga` named `maps/mapname_heightmap.tga`
2. **Layer definitions** — a file `maps/mapname_land.json` that assigns textures and physical materials to height values:

```json
{
	"landscapes": {
		"desert": {
			"indexMap": "maps/mymap_heightmap.tga",
			"layers": [ "textures/sand", "textures/rock" ],
			"tessSize": 64,
			"texScale": 1.0
		}
	}
}
```

3. Each layer can have its own physical material (footstep sounds, impact effects, etc.)

The engine samples the heightmap at the contact point to determine which layer is active, then uses that layer's physical material for sound and decal effects.

---

## PBR Gloss Map Channel Layout

When using the physically-based rendering mode (`r_lighting_brdf 1`), the `_gloss` or `_pbr` texture packs four parameters into its RGBA channels:

| Channel | Parameter | Range |
|---------|-----------|-------|
| R | Smoothness | 0.0 (rough) – 1.0 (smooth) |
| G | Metalness | 0.0 (dielectric) – 1.0 (pure metal) |
| B | Ambient occlusion | 0.0 (fully occluded) – 1.0 (no occlusion) |
| A | Specular intensity | 0.0 (no specular) – 1.0 (full) |

Smoothness is the inverse of roughness: `smoothness = 1.0 - roughness`.

---

## GoldSrc Texture Type Compatibility

Old GoldSrc maps and mods use a single-character system to identify surface types. These characters are still recognised by FusionXT:

| Character | Surface type |
|-----------|--------------|
| `'C'` | Concrete |
| `'M'` | Metal |
| `'D'` | Dirt |
| `'V'` | Vent |
| `'G'` | Grate |
| `'T'` | Tile |
| `'S'` | Slosh (shallow water) |
| `'W'` | Wood |
| `'P'` | Computer / electronic |
| `'Y'` | Glass |
| `'F'` | Flesh |
