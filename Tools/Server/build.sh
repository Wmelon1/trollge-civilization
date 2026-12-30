#!/bin/bash
# Builds and packs the dedicated server on Linux.
#   build.sh <folder of the engine's source> <folder of the game> <where the finished server goes>
# The game's files must have been prepared on the Windows PC and lie in <game>/Saved/Cooked/LinuxServer (see Docs/SERVER.md).
set -e
UE=${1:?engine folder}; GAME=${2:?game folder}; OUT=${3:?target folder}
JOBS=${JOBS:-$(nproc)}                     # JOBS=8 build.sh ... leaves the rest of the machine alone
P="$GAME/TrollgeCivilization.uproject"
"$UE/Engine/Build/BatchFiles/RunUBT.sh" -Target="UnrealPak Linux Development" -Target="TrollgeCivilizationServer Linux Shipping -Project=$P" -MaxParallelActions=$JOBS -NoUBA -Progress
"$UE/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$P" -noP4 -utf8output -unattended -server -noclient -serverplatform=Linux -serverconfig=Shipping -skipbuild -nocompileeditor -skipbuildeditor -skipcook -stage -pak -iostore -compressed -archive -archivedirectory="$OUT.new"
# the running server keeps its files until the new ones are complete
rm -rf "$OUT.old"; [ -d "$OUT" ] && mv "$OUT" "$OUT.old"
mv "$OUT.new/LinuxServer" "$OUT"; rmdir "$OUT.new"
echo "Finished: $OUT"
