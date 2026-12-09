#!/usr/bin/env bash
# Build Outfit Cannon: SKSE DLL, Papyrus, ESP.
# Usage: build.sh [live|staging|package|test|esp|uninstall-staging|uninstall-live]
set -euo pipefail

ROOT="$(cd "$(dirname "$0")" && pwd)"
TARGET="${1:-live}"
if [[ -f "$ROOT/build.local.sh" ]]; then
  # shellcheck source=/dev/null
  source "$ROOT/build.local.sh"
fi
GAME="${SKYRIM_DIR:-/c/Program Files (x86)/Steam/steamapps/common/Skyrim Special Edition}"
DATA="$GAME/Data"
STAGING="${VORTEX_STAGING:-$(cygpath -u "$APPDATA")/Vortex/skyrimse/mods/Outfit Cannon}"
DIST="$ROOT/dist"
if [[ -z "${VCPKG_ROOT:-}" ]] && command -v vcpkg > /dev/null; then
  VCPKG_ROOT="$(dirname "$(command -v vcpkg)")"
fi
export VCPKG_ROOT="${VCPKG_ROOT:-}"

case "$TARGET" in
  uninstall-live)
    rm -f "$DATA/SKSE/Plugins/OutfitCannon.dll" "$DATA/SKSE/Plugins/OutfitCannon.pdb" \
      "$DATA/OutfitCannon.esp" "$DATA/Seq/OutfitCannon.seq" \
      "$DATA/Scripts/OutfitCannon.pex" "$DATA/Scripts/oc_"*.pex
    rm -f "$DATA/Scripts/Source/OutfitCannon.psc" "$DATA/Scripts/Source/oc_"*.psc
    rm -f "$DATA/Interface/OutfitCannon/paperdoll.png"
    rmdir "$DATA/Interface/OutfitCannon" 2>/dev/null || true
    echo "Removed Outfit Cannon from $DATA (settings/presets kept)"
    exit 0
    ;;
  uninstall-staging)
    if [[ -d "$STAGING" ]]; then
      rm -rf "$STAGING"
      echo "Removed $STAGING"
    else
      echo "Nothing staged at $STAGING"
    fi
    exit 0
    ;;
  staging|live|package|test|esp) ;;
  *)
    echo "Unknown target '$TARGET'" >&2
    exit 1
    ;;
esac

VERSION="$(tr -d '[:space:]' < "$ROOT/VERSION")"
LIVE_DLL="$DATA/SKSE/Plugins/OutfitCannon.dll"

skyrim_holds_dll() {
  if MSYS_NO_PATHCONV=1 tasklist.exe /FI "IMAGENAME eq SkyrimSE.exe" /NH 2> /dev/null | grep -qi "SkyrimSE.exe"; then
    return 0
  fi
  [[ -f "$LIVE_DLL" ]] && ! (: >> "$LIVE_DLL") 2> /dev/null
}
QUIT_MSG="Skyrim is running and has OutfitCannon.dll locked. Quit Skyrim to desktop, then rerun."

build_esp() {
  mkdir -p "$DIST"
  (
    cd "$ROOT/Tools/PluginGen/PluginGen"
    export MSYS_NO_PATHCONV=1
    dotnet run -c Release -- "$(cygpath -w "$DIST/OutfitCannon.esp")"
  )
}

if [[ "$TARGET" == "esp" ]]; then
  build_esp
  exit 0
fi

if [[ "$TARGET" == "live" ]] && skyrim_holds_dll; then
  echo "$QUIT_MSG" >&2
  exit 2
fi

if [[ ! -x "$VCPKG_ROOT/vcpkg.exe" ]]; then
  echo "vcpkg not found. Set VCPKG_ROOT in build.local.sh" >&2
  exit 1
fi

tool_dir() { dirname "$(cygpath -u "$("$VCPKG_ROOT/vcpkg.exe" fetch "$1" 2>/dev/null | tail -1)")"; }
command -v cmake > /dev/null || PATH="$(tool_dir cmake):$PATH"
command -v ninja > /dev/null || PATH="$(tool_dir ninja):$PATH"
export PATH

export MSYS_NO_PATHCONV=1
MSVC="$ROOT/tools/msvc.cmd"
cd "$ROOT"
"$MSVC" cmake --preset release
"$MSVC" cmake --build --preset release
"$MSVC" ctest --preset release --output-on-failure
unset MSYS_NO_PATHCONV

if [[ "$TARGET" == "test" ]]; then
  echo "Built and tested $VERSION"
  exit 0
fi

BUILD="$ROOT/build/release"
rm -rf "$DIST"
mkdir -p "$DIST/SKSE/Plugins" "$DIST/Scripts/Source" "$DIST/Seq" "$DIST/Interface/OutfitCannon"
cp -f "$BUILD/OutfitCannon.dll" "$DIST/SKSE/Plugins/"
cp -f "$BUILD/OutfitCannon.pdb" "$DIST/SKSE/Plugins/" 2>/dev/null || true
cp -f "$ROOT/data/Interface/OutfitCannon/paperdoll.png" "$DIST/Interface/OutfitCannon/"

build_esp

COMPILER="$(cygpath -w "${PAPYRUS_COMPILER:-$DATA/Nemesis_Engine/Papyrus Compiler/PapyrusCompiler.exe}")"
FLAGS=""
for flg in "$DATA/Source/Scripts/TESV_Papyrus_Flags.flg" "$DATA/Scripts/Source/TESV_Papyrus_Flags.flg"; do
  if [[ -f "$flg" ]]; then
    FLAGS="$(cygpath -w "$flg")"
    break
  fi
done
if [[ -z "$FLAGS" ]]; then
  echo "TESV_Papyrus_Flags.flg not found" >&2
  exit 1
fi

INC="$(cygpath -w "$ROOT/Scripts/Source");$(cygpath -w "$ROOT/Scripts/CompileStubs")"
OUT="$(cygpath -w "$DIST/Scripts")"
export MSYS_NO_PATHCONV=1
for script in OutfitCannon oc_MainQuest oc_PlayerAlias oc_OpenEffect oc_VacuumEffect oc_CannonEffect oc_MCM; do
  "$COMPILER" "$script.psc" -f="$FLAGS" -i="$INC" -o="$OUT" -op
done
unset MSYS_NO_PATHCONV

for script in OutfitCannon oc_MainQuest oc_PlayerAlias oc_OpenEffect oc_VacuumEffect oc_CannonEffect oc_MCM; do
  if [[ ! -f "$DIST/Scripts/$script.pex" ]]; then
    echo "Missing $script.pex" >&2
    exit 1
  fi
  cp -f "$ROOT/Scripts/Source/$script.psc" "$DIST/Scripts/Source/"
done

# Refuse shipped stubs
while IFS= read -r -d '' file; do
  base="$(basename "$file")"
  case "$base" in
    OutfitCannon.pex|oc_MainQuest.pex|oc_PlayerAlias.pex|oc_OpenEffect.pex|oc_VacuumEffect.pex|oc_CannonEffect.pex|oc_MCM.pex) ;;
    OutfitCannon.psc|oc_MainQuest.psc|oc_PlayerAlias.psc|oc_OpenEffect.psc|oc_VacuumEffect.psc|oc_CannonEffect.psc|oc_MCM.psc) ;;
    OutfitCannon.dll|OutfitCannon.pdb|OutfitCannon.esp|OutfitCannon.seq|paperdoll.png) ;;
    *)
      if [[ "$file" == *"/Scripts/"* && "$file" == *.pex ]]; then
        echo "Unexpected pex $file" >&2
        exit 1
      fi
      ;;
  esac
done < <(find "$DIST" -type f -print0)

deploy_tree() {
  local dest="$1"
  mkdir -p "$dest/SKSE/Plugins" "$dest/Seq" "$dest/Scripts/Source" "$dest/Interface/OutfitCannon"
  cp -f "$DIST/SKSE/Plugins/OutfitCannon.dll" "$dest/SKSE/Plugins/"
  cp -f "$DIST/SKSE/Plugins/OutfitCannon.pdb" "$dest/SKSE/Plugins/" 2>/dev/null || true
  cp -f "$DIST/OutfitCannon.esp" "$dest/"
  cp -f "$DIST/Seq/OutfitCannon.seq" "$dest/Seq/"
  cp -f "$DIST/Scripts/"*.pex "$dest/Scripts/"
  cp -f "$DIST/Scripts/Source/"*.psc "$dest/Scripts/Source/"
  cp -f "$DIST/Interface/OutfitCannon/paperdoll.png" "$dest/Interface/OutfitCannon/"
}

case "$TARGET" in
  staging)
    deploy_tree "$STAGING"
    if [[ ! -f "$STAGING/meta.ini" ]]; then
      cat > "$STAGING/meta.ini" << EOF
[General]
gameName=SkyrimSE
modid=0
version=$VERSION
installationFile=Outfit Cannon
repository=local
EOF
    else
      sed -i "s/^version=.*/version=$VERSION/" "$STAGING/meta.ini"
    fi
    echo "Staged $VERSION at $STAGING"
    ;;
  live)
    if ! deploy_tree "$DATA"; then
      echo "$QUIT_MSG" >&2
      exit 2
    fi
    echo "Copied $VERSION into $DATA — restart Skyrim"
    ;;
  package)
    PACKAGE="$DIST/package"
    ZIP="$DIST/OutfitCannon-$VERSION.zip"
    rm -rf "$PACKAGE" "$ZIP"
    deploy_tree "$PACKAGE"
    mkdir -p "$PACKAGE/SKSE/Plugins/OutfitCannon"
    cp -f "$ROOT/README.md" "$PACKAGE/SKSE/Plugins/OutfitCannon/README.md"
    "$(cygpath -u "$SYSTEMROOT")/System32/tar.exe" -a -cf "$(cygpath -w "$ZIP")" -C "$(cygpath -w "$PACKAGE")" SKSE Scripts Seq Interface OutfitCannon.esp
    echo "Packaged $ZIP"
    ;;
esac
