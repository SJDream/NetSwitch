# Callers provide local associative arrays owned, hops and installed.
# Never infer ownership of an old record that has no next hop.
read_owned() {
  local file=$1 addr stamp gw device extra
  [[ -e "$file" ]] || return 0
  [[ -f "$file" && ! -L "$file" && "$(stat -f %u "$file")" == 0 ]] || return 1
  while read -r addr stamp gw device extra; do
    [[ -n "$gw" ]] || continue
    [[ "$stamp" == <-> && -z "$extra" && "$gw" == <1-223>.<0-255>.<0-255>.<0-255> ]] &&
      valid_ip_rule "$addr" || return 1
    # Only old Wi-Fi ledgers omitted the interface.
    [[ -n "$device" ]] || device=en0
    [[ "$device" == en<-> && ${#device} -le 15 ]] || return 1
    owned[$addr]=$stamp
    hops[$addr]="$gw $device"
  done < "$file"
}

live_inventory() {
  local table addr gw device
  table=$(netstat -rn -f inet) || return 1
  installed=()
  connected=()
  # Darwin abbreviates IPv4 networks (e.g. 10, 192.168/16, 192.168.50).
  # Never take ownership of connected, scoped or non-static networks.
  while read -r addr gw device; do
    if [[ "$gw" == direct ]]; then connected+=("$addr")
    elif [[ -n "$addr" && -n "$gw" ]]; then installed[$addr]="$gw $device"; fi
  done < <(print -r -- "$table" | awk '
    $3~/H/ {
      if ($3~/S/ && $3!~/I/ && $4~/^en[0-9]+$/) print $1,$2,$4
      next
    }
    $1~/^[0-9.]+(\/[0-9]+)?$/ {
      split($1,p,"/"); n=split(p[1],a,".")
      bits=(p[2]=="" ? 8*n : p[2]+0)
      if (bits<1 || bits>31 || n>4) next
      dest=sprintf("%d.%d.%d.%d/%d",a[1],a[2],a[3],a[4],bits)
      if ($2~/^link#/ && $4~/^en[0-9]+$/) print dest,"direct"
      else if ($3~/G/ && $3~/S/ && $3!~/I/ && $4~/^en[0-9]+$/) print dest,$2,$4
    }')
  return 0
}

policy_route() {
  local kind=-host
  [[ "$2" != */* ]] || kind=-net
  route -n "$1" "$kind" "$2" "$3" "${@:4}" >/dev/null 2>&1
}
