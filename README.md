# BriansFurnishings

Design furniture you could actually build, inside the [BriansGameEngine](https://github.com/bcroner/BriansGameEngine) editor.

![The Furniture Studio with a dining chair open](docs/studio.png)

Pick a chair, table, sofa, bed or bookcase to start from, or start from nothing. Drag it to size, change its finish, check that it will stand up, then print the drawings, send it to a 3D printer or drop it straight into a game.

## Open the Furniture Studio

Clone both projects side by side, then build the editor:

```bash
git clone https://github.com/bcroner/BriansFurnishings.git
git clone https://github.com/bcroner/BriansGameEngine.git
cd BriansGameEngine
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target BriansGameEditor -j
./build/BriansGameEditor --furniture
```

In an editor that is already open, press **Furniture Studio** in the menu bar. The Studio runs on macOS and Linux.

## Design something

1. **Choose a starting point.** There are 15 templates across seating, tables, bedroom and storage.
2. **Set the size.** Use the sliders, or type a size in any style: `75`, `29 1/2`, `5' 2"`, `120cm`.
3. **Change any part.** Click it, then drag it to slide it, or use the handles to move, rotate and resize. Parts snap to each other and to the floor.
4. **Pick finishes.** 30 woods, paints, fabrics, leathers, stones, metals and glasses.
5. **Read the check at the top right.** It finds loose parts, pieces that would tip and shelves that would sag, and says how to fix them.

Moving a slider later keeps your own changes: parts you moved, recoloured, added or removed stay that way.

| To do this | Use |
|---|---|
| Turn the view | Drag the background, or right-drag anywhere |
| Slide the view | Shift-drag, or middle-drag |
| Zoom | Scroll |
| Fit to view | `F` |
| Move, rotate, resize | `W`, `E`, `R` |
| Duplicate, mirror, remove | `Ctrl+D`, `M`, `Delete` |
| Undo, redo, save | `Ctrl+Z`, `Ctrl+Shift+Z`, `Ctrl+S` |
| Ignore snapping | Hold `Alt` |

On a Mac, use `Cmd` in place of `Ctrl`.

Designs are saved in a `Furniture` folder where the editor was started, as readable `.bfd.json` files. If the editor closes unexpectedly, the Studio offers your unsaved work back.

## What you can take away

| Export | For |
|---|---|
| Build sheet (`.html`) | Front, side and top drawings with sizes, a cut list and cautions, ready to print |
| Cut list (`.csv`) | A spreadsheet of every part |
| 3D model (`.glb`) | Games and the web, with finishes |
| 3D print (`.stl`) | Solid geometry in millimetres |
| OBJ (`.obj`) | Other 3D programs |

**Use in game** puts the piece in the open scene, or updates it there after a change. It can also place it in the **room planner**, which checks collisions and walkways and totals water, drain and power needs.

Weights and strength checks are estimates from typical material values. They are not an engineering certification.

## Use it without the editor

```bash
cmake -S . -B build && cmake --build build && ctest --test-dir build

./build/brians_furnishings design                      # list the templates
./build/brians_furnishings design sofa seats=2 Upholstery=wool-charcoal sofa.glb sofa.html
./build/brians_furnishings                             # the sample kitchen and bath room
```

Parameter and finish names are the ones in a saved `.bfd.json` file.

`include/BriansFurnishingsCAPI.h` offers the same to any language through a C API: designs (`bf_design_*`), materials (`bf_material_*`) and rooms (`bf_room_*`).

## Where things are

| Folder | What is in it |
|---|---|
| `src/`, `include/` | Design model, templates, geometry, checks, file formats, rooms and the C API |
| `studio/` | The Furniture Studio: workspace, widgets and renderer |
| `tests/` | Tests for all of the above except the workspace |

To add a template, write one function and one table entry in `src/DesignTemplates.cpp`. The Studio, its thumbnails and the tests pick it up.

## License

GNU Affero General Public License v3.0, see `LICENSE`. The Figtree font in `studio/fonts` is under the SIL Open Font License.
