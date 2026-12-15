# State: keys are volatile. Never edit Setup:, the global DNS service or hosts.
# Keep scutil input well below its line length and argument limits.
dns_prefix=State:/Network/Service/local.netswitch.split
dns_keys() {
  local result key
  result=$(print -r -- "list $dns_prefix-.*/DNS" | scutil 2>&1) || return 1
  [[ -z "$result" || "$result" == *"no keys."* || "$result" == *"subKey ["* ]] || return 1
  for key in ${(f)result}; do
    key=${key##* }
    [[ "$key" == "$dns_prefix"-<1-512>/DNS ]] && print -r -- "$key"
  done
  return 0
}

# Only reconcile our own keys. Leave a foreign value at the same key intact.
sync_dns_store() {
  local server=$1 key value digest reply name line='' i=0 n=0
  shift
  local -A desired existing
  local -a commands
  for name in "$@"; do
    [[ "$server" == <1-223>.<0-255>.<0-255>.<0-255> && "$name" =~ '^[a-z0-9.-]+$' && ${#name} -le 253 ]] || return 1
    if (( n >= 20 || ${#line} + ${#name} > 1400 )); then
      desired[$dns_prefix-$((++i))/DNS]=$line
      line='' n=0
    fi
    line+=" $name"
    (( ++n ))
  done
  [[ -z "$line" ]] || desired[$dns_prefix-$((++i))/DNS]=$line
  local keys
  keys=$(dns_keys) || return 1
  for key in ${(f)keys}; do
    value=$(print -r -- "show $key" | scutil 2>&1) || return 1
    [[ "$value" == *"<dictionary>"* || "$value" == *"No such key"* ]] || return 1
    if [[ "$value" != *"NetSwitchOwner : $dns_prefix"$'\n'* ]]; then
      unset "desired[$key]"
      continue
    fi
    if [[ -z "${desired[$key]-}" ]]; then
      commands+=("remove $key")
    else
      existing[$key]=$value
    fi
  done
  for key in "${(@k)desired}"; do
    line=$desired[$key]
    digest=$(print -r -- "$server$line" | /usr/bin/shasum -a 256 | awk '{print $1}')
    [[ "$digest" =~ '^[a-f0-9]{64}$' ]] || return 1
    [[ "${existing[$key]-}" == *"NetSwitchRevision : $digest"$'\n'* ]] && continue
    commands+=('d.init' "d.add ServerAddresses * $server" "d.add SupplementalMatchDomains *$line"
               'd.add SupplementalMatchDomainsNoSearch ? true' "d.add NetSwitchOwner $dns_prefix"
               "d.add NetSwitchRevision $digest" "set $key")
  done
  (( ${#commands} )) || return 0
  reply=$(print -rl -- "${commands[@]}" | scutil 2>&1) && [[ -z "$reply" ]]
}
clear_split_dns() { sync_dns_store ''; }
