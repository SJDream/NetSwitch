# Both the panel and login job hold the same per-destination lock while NetFS
# owns a request. State belongs to the network binding, like manual ejection.
mount_client() {
  local app='/Users/sampleuser/Projects/NetSwitch/网络分流开关.app/Contents/MacOS/NetworkSwitch'
  [[ -x "$app" ]] || return 1
  "$app" "$@"
}
share_session() {
  local cache boot
  cache=$(getconf DARWIN_USER_TEMP_DIR) || return 1
  boot=$(sysctl -n kern.bootsessionuuid) || return 1
  [[ -d "$cache" && -n "$boot" && "$key" =~ '^[a-f0-9]{64}$' ]] || return 1
  marker="${cache}local.netswitch.$boot.$key.$ip.$volume"
  lock="${cache}local.netswitch.$boot.$ip.${volume:l}.lock"
}
lock_share() {
  zmodload zsh/system && : >> "$lock" && zsystem flock -t 0 -f share_fd "$lock"
}
save_share_state() {
  local tmp
  tmp=$(mktemp "$marker.XXXXXXXX") || return 1
  print -r -- "$EPOCHSECONDS $1 ${2:-0} ${3:-0}" > "$tmp" && mv -f "$tmp" "$marker"
}
