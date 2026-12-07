# Distinct inventory for bound private servers. Never adopt another app's path.
sync_shares() {
  local ledger="$state.smb" row key dev name auto period ip volume identity gw prior addr hop intf
  local -a entries
  local -A target actual owned
  if [[ -e "$profiles" || -L "$profiles" ]]; then
    read_profiles "$profiles" || entries=()
    for row in "${entries[@]}"; do
      read -r key dev name auto period ip volume <<< "$row"
      identity=$(share_identity "$dev" "$key") || continue
      [[ "${identity%% *}" == "$key" ]] || continue
      gw=${identity##* }
      [[ "$gw" != "$ip" ]] || continue
      # One IP cannot be pinned to two paths. Leave ambiguous matches alone.
      if [[ -n "${target[$ip]-}" ]]; then target[$ip]=ambiguous
      else target[$ip]="$gw $dev"; fi
    done
  fi
  if [[ -e "$ledger" ]]; then
    [[ -f "$ledger" && ! -L "$ledger" && "$(stat -f %u "$ledger")" == 0 ]] || return 1
    while read -r ip gw dev; do
      private_ip "$ip" && [[ "$dev" =~ '^en[0-9]{1,4}$' && "$gw" == <1-223>.<0-255>.<0-255>.<0-255> ]] || return 1
      owned[$ip]="$gw $dev"
    done < "$ledger"
  fi
  (( ${#target} || ${#owned} )) || return 0
  local table
  table=$(netstat -rn -f inet) || return 1
  while read -r addr hop intf; do
    [[ -n "$addr" ]] && actual[$addr]="$hop $intf"
  done < <(print -r -- "$table" | awk '$3~/H/ && $3~/S/ && $3!~/I/ && $4~/^en[0-9]+$/ {print $1,$2,$4}')
  for ip in "${(@k)owned}"; do
    prior=$owned[$ip]
    if [[ "${actual[$ip]-}" == "$prior" ]]; then
      [[ "${target[$ip]-}" != "$prior" ]] || continue
      route -n delete -host "$ip" "${prior%% *}" -ifp "${prior##* }" >/dev/null 2>&1 || continue
      unset "actual[$ip]"
    fi
    unset "owned[$ip]"
  done
  for ip in "${(@k)target}"; do
    [[ "$target[$ip]" != ambiguous && -z "${actual[$ip]-}" ]] || continue
    read -r gw dev <<< "$target[$ip]"
    share_path "$ip" "$dev" "$gw" && continue
    route -n add -host "$ip" "$gw" -ifp "$dev" >/dev/null 2>&1 && owned[$ip]="$gw $dev"
  done
  {
    for ip in "${(@k)owned}"; do print -r -- "$ip $owned[$ip]"; done
  } > "$ledger.new" && mv -f "$ledger.new" "$ledger"
}
