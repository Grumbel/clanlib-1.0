#!/usr/bin/env bash
# clanlib-examples — interactive launcher for ClanLib example programs
set -euo pipefail

BIN_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# Collect installed example binaries (exclude this launcher)
mapfile -t EXAMPLES < <(
  find "$BIN_DIR" -maxdepth 1 \( -type f -o -type l \) -executable -name 'clanlib-*' ! -name 'clanlib-examples' \
    | xargs -r -n1 basename \
    | sort
)

if [ ${#EXAMPLES[@]} -eq 0 ]; then
  echo "No ClanLib examples found in $BIN_DIR" >&2
  exit 1
fi

usage() {
  cat <<EOF
clanlib-examples — run ClanLib 1.0 example programs

Usage:
  clanlib-examples              Interactive menu
  clanlib-examples <name|num>   Run example by name or menu number
  clanlib-examples -l|--list    List available examples
  clanlib-examples -h|--help    Show this help

Examples:
  clanlib-examples basic2d
  clanlib-examples clanlib-glcube
  clanlib-examples 3
EOF
}

list_examples() {
  local i=1
  for ex in "${EXAMPLES[@]}"; do
    local short="${ex#clanlib-}"
    printf "  %3d) %-24s (%s)\n" "$i" "$short" "$ex"
    i=$((i + 1))
  done
}

resolve_example() {
  local arg="$1"
  # numeric index
  if [[ "$arg" =~ ^[0-9]+$ ]]; then
    local idx=$((arg))
    if [ "$idx" -ge 1 ] && [ "$idx" -le ${#EXAMPLES[@]} ]; then
      echo "${EXAMPLES[$((idx - 1))]}"
      return 0
    fi
    echo "Invalid number: $arg (1-${#EXAMPLES[@]})" >&2
    return 1
  fi
  # exact binary name
  for ex in "${EXAMPLES[@]}"; do
    if [ "$ex" = "$arg" ]; then
      echo "$ex"
      return 0
    fi
  done
  # short name without clanlib- prefix
  local short="${arg#clanlib-}"
  for ex in "${EXAMPLES[@]}"; do
    if [ "${ex#clanlib-}" = "$short" ]; then
      echo "$ex"
      return 0
    fi
  done
  echo "Unknown example: $arg (try --list)" >&2
  return 1
}

run_example() {
  local ex="$1"
  shift || true
  echo "Running $ex ..."
  echo "----------------------------------------"
  exec "$BIN_DIR/$ex" "$@"
}

# --- CLI ---
if [ $# -gt 0 ]; then
  case "$1" in
    -h|--help)
      usage
      exit 0
      ;;
    -l|--list)
      echo "Available ClanLib examples (${#EXAMPLES[@]}):"
      list_examples
      exit 0
      ;;
    -*)
      echo "Unknown option: $1" >&2
      usage >&2
      exit 1
      ;;
    *)
      ex=$(resolve_example "$1") || exit 1
      shift
      run_example "$ex" "$@"
      ;;
  esac
fi

# --- Interactive menu ---
while true; do
  echo ""
  echo "========================================"
  echo "  ClanLib 1.0 Examples"
  echo "========================================"
  list_examples
  echo "    q) quit"
  echo "----------------------------------------"
  read -r -p "Select example [number or name]: " choice
  choice="${choice:-}"
  case "$choice" in
    "" )
      continue
      ;;
    q|Q|quit|exit )
      echo "Bye."
      exit 0
      ;;
    * )
      if ex=$(resolve_example "$choice" 2>/dev/null); then
        # Run in subshell-ish: don't exec so menu returns after exit
        echo "Running $ex ..."
        echo "----------------------------------------"
        "$BIN_DIR/$ex" || true
        echo "----------------------------------------"
        echo "(example exited — press Enter to return to menu)"
        read -r _
      else
        echo "Invalid selection: $choice"
      fi
      ;;
  esac
done
