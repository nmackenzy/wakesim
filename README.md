# WakeSim

Real-time 2D flow simulator for Windows. Drop in shapes, or draw your own, and watch the wake react live on your GPU.

![Vorticity view: a vortex street behind a circle at Re 100](docs/images/vorticity.png)

<p align="center"><em>Vorticity: blue spins clockwise, red counter-clockwise</em></p>

<table>
  <tr>
    <td width="50%"><img src="docs/images/speed.png" alt="Speed view of the same flow" width="100%"></td>
    <td width="50%"><img src="docs/images/dye.png" alt="Dye view of the same flow" width="100%"></td>
  </tr>
  <tr>
    <td align="center"><em>Speed</em></td>
    <td align="center"><em>Dye</em></td>
  </tr>
</table>

<table>
  <tr>
    <td width="50%"><img src="docs/images/custom-shape.png" alt="Wake behind a hand-drawn shape" width="100%"></td>
    <td width="50%"><img src="docs/images/three-circles.png" alt="Interacting wakes of three circles" width="100%"></td>
  </tr>
  <tr>
    <td align="center"><em>Custom shape</em></td>
    <td align="center"><em>Three circles</em></td>
  </tr>
</table>

<p align="center"><em>All at a Reynolds number of about 100, based on each object's height</em></p>

## Features

- Lattice Boltzmann solver (D2Q9, Smagorinsky) running entirely on the GPU
- Two interchangeable backends: OpenGL compute (any vendor) and CUDA (NVIDIA)
- Circles, squares, NACA 0012 airfoils, and shapes drawn from lines and arcs
- Drag, resize and rotate objects while the flow runs
- Vorticity, speed and dye views with editable colours
- Presets from creeping flow (Re 5) to a turbulent wake (Re 1000)
- One small exe: no installer, no other files

## Controls

| Input | Action |
| --- | --- |
| Drag an object | Move it |
| Click an object | Select it |
| Hold on empty fluid | Temporary obstacle |
| Ctrl+click a slider | Type a value |
| Space | Run / pause |
| . (period) | Single step, while paused |
| Delete or Backspace | Delete the selected object |
| Esc | Cancel drawing, otherwise deselect |
| F11 | Fullscreen |
| Tab | Hide / show the panel |

To draw a shape, pick *Line*, *Arc L* or *Arc R*, then click points on the canvas. Click near the first point, or *Done*,
to close it.

## The physics

When a fluid flows past an object, friction slows it near the surface. That slow layer separates from the sides and
leaves a **wake** behind the object. What the wake does depends mostly on one quantity, the **Reynolds number**:

$$Re = \frac{U L}{\nu}$$

Here $U$ is the flow speed, $L$ the object's height across the flow, and $\nu$ the fluid's viscosity. It compares inertia,
which keeps the fluid moving, with viscosity, which smooths motion out. Flows with the same Re and the same geometry
behave alike, whatever the actual size or fluid.

For a circle, raising Re takes the flow through these stages, each available as a preset:

| Re | What you see |
| --- | --- |
| 5 | **Creeping flow:** the fluid closes smoothly behind the object |
| 15 | **Attached laminar:** still steady, with small eddies starting to form behind it |
| 30 | **Steady separation bubble:** two steady, counter-rotating eddies sit behind the object |
| 100 | **Kármán vortex street:** the wake turns unstable and sheds vortices from alternate sides |
| 1000 | **Turbulent wake:** stronger, sharper, less regular vortices |

Vortex shedding pushes an object from side to side. It is why wires hum in the wind, and why chimneys and bridges are
designed to resist it.

The three views show the same flow in different ways:

- **Vorticity** is how fast the fluid spins locally, $\omega = \partial v / \partial x - \partial u / \partial y$.
- **Speed** is how fast it moves. The dark region behind an object is the slow wake.
- **Dye** is carried along by the flow, like smoke in a wind tunnel.

### How it is computed

WakeSim uses the **lattice Boltzmann method**. Instead of solving the Navier-Stokes equations directly, it tracks how much
fluid in each grid cell is moving in each of nine directions (D2Q9). Every step has two parts:

1. **Stream:** each population moves to the neighbouring cell in its direction. At a solid cell it bounces back, which
   brings the fluid to rest at the surface.
2. **Collide:** the populations in each cell relax towards equilibrium, at a rate set by the viscosity.

At low speed, this reproduces nearly incompressible Navier-Stokes flow. Each cell only needs its neighbours, so it suits
GPUs well. A Smagorinsky model adds viscosity where the flow is strongly sheared, which keeps high-Re flows stable.

The simulation is 2D. Real wakes become three-dimensional at a Re of roughly 200, so treat the Re 1000 preset as an
idealised picture rather than a prediction.

## How it works

The app never talks to OpenGL compute or CUDA directly. It talks to one interface, `ISolver`, and either backend can sit
behind it.

```mermaid
flowchart TD
    input["Mouse and keyboard"] --> ui["Panel and canvas tools"]
    ui -->|actions| model["Model<br/>objects, settings, view"]
    model -->|changes| sync["SolverSync<br/>turns shapes into a grid mask"]
    sync -->|"reset, setMask, setParams"| solver{{"ISolver"}}
    solver --> gl["GlSolver<br/>OpenGL compute shaders"]
    solver --> cuda["CudaSolver<br/>CUDA kernels"]
    gl -->|publish| buffer[("Shared GPU buffer<br/>velocity, dye, object id")]
    cuda -->|"publish via interop"| buffer
    buffer --> renderer["FieldRenderer<br/>colours each pixel"]
    renderer --> screen["Window"]
    model -->|"outlines and panel"| screen
```

Each frame:

1. **Input:** the panel and canvas tools turn clicks and drags into actions on the model, which holds all app state.
2. **Sync:** `SolverSync` passes on only what changed. If an object moved, it redraws the mask that marks which cells are solid.
3. **Step:** the active solver advances the flow by the chosen number of steps, then publishes the result.
4. **Draw:** `FieldRenderer` colours the field for the current view, and the outlines and panel go on top.

The solver interface is small:

| Call | Purpose |
| --- | --- |
| `reset` | Allocate the grid and attach the output buffer |
| `setMask` | Mark which cells are solid |
| `setParams` | Set inflow speed and viscosity |
| `step` | Advance the flow by n steps |
| `publish` | Write velocity, dye and object ids to the output buffer |

Both backends write the same layout to the same OpenGL buffer, so the renderer doesn't know which one is running. The flow
data stays on the GPU throughout. Switching backend keeps your objects and restarts the flow. If CUDA fails, the app falls
back to OpenGL and shows why.

## Code layout

| Folder | Contents |
| --- | --- |
| `src/core` | Geometry, app state and tools; standard C++ only |
| `src/sim` | Solver interface, OpenGL and CUDA backends |
| `src/render` | Field renderer |
| `src/ui` | Panel, object list and overlay (Dear ImGui) |
| `src/shell` | Window, frame loop and GPU selection |
| `tests` | Core tests, plus physics and rendering tests on the GPU |

## Performance

Million lattice updates per second, Kármán preset, RTX 4060 Laptop:

| Grid | OpenGL | CUDA |
| --- | --- | --- |
| 910 x 512 | 2639 | 4121 |
| 1820 x 1024 | 2276 | 2913 |

## Run it

Download the zip from the Releases page, extract it and double-click `wakesim.exe`. It isn't code-signed, so SmartScreen may ask:
**More info > Run anyway**.

You need 64-bit Windows 10 or 11 and a GPU with OpenGL 4.5. The CUDA backend also needs a GTX 16 / RTX 20 series card or
newer with driver 580 or newer.

The flow starts calm and takes a minute or two to form a wake. Raise **Steps per frame** to about 40 to get there faster.

## Build from source

You need:

- Visual Studio 2022 or its Build Tools, with the C++ workload
- CMake 3.28 or newer, and Ninja (Visual Studio's CMake component includes both)
- CUDA Toolkit 13, unless you build with `nocuda`

```powershell
.\scripts\build.cmd Release            # build\Release\src\wakesim.exe
.\scripts\build.cmd Release nocuda     # build\Release-nocuda\src\wakesim.exe
```

The first build downloads GLFW, Dear ImGui and Catch2. Run the tests with `.\scripts\test.cmd Release` (add `nocuda` to
match the build). The full run takes several minutes and keeps the GPU busy.

## Troubleshooting

- **Needs OpenGL 4.5:** update your graphics driver. Remote Desktop and virtual machines often lack it.
- **CUDA is greyed out:** open the *Backend* list and hover over it for the reason.
- **Wrong GPU on a laptop:** pick another under *Simulation > GPU*. The app restarts, and Windows remembers the choice for
  this exe. *Auto* clears it. Nothing else is saved between runs.
- **Low frame rate:** lower *Steps per frame*, then *Resolution*.

## License

[MIT](LICENSE). Bundled components are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
