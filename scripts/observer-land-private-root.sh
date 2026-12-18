#!/usr/bin/env bash

# Source-only admission helpers for the LAND runner's persistent private
# roots and role lock.  Callers still hold directory descriptors and compare
# these identities again after every pathname mutation.

observer_land_private_root_identity()
{
    stat -Lc '%d:%i:%f:%u:%a' -- "$1" 2>/dev/null || true
}

observer_land_private_root_is_safe()
{
    local root_path="$1" root_identity="$2" expected_uid="$3"
    local root_device root_inode root_type root_uid root_mode
    [[ -n "$root_identity" ]] || return 1
    IFS=: read -r root_device root_inode root_type root_uid root_mode <<<"$root_identity"
    [[ -d "$root_path" && ! -L "$root_path" &&
        "$(realpath -e -- "$root_path" 2>/dev/null || true)" == "$root_path" &&
        "$root_uid" == "$expected_uid" && "$root_mode" =~ ^[0-7]+$ &&
        $((8#$root_mode & 18)) == 0 ]]
}

observer_land_lock_is_safe()
{
    local lock_path="$1" expected_uid="$2" lock_identity
    [[ ! -L "$lock_path" && ( ! -e "$lock_path" || -f "$lock_path" ) ]] || return 1
    [[ -e "$lock_path" ]] || return 0
    lock_identity="$(observer_land_private_root_identity "$lock_path")"
    local lock_device lock_inode lock_type lock_uid lock_mode
    IFS=: read -r lock_device lock_inode lock_type lock_uid lock_mode <<<"$lock_identity"
    [[ "$lock_uid" == "$expected_uid" && "$lock_mode" =~ ^[0-7]+$ &&
        $((8#$lock_mode & 18)) == 0 ]]
}
