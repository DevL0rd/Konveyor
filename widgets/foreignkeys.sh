#!/usr/bin/env bash

kglobalaccel() {
    busctl --user call org.kde.kglobalaccel /kglobalaccel org.kde.KGlobalAccel "$@"
}

release_foreign_keys() {
    local state="$1" taken="$2" reply codes kept=() code
    shift 2
    reply=$(kglobalaccel shortcut as 4 "$@")
    mkdir -p "$(dirname "$state")"
    printf '%s\n' "$reply" >"$state"
    read -r -a codes <<<"${reply#ai }"
    for code in "${codes[@]:1}"; do
        [[ " $taken " == *" $code "* ]] || kept+=("$code")
    done
    kglobalaccel setForeignShortcut asai 4 "$@" "${#kept[@]}" "${kept[@]}" >/dev/null
}

give_back_foreign_keys() {
    local state="$1" codes
    shift
    [[ -f $state ]] || return 0
    read -r -a codes <<<"$(sed 's/^ai //' "$state")"
    kglobalaccel setForeignShortcut asai 4 "$@" "${codes[@]}" >/dev/null 2>&1 || true
    rm -f "${state:?}"
}
