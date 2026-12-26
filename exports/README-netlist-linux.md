# Netlist Linux patch for Blender 5.2.6

This export contains only Netlist source-code and UI integration changes from NL0789/netlist-sim.

- Source fork base snapshot: f16695fb2364a446036a6f91502e37bfd030bdc5
- Source fork target: ad7763eda1914e1f9372677e6b9d9155a79b3207
- Official reference branch: blender-v5.2-release
- Official reference commit checked: 7ff2de0bb2c1752308c125a2c78ef6bd20d8156f
- Files included: 41
- Insertions: 3567
- Deletions: 164

The patch includes changes under `source/` and `scripts/startup/bl_ui/`.
It deliberately excludes personal portable configuration, LFS .blend files,
Windows build workflows, Windows libraries, temporary scripts, and the local
CMake guard around the omitted tests directory.

## Apply

On a clean Blender 5.2.6 source checkout:

```sh
git switch blender-v5.2-release
git switch -c netlist-linux-test
git apply --check netlist-linux.patch
git apply netlist-linux.patch
make update
make
```

The `git apply --check` command is the final compatibility check against the
friend's exact checkout. This export has not itself been compiled on Linux.
