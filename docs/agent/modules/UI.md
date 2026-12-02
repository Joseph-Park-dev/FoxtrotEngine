# Module: UI.dll

**Path:** `Engine/UI/` · **Project:** `UI.vcxproj`  
**Output:** `UI.dll`

## Role

UI plugin: font/glyph resources, `UIComponent`, `Button`, font map, module entry (`Plugin/UI.cpp`).

## Folder map

| Area | Path |
|------|------|
| Components | `include/Component/UIComponent.h`, `Button.h` |
| Font / text | `include/ResourceSystem/Font/`, `FTFontMap.h` |
| Plugin | `include/Plugin/UI.h`, `src/Plugin/` |

## Serialization

`FTFont.h`, `Button.h`, `UIComponent.h` contain nested `Common::ChunkKey` — grep before adding fields.

## Contracts

Font interfaces also appear in `Engine/Graphics/include/ResourceSystem/Font/IFont.h` (header contract); concrete font in UI.

## Links

- Plugin DLL; rendering may interact with D3D11 via existing component/renderer paths — do not duplicate GPU code in UI

## Typical feature touches

| Change | Start here |
|--------|------------|
| New widget | `UIComponent` pattern, `Button` reference |
| Font loading / kerning | `ResourceSystem/Font/` |
| Hit testing / input | coordinate with Runtime input + D3D11 draw |

## Build verify

`Engine/UI/UI.vcxproj`. Rebuild D3D11 if shared render component contracts change.

## Deep detail

`docs/agent/modules/D3D11.md` for draw components; `Graphics.md` for `IFont`.