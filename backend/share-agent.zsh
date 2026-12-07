# Executed as the signed-in user. Never open Finder URLs from the system job.
run_shares() {
  (( EUID == 501 )) && [[ "$(stat -f %u /dev/console)" == 501 ]] || return 1
  local cache boot key dev name auto period ip volume identity marker stamp last row now=$EPOCHSECONDS
  local -a entries
  read_profiles "$profiles" || return 1
  cache=$(getconf DARWIN_USER_TEMP_DIR) || return 1
  boot=$(sysctl -n kern.bootsessionuuid) || return 1
  [[ -d "$cache" && -n "$boot" ]] || return 1
  for row in "${entries[@]}"; do
    read -r key dev name auto period ip volume <<< "$row"
    marker="${cache}local.netswitch.$boot.$key.$ip.$volume"
    stamp=0 last=0
    [[ ! -f "$marker" ]] || read -r stamp last < "$marker"
    if [[ "$auto" != 1 ]]; then
      [[ ! -f "$marker" ]] || /bin/unlink "$marker"
      continue
    fi
    [[ "$stamp" != <-> ]] || (( now < stamp || now-stamp >= period )) || continue
    identity=$(share_identity "$dev" "$key")
    if [[ "${identity%% *}" != "$key" ]]; then
      [[ ! -f "$marker" ]] || /bin/unlink "$marker"
      continue
    fi
    if [[ "$last" == mounted || -n "$(volume_path "$ip" "$volume")" ]]; then
      [[ "$last" == mounted ]] || print -r -- "$now mounted" > "$marker"
      continue
    fi
    [[ "$last" == <-> ]] || last=0
    print -r -- "$now $last" > "$marker"
    (( now < last || now-last >= 600 )) || continue
    share_path "$ip" "$dev" "${identity##* }" || continue
    /usr/bin/nc -G 3 -w 2 "$ip" 445 </dev/null >/dev/null 2>&1 || continue
    [[ "$(share_identity "$dev" "$key")" == "$identity" ]] && share_path "$ip" "$dev" "${identity##* }" || continue
    print -r -- "$now $now" > "$marker"
    /usr/bin/open -g "smb://$ip/$volume"
  done
  return 0
}
run_shares
