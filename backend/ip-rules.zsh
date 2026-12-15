# Only canonical numeric strings may reach arithmetic or route(8). Prefixes
# must be wholly inside one RFC 1918 block and have zero host bits.
valid_ip_rule() {
  local ip=${1%%/*} bits=${1#*/} a b c d
  [[ "$ip" == <1-223>.<0-255>.<0-255>.<0-255> && ${#ip} -le 15 &&
     "$ip" != 0* && "$ip" != *.0<->.* && "$ip" != *.0<-> &&
     "$ip" != (127.*|169.254.*|100.<64-127>.*|198.(18|19).*|192.0.(0|2).*) ]] || return 1
  [[ "$ip" != "$1" ]] || return 0
  [[ "$bits" == <8-31> && "$bits" != 0* && ${#bits} -le 2 ]] || return 1
  [[ "$ip" == 10.* || ( "$ip" == 172.<16-31>.* && "$bits" -ge 12 ) ||
     ( "$ip" == 192.168.* && "$bits" -ge 16 ) ]] || return 1
  IFS=. read -r a b c d <<< "$ip"
  (( ((a<<24 | b<<16 | c<<8 | d) & ((1 << (32-bits))-1)) == 0 ))
}
