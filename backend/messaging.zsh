# Only inspect numeric network peers of the enabled bundles belonging to sampleuser.
# The group IDs are fixed in the built-in templates, never inferred from names.
messaging_pids() {
  LC_ALL=en_US.UTF-8 /bin/ps -axo pid=,uid=,comm= | LC_ALL=en_US.UTF-8 awk -v wx="$wechat" -v ww="$wecom" '
    $2==501 && $1~/^[0-9]+$/ && ((wx && $3~/^\/Applications\/WeChat\.app\//) ||
                                 (ww && $3~/^\/Applications\/企业微信\.app\//)) {print $1}'
}

messaging_peers() {
  local -a ids
  ids=("${(@f)$(messaging_pids)}")
  [[ -n "${ids[1]-}" ]] || return 0
  /usr/sbin/lsof -nP -a -p "${(j:,:)ids}" -i4 -FpnT 2>/dev/null
}

# Extra inspection is opt-in. Read numeric endpoints only for the signed-in UID.
observed_peers() {
  if (( extra_cn )); then
    /usr/sbin/lsof -nP -a -u 501 -i4 -FpnT 2>/dev/null
  elif (( wechat || wecom )); then
    messaging_peers
  fi
}

messaging_addresses() {
  (( wechat || wecom || extra_cn )) || return 0
  observed_peers | awk '
    function emit() { if (ip!="" && !closed) print ip; ip=""; closed=0 }
    /^[fp]/ {emit(); next}
    /^n.*->/ {split($0,parts,"->"); split(parts[2],remote,":"); ip=remote[1]}
    /^TST=CLOSED$/ {closed=1}
    END {emit()}' | public_addresses
}

# Resolve in batches on the resource schedule. Include the selected Wi-Fi resolver
# alongside macOS DNS because a hotspot can receive a different CDN answer.
messaging_dns() {
  (( ${#messaging_hosts} )) || return 0
  print -rl -- "${messaging_hosts[@]}" |
    /usr/bin/xargs -n 6 -P 6 /usr/bin/dig +short +time=1 +tries=1 "@$gateway" 2>/dev/null |
    public_addresses
}
