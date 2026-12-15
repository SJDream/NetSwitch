# Service UUIDs survive reconnects and renames. Resolve the current BSD
# interface and next hop together, including on shared subnets.
uplink_identity() {
  local key=$1 device source gateway extra
  if [[ "$key" == wifi ]]; then routing_identity; return; fi
  service_key "$key" || return 1
  local uuid=${key#net-}
  read -r device source gateway extra < <(
    print -rl -- "show Setup:/Network/Service/$uuid/Interface" "show State:/Network/Service/$uuid/IPv4" |
    scutil | awk '
      $1=="DeviceName" {dev=$3}
      $1=="Hardware" {hw=$3}
      $1=="InterfaceName" {iface=$3}
      $1=="Router" {gw=$3}
      $1=="Addresses" {getline; if ($1=="0") ip=$3}
      END {if (hw=="Ethernet" && dev==iface && dev!="") print dev,ip,gw}')
  [[ "$device" == en<-> && "$device" != en0 && ${#device} -le 15 && -z "$extra" &&
     "$source" == <1-223>.<0-255>.<0-255>.<0-255> && "$source" != (169.254.*|127.*) &&
     "$gateway" == <1-223>.<0-255>.<0-255>.<0-255> && "$gateway" != (169.254.*|127.*) ]] || return 1
  print -r -- "$device+$source $gateway"
}

# Partition cache by service, identity, source and current next hop.
load_network_rules() {
  local identity=$1
  wechat=0 wecom=0 extra_cn=0
  messaging_hosts=()
  domains=(); studio_hosts=(); ai_hosts=(); default_hosts=()
  read_rules "$rules_file" "${identity%% *}" "$target" || return 1
  if (( wifi_dns )); then
    read -r dns_server dns_backup < <(link_nameservers)
  fi
  local hosts_rev
  hosts_rev=$(/usr/bin/shasum -a 256 "$hosts_file" | awk '{print $1}')
  [[ "$hosts_rev" =~ '^[0-9a-f]{64}$' ]] || return 1
  local refresh_id=''
  [[ ! -f "$state.dns-generation" ]] || read -r refresh_id < "$state.dns-generation"
  rule_revision=$(print -rl -- "$hosts_rev" "$refresh_id" "$extra_cn" "$wifi_dns" "$dns_server" "$dns_backup" "$identity" "$source_ip" \
    "$site_refresh" "$resource_refresh" site "${domains[@]}" "${site_ips[@]}" \
    studio "${studio_hosts[@]}" "${studio_ips[@]}" ai "${ai_hosts[@]}" "${ai_ips[@]}" \
    default "${default_hosts[@]}" "${default_ips[@]}" messaging "$wechat" "$wecom" "${messaging_hosts[@]}" |
    /usr/bin/shasum -a 256 | awk '{print $1}')
  [[ "$rule_revision" =~ '^[0-9a-f]{64}$' ]] || return 1
  (( ${#domains} + ${#studio_hosts} + ${#ai_hosts} + ${#site_ips} + ${#studio_ips} + ${#ai_ips} + wechat + wecom + extra_cn > 0 ))
}

# Share the exact interface and gateway route checks with the manual off switch.
# INVENTORY
# IP_ROUTES
# SPLIT_DNS

collect_sites() {
  local addr
  local -a mapped unresolved fallback_names
  apply_hosts "${domains[@]}"
  domains=("${unresolved[@]}")
  refresh_dns_batch site "${domains[@]}"
  while read -r addr; do
    [[ -n "$addr" ]] && candidates[$addr]=$now
  done < <(
    if (( wifi_dns )); then resource_addresses "${fallback_names[@]}"; else site_addresses; fi
    print -rl -- "${mapped[@]}" | public_addresses
  )
}

collect_exclusions() {
  local addr
  local -a mapped unresolved
  apply_hosts "${default_hosts[@]}"
  while read -r addr; do
    [[ "$addr" != */* ]] && valid_ip_rule "$addr" && blocked[$addr]=$now
  done < <(default_addresses)
}

filter_public_targets() {
  local addr
  (( ${#candidates} + ${#peers} )) || return 0
  while read -r addr; do
    [[ -n "$addr" && -z "${blocked[$addr]-}" ]] && wanted[$addr]=$now
  done < <(print -rl -- "${(@k)candidates}" "${(@k)peers}" | eligible_addresses)
  for addr in "${default_ips[@]}"; do unset "wanted[$addr]"; done
}

# Per-link arrays are local so a cache hit on one service cannot import
# addresses, app activity or DNS permissions from a different service.
collect_uplink() {
  local target=$1 identity gateway net_device source_ip cache=$state.cn-dns
  local addr stamp kind pid studio=0 ai=0
  local core_time=0 other_time=0 previous=none current=none cached_version=none
  local wifi_dns=0 dns_server='' dns_backup='' pair name resolver
  local -A dns_pairs wanted candidates blocked peers
  local -a resources mapped unresolved fallback_names lan
  [[ "$target" == wifi ]] || cache+=".$target"
  identity=$(uplink_identity "$target") || return 0
  gateway=${identity##* }
  if [[ "$target" == wifi ]]; then
    net_device=en0
    source_ip=$(ipconfig getifaddr "$net_device" 2>/dev/null) || source_ip=''
  else
    net_device=${identity%%+*}
    source_ip=${${identity#*+}%% *}
  fi
  load_network_rules "$identity" || return 0
  active_cache[$cache]=1
  if [[ "$preview" == no && -f "$cache" ]]; then
    {
      read -r core_time other_time previous cached_version
      if [[ "$identity" == unidentified\ * || "$cached_version" != "$rule_revision" || -z "$rule_revision" || "$rule_revision" == invalid ]]; then
        core_time=0; other_time=0; previous=none
      else
        while read -r kind addr stamp resolver; do
          [[ "$addr" == <->.<->.<->.<-> && "$stamp" == <-> ]] || continue
          (( now >= stamp && now - stamp < 600 )) || continue
          if [[ "$kind" == allow ]]; then
            candidates[$addr]=$stamp
          elif [[ "$kind" == deny ]]; then
            blocked[$addr]=$stamp
          elif [[ -n "$dns_server" && "$kind" == (site|resource)/* && "$addr" == <1-223>.<0-255>.<0-255>.<0-255> ]]; then
            name=${kind#*/}
            [[ -n "$resolver" && ( "$resolver" == "$dns_server" || "$resolver" == "$dns_backup" ) &&
               "$name" =~ '^[a-z0-9.-]+$' ]] && dns_pairs[$kind/$addr]="$stamp $resolver"
          fi
        done
      fi
    } < "$cache"
  fi
  while read -r kind pid; do
    [[ "$kind" == studio ]] && studio=1
    [[ "$kind" == ai ]] && ai=1
  done < <(client_processes)
  current="$studio-$ai"
  select_ips
  if [[ "$preview" == no ]] && (( ${#domains} + ${#studio_hosts} + ${#ai_hosts} + ${#peers} + wechat + wecom + extra_cn )); then
    refresh_ranges || print -u2 "Keeping last verified Google ranges"
    refresh_mainland || print -u2 "Keeping last verified mainland ranges"
  fi
  if (( wechat || wecom || extra_cn )); then
    while read -r addr; do
      [[ -n "$addr" ]] && peers[$addr]=$now
    done < <(messaging_addresses)
  fi
  if (( now - core_time >= site_refresh || now < core_time )); then
    collect_sites
    core_time=$now
  fi
  if [[ "$current" != "$previous" ]] || (( now - other_time >= resource_refresh || now < other_time )); then
    mapped=()
    apply_hosts "${messaging_hosts[@]}"
    messaging_hosts=("${unresolved[@]}")
    resources+=("${messaging_hosts[@]}")
    (( studio )) && resources+=("${studio_hosts[@]}")
    (( ai )) && resources+=("${ai_hosts[@]}")
    apply_hosts "${resources[@]}"
    refresh_dns_batch resource "${unresolved[@]}"
    while read -r addr; do
      [[ -n "$addr" ]] && candidates[$addr]=$now
    done < <(
      if (( wifi_dns )); then resource_addresses "${fallback_names[@]}"
      else resource_addresses "${unresolved[@]}"; messaging_dns; fi
      print -rl -- "${mapped[@]}" | public_addresses
    )
    collect_exclusions
    other_time=$now
  fi
  filter_public_targets
  if [[ "$preview" == no ]]; then
    {
      print -r -- "$core_time $other_time $current $rule_revision"
      for pair in "${(@k)dns_pairs}"; do
        print -r -- "${pair%/*} ${pair##*/} $dns_pairs[$pair]"
      done
      for addr in "${(@k)candidates}"; do
        print -r -- "allow $addr $candidates[$addr]"
      done
      for addr in "${(@k)blocked}"; do
        print -r -- "deny $addr $blocked[$addr]"
      done
    } > "$cache.new" && mv -f "$cache.new" "$cache"
  fi
  if (( ${#lan} )); then
    local plan
    if plan=$(lan_routes); then
      for addr in "${(@f)plan}"; do
        [[ -n "$addr" ]] && wanted[$addr]=$now
      done
    else
      print -u2 "Could not safely plan LAN routes"
    fi
  fi
  identities[$target]=$identity
  devices[$target]=$net_device
  servers[$target]="$dns_server${dns_backup:+ $dns_backup}"
  for addr in "${(@k)wanted}"; do
    # A single unscoped route can have only one owner. USB services
    # precede the Wi-Fi fallback, ties use stable service ID order.
    [[ -n "${owners[$addr]-}" ]] || owners[$addr]=$target
  done
  for pair in "${(@k)dns_pairs}"; do
    answers[$target/${pair#*/}]=${dns_pairs[$pair]#* }
  done
}

plan_routes() {
  local target addr cache snapshot
  local -a service_targets targets
  local -A active_cache
  # Authorized saves replace the rules atomically. Never merge revisions
  # when a save, stop or reconnect happens during a long DNS pass.
  snapshot=$(stat -f '%d:%i:%m:%z' "$rules_file" 2>/dev/null)
  if [[ -n "$snapshot" && ! -e /private/var/db/local.netswitch.share-only ]] && read_rules "$rules_file"; then
    targets=("${(@ou)service_targets}" wifi)
    for target in "${targets[@]}"; do
      collect_uplink "$target"
    done
  fi
  if [[ "$preview" == no ]]; then
    for cache in "$state.cn-dns" "$state.cn-dns".net-*(N.); do
      [[ ! -f "$cache" || -n "${active_cache[$cache]-}" ]] || /bin/unlink "$cache"
    done
  fi
  if [[ -e /private/var/db/local.netswitch.share-only ||
        "$snapshot" != "$(stat -f '%d:%i:%m:%z' "$rules_file" 2>/dev/null)" ]]; then
    identities=()
    return 0
  fi
  # Recheck all links after the last (possibly slow) lookup.
  for target in "${(@k)identities}"; do
    if [[ "$(uplink_identity "$target")" != "$identities[$target]" ]]; then
      unset "identities[$target]"
    fi
  done
  for addr in "${(@k)owners}"; do
    target=$owners[$addr]
    [[ -n "${identities[$target]-}" ]] || continue
    wanted[$addr]="${identities[$target]##* } $devices[$target]"
  done
  return 0
}

update_routes() {
  local preview=${1:-no} now=$EPOCHSECONDS addr prior hop
  local -A owned hops wanted installed identities owners devices servers answers
  local -a connected
  if [[ "$preview" == yes ]]; then
    live_inventory || return 1
    plan_routes
    (( ${#identities} )) || { print "No active group"; return 1; }
    (( ! ${#wanted} )) || print -rl -- "${(@ok)wanted}"
    return 0
  fi
  (( EUID == 0 )) || return 1
  read_owned "$state" && live_inventory || { clear_split_dns; return 1; }
  plan_routes
  live_inventory || { clear_split_dns; return 1; }
  for addr in "${(@k)owned}"; do
    prior=$hops[$addr]
    [[ "$prior" == "${wanted[$addr]-}" && "$prior" == "${installed[$addr]-}" ]] && continue
    if [[ "${installed[$addr]-}" == "$prior" ]]; then
      policy_route delete "$addr" "${prior%% *}" -ifp "${prior##* }" || continue
      unset "installed[$addr]"
    fi
    unset "owned[$addr]" "hops[$addr]"
  done
  for addr in "${(@k)wanted}"; do
    hop=$wanted[$addr]
    valid_ip_rule "$addr" || continue
    if [[ -z "${installed[$addr]-}" ]]; then
      policy_route add "$addr" "${hop%% *}" -ifp "${hop##* }" || continue
    elif [[ "$installed[$addr]" != "$hop" || -z "${owned[$addr]-}" ]]; then
      continue
    fi
    owned[$addr]=$now
    hops[$addr]=$hop
  done
  {
    for addr in "${(@k)owned}"; do
      print -r -- "$addr $owned[$addr] $hops[$addr]"
    done
  } > "$state.new" && mv -f "$state.new" "$state" || return 1
  publish_split_dns || print -u2 'Could not reconcile split DNS'
  sync_shares
}

case "$1" in
  routes) update_routes ;;
  check) update_routes yes ;;
  *) exit 2 ;;
esac
