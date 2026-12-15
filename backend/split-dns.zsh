# Do not infer DNS service from the router or use the first global resolver.
link_nameservers() {
  local ip dev=${net_device:-en0}
  local -a resolvers
  while read -r ip; do
    [[ "$ip" == <1-223>.<0-255>.<0-255>.<0-255> && "$ip" != 127.* && ${#ip} -le 15 ]] || continue
    if ! route -n get "$ip" 2>/dev/null | awk -v dev="$dev" '$1=="interface:" && $2==dev {ok=1} END{exit !ok}'; then
      # A second interface can advertise the same LAN resolver.
      [[ -n "$source_ip" ]] && route -n get -ifscope "$dev" "$ip" 2>/dev/null |
        awk -v dev="$dev" '$1=="interface:" && $2==dev {ok=1} END{exit !ok}' || continue
    fi
    [[ " ${resolvers[*]} " != *" $ip "* ]] || continue
    resolvers+=("$ip")
    (( ${#resolvers} < 2 )) || break
  done < <(scutil --dns | awk -v dev="($dev)" '
    /^DNS configuration/ { scoped=($0 ~ /for scoped queries/); next }
    /^resolver #/ { n=0; next }
    scoped && $1~/^nameserver\[/ { dns[++n]=$3 }
    scoped && $1=="if_index" && $4==dev { for(i=1;i<=n;i++) print dns[i] }')
  (( ${#resolvers} )) || return 1
  print -r -- "${resolvers[*]}"
}

# Parallel workers emit short, atomic name/address pairs. Only follow answers
# belonging to the original question, including an ordered CNAME chain.
wifi_answers() {
  (( $# )) || return 0
  print -rl -- "${(@u)@}" | /usr/bin/xargs -n 1 -P 8 /bin/zsh -fc '
    # Stop scheduling a long list if the server has gone silent.
    zmodload zsh/datetime
    (( EPOCHSECONDS <= $2 )) || exit 255
    local -a bind_ip
    [[ -z "$3" ]] || bind_ip=(-b "$3")
    /usr/bin/dig "${bind_ip[@]}" +time=1 +tries=1 +noall +answer "@$1" "$4." A 2>/dev/null |
      /usr/bin/awk -v host="$4" '\''BEGIN {name=host "."}
        tolower($1)==name && $3=="IN" {
          if ($4=="CNAME") name=tolower($5)
          else if ($4=="A" && ++n<=32) print host, $5
        }'\''
  ' lookup "$dns_server" "$(( EPOCHSECONDS + 6 ))" "$source_ip" 2>/dev/null
}

# DNS suffix matching must never cover an explicit default-network exception.
dns_names() {
  local name deny
  for name in "$@"; do
    [[ "$name" != *.local && "$name" != *.arpa ]] || continue
    for deny in "${default_hosts[@]}"; do
      [[ "$deny" != "$name" && "$deny" != *."$name" ]] || continue 2
    done
    print -r -- "$name"
  done
}

# A virtual-only answer is not usable. Do not retry private answers via
# another resolver. Keep mixed answers together so DNS publication fails
# closed if even one of their addresses cannot actually be routed.
query_link_dns() {
  local dns_server=$1 name ip pair
  local -A replies answered
  local -a addresses
  (( ${#pending} )) || return 0
  while read -r name ip; do
    [[ -n "${pending[$name]-}" && "$ip" == <1-223>.<0-255>.<0-255>.<0-255> && ${#ip} -le 15 ]] || continue
    replies[$name/$ip]=1
    [[ "$ip" == 198.(18|19).* ]] || answered[$name]=1
  done < <(wifi_answers "${(@k)pending}")
  for pair in "${(@k)replies}"; do
    name=${pair%/*}
    [[ -n "${answered[$name]-}" ]] || continue
    dns_pairs[$batch/$pair]="$now $dns_server"
    addresses+=("${pair##*/}")
    unset "pending[$name]"
  done
  while read -r ip; do
    [[ -z "$ip" ]] || candidates[$ip]=$now
  done < <(print -rl -- "${addresses[@]}" | public_addresses)
}

# Only scoped answers may publish a supplemental resolver. The existing
# system lookup for unresolved names contributes route candidates only.
refresh_dns_batch() {
  local batch=$1 name pair
  shift
  local -A allowed pending
  fallback_names=("$@")
  for pair in "${(@k)dns_pairs}"; do
    [[ "$pair" != "$batch/"* ]] || unset "dns_pairs[$pair]"
  done
  [[ -n "$dns_server" && $# -gt 0 ]] || return 0
  while read -r name; do
    [[ -n "$name" ]] || continue
    allowed[$name]=1
    pending[$name]=1
  done < <(dns_names "$@")
  query_link_dns "$dns_server"
  [[ -z "$dns_backup" ]] || query_link_dns "$dns_backup"
  fallback_names=()
  for name in "$@"; do
    [[ -n "${allowed[$name]-}" && -z "${pending[$name]-}" ]] || fallback_names+=("$name")
  done
}

# Reconcile all services together so updating one cannot erase another.
publish_split_dns() {
  local target pair name ip net_device source_ip link
  local -A good bad ready
  [[ ! -e /private/var/db/local.netswitch.share-only ]] || { clear_split_dns; return; }
  for target in "${(@k)identities}"; do
    [[ -n "$servers[$target]" ]] || continue
    net_device=$devices[$target]
    source_ip=$(ipconfig getifaddr "$net_device" 2>/dev/null) || source_ip=''
    if [[ "$(uplink_identity "$target")" == "$identities[$target]" &&
          "$(link_nameservers)" == "$servers[$target]" ]]; then
      ready[$target]=1
    fi
  done
  for pair in "${(@k)answers}"; do
    target=${pair%%/*}; name=${pair#*/}; name=${name%/*}; ip=${pair##*/}
    link="$devices[$target]/$answers[$pair]"
    if [[ -n "${ready[$target]-}" && "${owners[$ip]-}" == "$target" &&
          -n "${wanted[$ip]-}" && "${hops[$ip]-}" == "$wanted[$ip]" &&
          "${good[$name]:-$link}" == "$link" ]]; then
      good[$name]=$link
    else
      bad[$name]=1
    fi
  done
  local -a records
  for name in "${(@ok)good}"; do
    [[ -z "${bad[$name]-}" ]] || continue
    records+=("$good[$name]/$name")
  done
  sync_dns_store "${(@o)records[@]}" && return 0
  clear_split_dns
}
