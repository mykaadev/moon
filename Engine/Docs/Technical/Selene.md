# Selene

Selene is the virtual geometry of `moon`: it divides a very dense mesh into small clusters and draws only the detail that you can see.
It is in development, and it does not change how the engine draws a mesh yet.

## Mark a mesh for Selene

Nothing reads the mark yet, so the editor does not show it. It goes in the `.meta` file of the mesh:

```toml
[Import]
bSelene = true
```

Mark only dense, opaque meshes that do not move. For all other meshes, use levels of detail. See [3D Rendering](Rendering3D.md).

## Source

| Type | Responsibility |
|---|---|
| `FMeshImportSettings` | The import settings of a mesh |

The setting is in `Engine/Source/Engine/Assets`.
