# Biome ground texture set

These tileable top-down base color maps are prepared for Unreal landscape materials:

| Asset | Unreal texture | Intended surface |
| --- | --- | --- |
| `T_TLW_UserGrass_Fine_Seamless_4K.png` | `/Game/TLW/Textures/T_TLW_UserGrass_Fine_Seamless_4K` | User-provided fine grass; assigned to the current ground material |
| `T_TLW_UserSand_Gravel_Seamless_4K.png` | `/Game/TLW/Textures/T_TLW_UserSand_Gravel_Seamless_4K` | User-provided pale sand/gravel |
| `T_TLW_UserSnow_Seamless_4K.png` | `/Game/TLW/Textures/T_TLW_UserSnow_Seamless_4K` | User-provided snow |
| `T_TLW_Biome_GrassFine_4K.png` | `/Game/TLW/Textures/T_TLW_Biome_GrassFine_4K` | Generated fine grass, dry blades, and soil |
| `T_TLW_Biome_Snow_4K.png` | `/Game/TLW/Textures/T_TLW_Biome_Snow_4K` | Packed winter snow |
| `T_TLW_Biome_Swamp_4K.png` | `/Game/TLW/Textures/T_TLW_Biome_Swamp_4K` | Peat, moss, damp soil, sparse ground reeds |
| `T_TLW_Biome_DesertSand_4K.png` | `/Game/TLW/Textures/T_TLW_Biome_DesertSand_4K` | Wind-textured sand and sparse pebbles |

Each generated source is 1254x1254, preserved as `*_Source.png`; the `*_4K.png` images are 4096x4096 Lanczos enlargements. The images were generated as seamless ground tiles and edge-balanced before upscaling. This gives 4K texture dimensions but not native 4K source detail.

## Unreal integration

The user's original JPGs are preserved in `UserTextures/` at 6000x4004 (grass), 6016x4016 (sand/gravel) and 4500x3000 (snow). Seamless derivatives are square 4096x4096 PNGs in `UserTextures/Seamless/`; they were center-cropped, offset and cross-faded across their seams. Original JPGs remain unchanged. The Unreal imports use a 4096 maximum texture size and regular texture-group mip generation.

`M_TLW_BiomeGround` now has paintable LandscapeLayerBlend targets named `Grass`, `Desert`, `Snow`, and `Swamp`. The seamless user grass is connected both as the `Default` fallback and the `Grass` layer. Desert uses the user sand/gravel texture, Snow uses the user snow texture, and Swamp uses the generated swamp texture. All samples share the material's Absolute World Position XY UV chain at 64x tiling (`0.000317460246` multiplier), so the current texture scale is preserved.

Layer Info assets were created and saved at:

| Paint target | Layer Info asset |
| --- | --- |
| Grass | `/Game/TLW/Landscape/Layers/Grass_LayerInfo` |
| Desert | `/Game/TLW/Landscape/Layers/Desert_LayerInfo` |
| Snow | `/Game/TLW/Landscape/Layers/Snow_LayerInfo` |
| Swamp | `/Game/TLW/Landscape/Layers/Swamp_LayerInfo` |

The landscape has not been painted or assigned layer weights. To paint the biome regions, open the target level, select the Landscape, switch to Landscape > Paint, assign each matching Layer Info asset with the `+` control beside its target layer, then paint the desired areas. Grass remains the material's default fallback for unpainted areas. No map biome distribution was changed.
