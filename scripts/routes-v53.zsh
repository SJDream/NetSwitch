# Read and filter only the groups assigned to this Wi-Fi. The revision also
# partitions cached DNS results by identity and current next hop.
load_network_rules() {
  local identity=$1
  wechat=0 wecom=0 extra_cn=0
  messaging_hosts=()
  domains=(); studio_hosts=(); ai_hosts=(); default_hosts=()
  read_rules "$rules_file" "${identity%% *}" || return 1
  dns_server=''
  if (( wifi_dns )); then dns_server=$(wifi_nameserver) || dns_server=''; fi
  local hosts_rev
  hosts_rev=$(/usr/bin/shasum -a 256 "$hosts_file" | awk '{print $1}')
  [[ "$hosts_rev" =~ '^[0-9a-f]{64}$' ]] || return 1
  local refresh_id=''
  [[ ! -f "$state.dns-generation" ]] || read -r refresh_id < "$state.dns-generation"
  rule_revision=$(print -rl -- "$hosts_rev" "$refresh_id" "$extra_cn" "$wifi_dns" "$dns_server" "$identity" "$site_refresh" "$resource_refresh" site "${domains[@]}" studio "${studio_hosts[@]}" ai "${ai_hosts[@]}" default "${default_hosts[@]}" messaging "$wechat" "$wecom" "${messaging_hosts[@]}" | /usr/bin/shasum -a 256 | awk '{print $1}')
  [[ "$rule_revision" =~ '^[0-9a-f]{64}$' ]] || return 1
  (( ${#domains} + ${#studio_hosts} + ${#ai_hosts} + wechat + wecom + extra_cn > 0 ))
}

# Share the exact en0 host-route checks with the manual off switch.
# INVENTORY
# SPLIT_DNS

update_routes() {
  (( EUID == 0 )) || return 1
  local now=$EPOCHSECONDS addr stamp kind pid studio=0 ai=0 identity gateway prior
  local core_time=0 other_time=0 previous=none current=none cached_version=none
  local wifi_dns=0 dns_server='' pair name
  local -A dns_pairs
  local -A owned hops wanted installed candidates blocked peers
  local -a resources mapped unresolved fallback_names
  read_owned "$state" || { clear_split_dns; return 1; }
  identity=$(routing_identity) || identity=''
  gateway=${identity##* }
  if [[ -n "$identity" && ! -e /private/var/db/local.netswitch.share-only ]] && load_network_rules "$identity"; then
    if [[ -f "$state.cn-dns" ]]; then
      {
        read -r core_time other_time previous cached_version
        if [[ "$identity" == unidentified\ * || "$cached_version" != "$rule_revision" || -z "$rule_revision" || "$rule_revision" == invalid ]]; then
          core_time=0; other_time=0; previous=none
        else
          while read -r kind addr stamp; do
            [[ "$addr" == <->.<->.<->.<-> && "$stamp" == <-> ]] || continue
            (( now >= stamp && now - stamp < 600 )) || continue
            if [[ "$kind" == allow ]]; then
              candidates[$addr]=$stamp
            elif [[ "$kind" == deny ]]; then
              blocked[$addr]=$stamp
            elif [[ -n "$dns_server" && "$kind" == (site|resource)/* && "$addr" == <1-223>.<0-255>.<0-255>.<0-255> ]]; then
              name=${kind#*/}
              [[ "$name" =~ '^[a-z0-9.-]+$' ]] && dns_pairs[$kind/$addr]=$stamp
            fi
          done
        fi
      } < "$state.cn-dns"
    fi
    if [[ -z "$dns_server" || "$cached_version" != "$rule_revision" ]]; then
      clear_split_dns || print -u2 'Could not withdraw split DNS'
    fi
    refresh_ranges || print -u2 "Keeping last verified Google ranges"
    refresh_mainland || print -u2 "Keeping last verified mainland ranges"
    while read -r kind pid; do
      [[ "$kind" == studio ]] && studio=1
      [[ "$kind" == ai ]] && ai=1
    done < <(client_processes)
    current="$studio-$ai"
    if (( wechat || wecom || extra_cn )); then
      while read -r addr; do
        [[ -n "$addr" ]] && peers[$addr]=$now
      done < <(messaging_addresses)
    fi
    if (( now - core_time >= site_refresh || now < core_time )); then
      mapped=()
      apply_hosts "${domains[@]}"
      domains=("${unresolved[@]}")
      refresh_dns_batch site "${domains[@]}"
      while read -r addr; do
        [[ -n "$addr" ]] && candidates[$addr]=$now
      done < <(
        if (( wifi_dns )); then resource_addresses "${fallback_names[@]}"; else site_addresses; fi
        print -rl -- "${mapped[@]}" | public_addresses
      )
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
      mapped=()
      apply_hosts "${default_hosts[@]}"
      while read -r addr; do
        [[ -n "$addr" ]] && blocked[$addr]=$now
      done < <(resource_addresses "${unresolved[@]}";print -rl -- "${mapped[@]}" | public_addresses)
      other_time=$now
    fi
    while read -r addr; do
      [[ -n "$addr" && -z "${blocked[$addr]-}" ]] && wanted[$addr]=$now
    done < <(print -rl -- "${(@k)candidates}" "${(@k)peers}" | eligible_addresses)
    if [[ "$(routing_identity)" == "$identity" ]]; then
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
      } > "$state.cn-dns.new" && mv -f "$state.cn-dns.new" "$state.cn-dns"
    else
      wanted=()
    fi
  else
    [[ ! -f "$state.cn-dns" ]] || /bin/unlink "$state.cn-dns"
  fi
  if (( ! ${#wanted} )); then
    clear_split_dns || print -u2 'Could not withdraw split DNS'
    if (( ! ${#owned} )); then sync_shares; return; fi
  fi
  live_inventory || { clear_split_dns; return 1; }
  for addr in "${(@k)owned}"; do
    prior=$hops[$addr]
    [[ -n "${wanted[$addr]-}" && "$prior" == "$gateway" ]] && continue
    if [[ "${installed[$addr]-}" == "$prior" ]]; then
      route -n delete -host "$addr" "$prior" >/dev/null 2>&1 || continue
      unset "installed[$addr]"
    fi
    unset "owned[$addr]" "hops[$addr]"
  done
  for addr in "${(@k)wanted}"; do
    if [[ -z "${installed[$addr]-}" ]]; then
      route -n add -host "$addr" "$gateway" -ifp en0 >/dev/null 2>&1 || continue
    elif [[ "$installed[$addr]" != "$gateway" || -z "${owned[$addr]-}" ]]; then
      continue
    fi
    owned[$addr]=$now
    hops[$addr]=$gateway
  done
  {
    for addr in "${(@k)owned}"; do
      print -r -- "$addr $owned[$addr] $hops[$addr]"
    done
  } > "$state.new" && mv -f "$state.new" "$state" || return 1
  if [[ -n "$dns_server" ]]; then
    publish_split_dns || print -u2 'Could not reconcile split DNS'
  fi
  sync_shares
}

case "$1" in
  routes) update_routes ;;
  check)
    identity=$(routing_identity) || { print "Wi-Fi unavailable"; exit 1; }
    gateway=${identity##* }
    load_network_rules "$identity" || { print "No active Wi-Fi group"; exit 1; }
    if (( wifi_dns )); then
      typeset -A candidates dns_pairs
      typeset -a mapped unresolved fallback_names
      now=$EPOCHSECONDS
      apply_hosts "${domains[@]}"
      refresh_dns_batch site "${unresolved[@]}"
      { print -rl -- "${(@k)candidates}" "${mapped[@]}" | public_addresses; resource_addresses "${fallback_names[@]}"; } | eligible_addresses
    else
      site_addresses | eligible_addresses
    fi
    ;;
  *) exit 2 ;;
esac
