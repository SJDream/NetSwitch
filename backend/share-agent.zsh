# An observed disconnect releases the pause. Dark wakes and locked sessions
# do not change any state, including the user's decision to eject a volume.
check_share() {
  local key dev name auto period ip volume marker lock share_fd identity
  local stamp=0 phase=new attempts=0 last=0 now=$EPOCHSECONDS result
  read -r key dev name auto period ip volume <<< "$1"
  share_session && lock_share || return
  if [[ "$auto" != 1 ]]; then
    [[ ! -f "$marker" ]] || /bin/unlink "$marker"
    return
  fi
  [[ ! -f "$marker" ]] || read -r stamp phase attempts last < "$marker"
  [[ "$stamp" == <-> && "$phase" != new ]] && (( now >= stamp && now-stamp < period )) && return
  identity=$(share_identity "$dev" "$key")
  if [[ "${identity%% *}" != "$key" ]]; then
    [[ ! -f "$marker" ]] || /bin/unlink "$marker"
    return
  fi
  if [[ "$phase" == mounted || -n "$(volume_path "$ip" "$volume")" ]]; then
    save_share_state mounted
    return
  fi
  case "$phase" in
    auth|paused|cancelled) save_share_state "$phase"; return ;;
    settling) (( now >= last && now-last >= 15 )) || return ;;
    failed)
      [[ "$attempts" == [12] && "$last" == <-> ]] || return
      if (( now >= last && now-last < 600 )); then
        save_share_state failed "$attempts" "$last"
        return
      fi ;;
    *) save_share_state settling 0 "$now"; return ;;
  esac
  share_path "$ip" "$dev" "${identity##* }" || return
  /usr/bin/nc -G 3 -w 2 "$ip" 445 </dev/null >/dev/null 2>&1 || return
  [[ "$(share_identity "$dev" "$key")" == "$identity" ]] && share_path "$ip" "$dev" "${identity##* }" || return
  # A crash must fail closed. The OS releases the lock even on abrupt exit.
  save_share_state paused || return
  mount_client --mount-silent "$key" "$ip" "$volume"
  result=$?
  case $result in
    0) save_share_state mounted ;;
    2) save_share_state auth ;;
    3) save_share_state cancelled ;;
    4) save_share_state settling 0 "$EPOCHSECONDS" ;;
    *) if (( ++attempts >= 3 )); then save_share_state paused
       else save_share_state failed "$attempts" "$EPOCHSECONDS"; fi ;;
  esac
}
run_shares() {
  (( EUID == 501 )) && [[ "$(stat -f %u /dev/console)" == 501 ]] || return 1
  local -a entries
  local row
  read_profiles "$profiles" || return 1
  mount_client --share-session || return 0
  for row in "${entries[@]}"; do
    ( check_share "$row" )
  done
  return 0
}
run_shares
