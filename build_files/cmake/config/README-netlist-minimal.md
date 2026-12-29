# Netlist-minimal Blender build

This profile is intended for a Blender build used mainly for Netlist node graphs.

## Build on Linux

From the repository root:

```bash
make netlist ninja
```

The build uses a separate directory, `../build_linux_netlist`, so it does not overwrite a normal Blender build. Omit `ninja` to use the default Makefiles generator.

## Included UI

The minimal editor configuration registers:

- Node Editor (including the Netlist tree)
- Text Editor (for editing and running Python scripts)
- File Browser (for opening and saving `.blend` files)
- Outliner
- Top Bar (application menus and file operations)

Other editor modules are excluded from the build. The standard Blender Lite options also disable optional systems such as Cycles, audio, USD/Hydra, Alembic, Freestyle, fluid/ocean simulation, XR, and the optional 3D file-format importers.

In addition, the `WITH_NETLIST_MINIMAL` CMake path excludes the Composite, Function, Shader and Texture node libraries and registers only Netlist plus Blender's generic node types. This removes roughly 274 node-family source files from those four CMake targets; Unity-build batching means this does not translate one-for-one into Ninja compile jobs. Geometry node support sources and the Geometry node library remain compiled because Blender's shared node-editor and node-tree update code still references them, but Geometry node types are not registered in the minimal UI. The shared Blender core (including much of `blenkernel`, dependency graph, rendering, compositing runtime, sequencer, geometry, GPU, DNA and RNA) is still present, so the total build can remain large.

The minimal install copies a curated Python startup set for the retained UI: File Browser, Node Editor, Outliner, Text Editor, Top Bar, the Netlist node menus, and the helper modules those areas import. Its startup operator package is limited to file, node and window-manager operators. The shared Geometry Nodes operator module is removed. Editor-specific Python modules for omitted spaces are not copied. A reduced set of `scripts/modules` helpers and Python text templates remains for the Text Editor, file handling, Blender's embedded Python runtime, and Node Wrangler. Console, asset-library remote browsing, Geometry-specific, Grease Pencil, and unrelated editor helper modules are pruned. Only Node Wrangler is copied under `scripts/addons_core`; other bundled add-ons and presets are omitted. Studio Lights and Geometry-node icon payloads are omitted from the minimal install. The fork source tree removes the Studio Light image/shader assets and the bundled brush and node asset libraries, which are unrelated to the retained Netlist editor workflow. Fonts and color-management data remain as shared UI/runtime resources.

## Enable Node Wrangler

Node Wrangler is included but is not automatically enabled. Since the Python Console and Preferences editor are omitted, enable it once from a terminal after building:

```bash
../build_linux_netlist/bin/blender --background --python-expr "import bpy, addon_utils; addon_utils.enable('node_wrangler', default_set=True, persistent=True); bpy.ops.wm.save_userpref()"
```

The enabled state is saved in the user preferences.

## Deliberate compatibility limits

This is an editor-focused build, not a replacement file format. Blender's shared DNA/RNA, node infrastructure, window manager, file loader/saver, and core data-block code remain because the retained editors and existing `.blend` files depend on them.

The Sequencer editor library is excluded from the minimal build and its area is not registered. A smaller part of Blender's shared sequencer data/runtime library remains because the file format and shared node/screen context code still reference sequence data. The named workspaces (Layout, Modeling, Scripting, etc.) are saved UI layouts in `startup.blend`, not separate CMake targets; the editor code they use is what this profile excludes. The factory `release/datafiles/startup.blend` is still compiled into the application as an embedded resource by `source/blender/editors/datafiles/CMakeLists.txt`; its workspace/layout records therefore remain in the binary. This branch has not replaced that embedded file with a Netlist-only startup layout, so the build is not yet a completely workspace-data-stripped product.

Files that rely on omitted editor areas (for example the 3D View, Properties, Image Editor, or Graph Editor) are outside this build's supported workflow. This fork is intentionally source-pruned and does not support a full Blender editor build. `WITH_NETLIST_MINIMAL` defaults to `ON`; CMake stops with an explicit error if it is disabled. The original upstream repository and its `main` branch are not modified.

The fork's source tree also removes the Console, Status Bar, legacy Script, and Sequencer editor implementations and their dedicated Python UI/operator modules. Their registrations and CMake links are removed from the remaining build graph; shared sequencer data/runtime code is retained only where Blender's core still depends on it.
