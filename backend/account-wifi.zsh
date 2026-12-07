# The signed-in user maintains this pointer when the app moves. Drop privileges
# before opening it. No user-supplied executable or shell text runs as root.
known_wifi_key() {
  local pointer=@HOME@'/Library/Application Support/NetSwitchSupport/reader'
  local result
  local -a run
  if (( EUID == 0 )); then
    [[ "$(stat -f %u /dev/console)" == @UID@ ]] || return 1
    run=(/usr/bin/sudo -n -u '#@UID@' -H --)
  elif (( EUID != @UID@ )); then
    return 1
  fi
  result=$("${run[@]}" /bin/zsh -fc '
    IFS= read -r app < "$1" || exit 1
    [[ "$app" == /*.app/Contents/MacOS/NetworkSwitch && -x "$app" ]] || exit 1
    exec "$app" --wifi-key
  ' reader "$pointer" 2>/dev/null) || return 1
  [[ "$result" =~ '^[a-f0-9]{64}$' ]] && print -r -- "$result"
}
