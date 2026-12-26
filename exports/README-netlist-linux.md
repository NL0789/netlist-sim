# Netlist Linux patch for Blender 5.2.6

This export contains only Netlist source-code and UI integration changes from NL0789/netlist-sim.

- Source fork base snapshot: f16695fb2364a446036a6f91502e37bfd030bdc5
- Source fork target: ad7763eda1914e1f9372677e6b9d9155a79b3207
- Official reference branch: blender-v5.2-release
- Official reference commit checked: 7ff2de0bb2c1752308c125a2c78ef6bd20d8156f
- Files included: 41 (15 new files and 26 modifications)
- Insertions: 3567
- Deletions: 164

The 26 modified files were checked against the official reference tree and
their base blob contents match exactly. The 15 new Netlist files are additions.
The patch includes changes under `source/` and `scripts/startup/bl_ui/`.

It deliberately excludes personal portable configuration, LFS .blend files,
Windows build workflows, Windows libraries, temporary scripts, the Linux CI
Dockerfile, and the local CMake guard around the omitted tests directory.

## Download

```sh
curl -L \
  https://raw.githubusercontent.com/NL0789/netlist-sim/export/netlist-linux-v5.2.6/exports/netlist-linux.patch \
  -o netlist-linux.patch
```

## Apply and build

On a clean Blender 5.2.6 source checkout:

```sh
git switch blender-v5.2-release
git switch -c netlist-linux-test
git apply --check netlist-linux.patch
git apply netlist-linux.patch
make update
make
```

The `git apply --check` command should be run on the friend's exact checkout
before applying. This export has not itself been compiled on Linux.
