printf '\n--- Nodes CMake integration ---\n'
sed -n '35,150p' source/blender/nodes/CMakeLists.txt

printf '\n--- RNA node tree registration calls ---\n'
grep -n -A45 '^void RNA_def_nodetree' \
  source/blender/makesrna/intern/rna_nodetree.cc
