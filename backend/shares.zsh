# Data shared between the read-only UI probe, login agent and route job.
profiles=/private/var/db/local.netswitch.shares
private_ip() {
  [[ "$1" == (10.<0-255>|172.<16-31>|192.168).<0-255>.<0-255> && \
     "$1" != *.0<->.* && "$1" != *.0<-> && ${#1} -le 15 ]]
}
read_profiles() {
  local file=$1 line key dev name auto period ip volume rest
  local -A unique
  local -a valid
  [[ -f "$file" && ! -L "$file" && "$(stat -f %u "$file")" == 0 ]] || return 1
  {
    read -r line && [[ "$line" == shares1 ]] || return 1
    while IFS=' ' read -r key dev name auto period ip volume rest; do
      [[ "$key" =~ '^[a-f0-9]{64}$' &&
         "$dev" =~ '^en[0-9]{1,4}$' && "$name" =~ '^[a-zA-Z0-9+/=]{1,128}$' &&
         "$auto" == (0|1) && "$period" == <5-3600> && "$period" != 0* &&
         "$volume" =~ '^[a-zA-Z0-9_][a-zA-Z0-9_.-]{0,79}$' && -z "$rest" &&
         -z "${unique[$key]-}" && ${#valid} -lt 32 ]] && private_ip "$ip" || return 1
      unique[$key]=1
      valid+=("$key $dev $name $auto $period $ip $volume")
    done
  } < "$file"
  entries=("${valid[@]}")
}
# Use the current interface, router and macOS network signature, never just
# the name of a USB adapter. SystemConfiguration can hide the ARP table.
network_signature() {
  local dev=$1 gw=$2 pathkey data
  while read -r pathkey; do
    [[ "$pathkey" =~ '^State:/Network/Service/[A-Fa-f0-9-]+/IPv4$' ]] || continue
    data=$(print -r -- "show $pathkey" | scutil | awk -v d="$dev" -v r="$gw" '
      $1=="InterfaceName" {i=$3}
      $1=="Router" {g=$3}
      $1=="NetworkSignature" {s=tolower($3)}
      END {if (i==d && g==r && s~/ipv4.routerhardwareaddress=/) print s}')
    if [[ -n "$data" ]]; then print -r -- "$data"; return 0; fi
  done < <(print -r -- 'list State:/Network/Service/.*/IPv4' | scutil | awk '{print $NF}')
  return 1
}
share_identity() {
  local dev=$1 expected=$2 gw sig key
  [[ "$dev" =~ '^en[0-9]{1,4}$' ]] || return 1
  if [[ "$dev" == en0 ]]; then
    ipconfig getifaddr en0 >/dev/null 2>&1 || return 1
    gw=$(ipconfig getoption en0 router 2>/dev/null) || return 1
    [[ "$gw" == <1-223>.<0-255>.<0-255>.<0-255> && "$gw" != 127.* && ${#gw} -le 15 ]] || return 1
    key=$(known_wifi_key) || key=''
    if [[ -n "$key" && ( -z "$expected" || "$key" == "$expected" ) ]]; then
      print -r -- "$key $gw";return 0
    fi
    wifi_identity
    return
  fi
  ipconfig getifaddr "$dev" >/dev/null 2>&1 || return 1
  gw=$(ipconfig getoption "$dev" router 2>/dev/null) || return 1
  [[ "$gw" == <1-223>.<0-255>.<0-255>.<0-255> && "$gw" != 127.* && ${#gw} -le 15 ]] || return 1
  sig=$(network_signature "$dev" "$gw") || return 1
  key=$(print -r -- "$dev $gw $sig" | /usr/bin/shasum -a 256 | awk '{print $1}')
  [[ "$key" =~ '^[0-9a-f]{64}$' ]] && print -r -- "$key $gw"
}
share_path() {
  route -n get "$1" 2>/dev/null | awk -v d="$2" -v gw="$3" '
    $1=="gateway:" {g=$2} $1=="interface:" {i=$2}
    END {exit !(i==d && (!g || g==gw || g~/^link#/ || g~/:/))}'
}
volume_path() {
  mount -t smbfs | awk -v id="$1/$2" '
    { v=$1; sub(/^\/\//,"",v); sub(/^.*@/,"",v) }
    tolower(v)==tolower(id) && $2=="on" && $3~/^\/Volumes\// {print $3; exit}'
}
