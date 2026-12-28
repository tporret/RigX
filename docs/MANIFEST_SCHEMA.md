# Starter Pack descriptors (version 1)

Place one UTF-8 JSON file per effect in `assets/manifests`. Files are parsed
when the host scans the assets root. Scans do not create or update these
files. Rescan and reinsert an effect after editing its descriptor. They describe controls, not executable
paths or saved parameter values. No editor is opened.

```json
{
  "schemaVersion": 1,
  "pluginId": "rigx.curated.dragonfly_hall",
  "match": ["Dragonfly Hall Reverb", "https://github.com/michaelwillis/dragonfly-reverb"],
  "display_name": "Dragonfly Hall",
  "category": "Reverb",
  "theme": "reverb_slate",
  "controls": [
    {"param_id":"decay","param_index":17,"label":"Decay","type":"knob","unit":"s","format":"plugin"}
  ]
}
```

All top-level fields are required. Use a unique `pluginId`, nonempty
`display_name` and `theme`, and one category: `Utility`, `Dynamics`, `Drive`, `Amp`, `Cab`, `Mod`,
`Delay`, `Reverb` or `EQ`. Each `match` entry is a complete plugin name
(case insensitive), LV2 URI, CLAP ID, or JUCE identifier. Avoid ambiguous
aliases. The NAM and AIDA-X entries target external wrappers, not native slots.

`controls` is a nonempty ordered array. Each item requires `label`, `type`
(`knob`, `toggle`, `slider`, `selector`) and at least one binding:

- `param_id`: stable string ID, including numeric IDs expressed as strings.
  LV2 port symbols also match JUCE's `sym:` prefix.
- `param_index`: zero-based integer in the hosted parameter list, not an
  audio port number. When both are provided, ID wins; the backup index must
  also match the label if the ID is missing. Duplicate bindings are invalid.
- `unit` is optional. `format` defaults to `plugin` for native display text.
  Other formats are `percent`, `decimal` (two places), `integer` and `onOff`
  (threshold 0.5), all operating on normalized values.

Unresolved controls are skipped. Without a match or any resolved controls,
the host derives a `generic` descriptor from the actual parameter list:
binary toggles, small discrete selectors, otherwise sliders. Read-only
parameters remain visible in metadata. Writes reject nonfinite values,
clamp to [0, 1], and quantize discrete steps. CLAP changes are delivered
at the start of the next processing block.
