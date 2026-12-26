---
sidebar_position: 12
---

# Player templates

`templates/player.json` in the game folder holds sets of properties for the player, for example for a chapter played as
another character. The file is optional. The entry `default` counts for everyone who has not been given another one.

```json
{
	"default": {},
	"guard": {
		"maxspeed": 250,
		"suit_sentences": false,
		"prohibited_items": [ "item_longjump", "weapon_egon" ]
	}
}
```

The entity `player_template` gives the player who fired it the template named in `netname` (empty: `default`). The template
stays through level changes and saved games. As a `master`, or watched by `multi_watcher`, the entity is on while the player
has its template.

| Property | Effect |
| --- | --- |
| `ent_template` | entry of `templates/entities.json` for the player, for other sounds and visuals, see [entity templates](entity_templates.md) |
| `maxspeed` | usual speed; heavy weapons and `player_speed` still count before it |
| `suit_sentences` | whether the suit speaks, in place of the switch of the game features |
| `nosuit_allow_healthcharger` | health chargers work without the suit |
| `play_hev_dead` | flat line of the suit on death: `always`, `suit` (only with the suit), `never` |
| `allowed_items` | the player can only pick up these items and weapons (class names) |
| `prohibited_items` | these cannot be picked up; without effect next to `allowed_items` |
| `hud_color`, `hud_color_nosuit`, `hud_color_critical` | color of the HUD, without the suit, and of low health, as `"255 160 0"`, `"#FFA000"` or an array |
| `hud_draw_nosuit` | health, armor and ammunition show without the suit |
| `weapons` | other view models by class name: `{ "weapon_crowbar": { "viewmodel": "models/v_my_crowbar.mdl" } }`; `viewmodel_detonator` for the radio of the satchel charges. A missing model is reported and ignored |

Not available, unlike in halflife-featureful: colors of the HUD and other view models of weapons.
