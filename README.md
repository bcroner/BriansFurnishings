# BriansFurnishings

End-to-end parametric interior engineering, 3D viewport visualization (`BriansGameEngine`), spatial collision & clearance auditing, factory CAD schematic generation, and automated field installation dispatch (`BriansTrades` / `Grab-a-Bot`).

## Features
- **Parametric CAD & Utility Specs**: Dimensions, materials, and MEP rough-ins (water, drain, voltage, amperage).
- **Spatial Collision & Clearance Validation**: 3D AABB boundary checks, physical intersection detection, and walkway/door-swing clearance enforcement.
- **3D & Factory Exports**: Generates `assets/residence_layout.json` and Wavefront `assets/residence_layout.obj` for immediate 3D viewport inspection.

## Build & Run
```bash
cmake -S . -B build && cmake --build build && ./build/brians_furnishings
```

## License
Licensed under the **GNU Affero General Public License v3.0 (AGPL-3.0)** — see the `LICENSE` file for details.
