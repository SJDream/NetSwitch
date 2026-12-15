# Add literal public addresses to this check only, never to the DNS cache.
# Match the same application lifetime and Wi-Fi scopes as domain rules.
select_ips() {
  local addr
  local -a active=("${site_ips[@]}")
  (( studio )) && active+=("${studio_ips[@]}")
  (( ai )) && active+=("${ai_ips[@]}")
  for addr in "${(@u)active}"; do
    if private_ip "${addr%%/*}"; then lan+=("$addr")
    else peers[$addr]=$now; fi
  done
}

# For an explicit LAN rule, also honor private A records and hosts entries
# in default-network groups. They can only exclude addresses.
default_addresses() {
  if (( ${#lan} )); then
    if (( ${#unresolved} )); then
      print -rl -- "${(@u)unresolved}" |
        /usr/bin/xargs -n 6 -P 6 /usr/bin/dig +short +time=1 +tries=1 2>/dev/null
    fi
    print -rl -- "${mapped[@]}"
  else
    resource_addresses "${unresolved[@]}"
    print -rl -- "${mapped[@]}" | public_addresses
  fi
}

# Work with prefixes, never enumerate the hosts of a LAN. A narrower default
# exception splits just its containing branch. Preserve connected networks
# even when splitting a broader rule would otherwise mask a direct route.
lan_routes() {
  local addr row
  local -a entries
  if [[ -e "$profiles" || -L "$profiles" ]]; then
    read_profiles "$profiles" || return 1
  fi
  {
    for addr in "${lan[@]}"; do print -r -- "allow $addr"; done
    for addr in "${default_ips[@]}" "${(@k)blocked}"; do
      private_ip "${addr%%/*}" && print -r -- "deny $addr"
    done
    for row in "${entries[@]}"; do print -r -- "deny ${${(s: :)row}[6]}"; done
    for addr in "${connected[@]}"; do print -r -- "direct $addr"; done
  } | awk -v gw="$gateway" '
    function number(ip,a) {
      split(ip,a,".")
      return ((a[1]*256+a[2])*256+a[3])*256+a[4]
    }
    function emit(x,b, size) {
      if ((b,x) in deny || (b,x) in direct) return
      if ((b,x) in cut) {
        size=2^(31-b)
        emit(x,b+1)
        emit(x+size,b+1)
        return
      }
      if (b==32 && x==number(gw)) return
      if (++count>1024) exit 1
      printf "%d.%d.%d.%d%s\n",int(x/16777216),int(x/65536)%256,int(x/256)%256,x%256,(b==32?"":"/" b)
    }
    {
      split($2,p,"/"); x=number(p[1]); b=(p[2]==""?32:p[2]+0)
      if ($1=="allow") { allow[b,x]=1; base[++n]=x; bits[n]=b }
      if ($1=="direct") direct[b,x]=1
      if ($1=="deny") {
        deny[b,x]=1
        for (i=b-1;i>=8;i--) { size=2^(32-i); cut[i,int(x/size)*size]=1 }
      }
    }
    END {
      for (j=1;j<=n;j++) {
        x=base[j]; b=bits[j]
        for (i=b-1;i>0;i--) {
          size=2^(32-i); a=int(x/size)*size
          if ((i,a) in allow || (i,a) in deny || (i,a) in direct) break
        }
        if (!i) emit(x,b)
      }
    }'
}
