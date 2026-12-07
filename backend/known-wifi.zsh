# Ask CoreWLAN in the signed-in user's context, never execute the app as root.
# The helper returns one fixed-length digest, never shell code or the raw SSID.
known_wifi_key() {
  local app='/Users/sampleuser/Projects/NetSwitch/网络分流开关.app/Contents/MacOS/NetworkSwitch' result
  [[ -x "$app" ]] || return 1
  if (( EUID == 0 )); then
    [[ "$(stat -f %u /dev/console)" == 501 ]] || return 1
    result=$(/usr/bin/sudo -n -u '#501' -H -- "$app" --wifi-key 2>/dev/null) || return 1
  elif (( EUID == 501 )); then
    result=$("$app" --wifi-key 2>/dev/null) || return 1
  else
    return 1
  fi
  [[ "$result" =~ '^[a-f0-9]{64}$' ]] && print -r -- "$result"
}
# Match explicit Wi-Fi profile keys and known SSIDs independently.
routing_identity() {
  local legacy named
  legacy=$(wifi_identity routing) || return 1
  named=$(known_wifi_key) || named=''
  if [[ -n "$named" ]]; then print -r -- "${legacy%% *}+$named ${legacy##* }"
  else print -r -- "$legacy"; fi
}
