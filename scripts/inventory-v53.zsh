# Callers provide local associative arrays owned, hops and installed.
# Never infer ownership of an old record that has no next hop.
read_owned() {
  local file=$1 addr stamp gw extra
  [[ -e "$file" ]] || return 0
  [[ -f "$file" && ! -L "$file" && "$(stat -f %u "$file")" == 0 ]] || return 1
  while read -r addr stamp gw extra; do
    [[ -n "$gw" ]] || continue
    [[ "$addr" == <->.<->.<->.<-> && "$stamp" == <-> && -z "$extra" &&
       "$gw" == <1-223>.<0-255>.<0-255>.<0-255> ]] || return 1
    owned[$addr]=$stamp
    hops[$addr]=$gw
  done < "$file"
}
live_inventory() {
  local table addr gw
  table=$(netstat -rn -f inet) || return 1
  installed=()
  while read -r addr gw; do
    [[ -n "$addr" && -n "$gw" ]] && installed[$addr]=$gw
  done < <(print -r -- "$table" | awk '$3~/H/ && $3~/S/ && $3!~/I/ && $4=="en0" {print $1,$2}')
  return 0
}
