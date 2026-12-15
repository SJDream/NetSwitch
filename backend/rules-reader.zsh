# All formats are data only. Routing never executes group names or metadata.
service_key() {
  [[ "$1" =~ '^net-[0-9A-Fa-f]{8}(-[0-9A-Fa-f]{4}){3}-[0-9A-Fa-f]{12}$' ]]
}

read_rules() {
  local selected=${3:-wifi} multi=0
  service_targets=()
  local file=$1 version freq extra tail tag host id mode enabled icon encoded rest key
  local groups=0 count=0 active=${2:-unidentified} token matches
  local named=''
  if [[ "$active" == *+* ]]; then named=${active#*+};active=${active%%+*};fi
  # Pre-v3 groups are restricted to the two exact SSIDs on import.
  local imported=0
  [[ "$named" == (@IMPORTED_SSIDS@) ]] && imported=1
  local -a scope prefixes expanded
  local suffix prefix
  local -A patterns
  local -A listed
  local -a sites design assistant excluded messenger
  local wx=0 ww=0
  local -A allow deny ids seen
  site_ips=(); studio_ips=(); ai_ips=(); default_ips=()
  local re='^([a-z0-9]([a-z0-9-]{0,61}[a-z0-9])?\.)+[a-z]([a-z0-9-]{0,61}[a-z0-9])?$'
  local blocked_re='(^|\.)(google|googleapis|gstatic|googleusercontent|google-analytics|googletagmanager|googleadservices|doubleclick|googlesyndication|youtube|ytimg|gmail|googlevideo|ggpht|googleweblight|googleads|googletagservices)\.'
  [[ -f "$file" && ! -L "$file" && "$(stat -f %u "$file")" == 0 ]] || return 1
  {
    IFS=' ' read -r version freq extra tail || return 1
    extra_cn=0 wifi_dns=0
    if [[ "$version" == v6 && "$tail" == (standard|cn|dns|cn-dns) ]]; then
      multi=1
      [[ "$tail" == (dns|cn-dns) ]] && wifi_dns=1
      [[ "$tail" == (cn|cn-dns) ]] && extra_cn=1
      version=v4
    elif [[ "$version" == v5 && "$tail" == (dns|cn-dns) ]]; then
      wifi_dns=1
      [[ "$tail" == cn-dns ]] && extra_cn=1
      version=v4  # same mandatory Wi-Fi scopes and concrete wildcard members
    elif [[ "$version" == v4 && "$tail" == cn ]]; then
      extra_cn=1
    elif [[ "$version" != (v1|v2|v3) || -n "$tail" ]]; then return 1; fi
    case "$freq" in 30|60|120|300) ;; *) return 1 ;; esac
    case "$extra" in 60|120|300|600) ;; *) return 1 ;; esac
    while IFS=' ' read -r tag host tail; do
      if [[ "$version" != v1 ]]; then
        if [[ "$tag" == group ]]; then
          id=$host
          IFS=' ' read -r mode enabled icon encoded rest <<< "$tail"
          if [[ "$mode" != (wifi|default) ]]; then
            (( multi )) && service_key "$mode" || return 1
            [[ "$enabled" != 1 ]] || service_targets+=("$mode")
          fi
          [[ "$enabled" == (0|1) &&
             "$icon" =~ '^[a-z0-9.]{1,40}$' && "$encoded" =~ '^[A-Za-z0-9+/=]{1,192}$' ]] || return 1
          (( ++groups <= 68 )) || return 1
          case "$groups" in
            1) [[ "$id" == site && "$mode" != default ]] || return 1 ;;
            2) [[ "$id" == studio && "$mode" != default ]] || return 1 ;;
            3) [[ "$id" == ai && "$mode" != default ]] || return 1 ;;
            4) [[ "$id" == default && "$mode" == default ]] || return 1 ;;
            *) [[ "$id" =~ '^[0-9a-f]{32}$' ]] || return 1 ;;
          esac
          [[ -z "${ids[$id]-}" ]] || return 1
          ids[$id]=1
          # A wildcard must stand alone. Named scopes carry inert Base64 labels.
          if [[ -n "$rest" ]]; then
            [[ "$version" == (v3|v4) && "$mode" == wifi && "$rest" != ,* && "$rest" != *, && "$rest" != *,,* ]] || return 1
            scope=("${(@s:,:)rest}")
            (( ${#scope} <= 16 )) || return 1
            matches=0
            listed=()
            for token in "${scope[@]}"; do
              [[ ( "$token" == any && "$rest" == any ) || "$token" =~ '^[a-f0-9]{64}:[A-Za-z0-9+/=]{1,128}$' ]] || return 1
              key=${token%%:*}
              [[ -z "${listed[$key]-}" ]] || return 1
              listed[$key]=1
              [[ "$key" == any || "$key" == "$active" || "$key" == "$named" ]] && matches=1
            done
            (( matches )) || enabled=0
          elif [[ "$mode" == wifi && "$version" == v4 ]]; then
            return 1
          elif [[ "$mode" == wifi && "$imported" == 0 ]]; then
            enabled=0
          fi
          [[ "$mode" == default || "$mode" == "$selected" ]] || enabled=0
          if [[ "$enabled" == 1 && "$mode" != default ]]; then
            [[ "$id" == @WECHAT@ ]] && wx=1
            [[ "$id" == @WECOM@ ]] && ww=1
          fi
          continue
        fi
        [[ -n "$id" ]] || return 1
        if [[ "$tag" == ip ]]; then
          [[ "$version" == (v3|v4) && -z "$tail" && ( "$mode" != wifi || -n "$rest" ) ]] || return 1
          valid_ip_rule "$host" || return 1
          key="$id/$host"
          [[ -z "${seen[$key]-}" ]] && (( ++count <= 512 )) || return 1
          seen[$key]=1
          [[ "$enabled" == 1 ]] || continue
          if [[ "$mode" == default ]]; then default_ips+=("$host")
          elif [[ "$id" == studio ]]; then studio_ips+=("$host")
          elif [[ "$id" == ai ]]; then ai_ips+=("$host")
          else site_ips+=("$host"); fi
          continue
        fi
        [[ "$tag" == host ]] || return 1
        tag=$mode
        if [[ "$mode" != default ]]; then
          tag=site
          [[ "$id" == (@WECHAT@|@WECOM@) ]] && tag=messaging
          [[ "$id" == studio || "$id" == ai ]] && tag=$id
        fi
      else
        [[ "$tag" == (site|studio|ai|default) ]] || return 1
        id=$tag
      fi
      # A wildcard row stores relative names. Only validated, concrete names
      # enter the resolver arrays. Never evaluate a user-supplied shell pattern.
      suffix=''
      if [[ "$host" == '*.'* ]]; then
        suffix=${host#??}
        [[ "$version" == (v3|v4) && ${#host} -le 253 && "$suffix" =~ $re &&
           -n "$tail" && "$tail" != ,* && "$tail" != *, && "$tail" != *,,* &&
           "$tail" =~ '^[a-z0-9.,-]+$' ]] || return 1
        key="$id/$suffix"
        [[ -z "${patterns[$key]-}" ]] || return 1
        patterns[$key]=1
        prefixes=("${(@s:,:)tail}")
        (( count + ${#prefixes} <= 512 )) || return 1
        expanded=()
        for prefix in "${prefixes[@]}"; do expanded+=("$prefix.$suffix"); done
      else
        [[ -z "$tail" ]] || return 1
        expanded=("$host")
      fi
      for host in "${expanded[@]}"; do
        [[ ${#host} -le 253 && "$host" =~ $re ]] || return 1
        if [[ -n "$suffix" && "$id" == default && "$host" =~ $blocked_re ]]; then return 1; fi
        key="$id/$host"
        [[ -z "${seen[$key]-}" ]] || return 1
        seen[$key]=1
        (( ++count <= 512 )) || return 1
        if [[ "$tag" != default && "$host" =~ $blocked_re ]]; then return 1; fi
        if [[ "$version" != v1 && "$enabled" == 0 ]]; then
          [[ "$id" == default && "$host" =~ $blocked_re ]] || continue
        fi
        if [[ "$tag" == default ]]; then
          if [[ "$version" == v1 && -n "${allow[$host]-}" ]]; then return 1; fi
          deny[$host]=1
        else
          if [[ "$version" == v1 && -n "${deny[$host]-}" ]]; then return 1; fi
          allow[$host]=1
        fi
        if [[ "$version" == v1 && "$tag" != default && "$imported" == 0 ]]; then continue; fi
        case "$tag" in
          messaging) messenger+=("$host") ;;
          site) sites+=("$host") ;;
          studio) design+=("$host") ;;
          ai) assistant+=("$host") ;;
          default) excluded+=("$host") ;;
          *) return 1 ;;
        esac
      done
    done
  } < "$file"
  [[ "$version" == v1 || "$groups" -ge 4 ]] || return 1
  for host in "${protected_hosts[@]}"; do
    [[ -n "${seen[default/$host]-}" && -n "${deny[$host]-}" ]] || return 1
  done
  # A matching default-network name wins even if the resolvers return different IPs.
  domains=(); studio_hosts=(); ai_hosts=()
  for key in "${(@u)sites}"; do [[ -n "${deny[$key]-}" ]] || domains+=("$key"); done
  for key in "${(@u)design}"; do [[ -n "${deny[$key]-}" ]] || studio_hosts+=("$key"); done
  for key in "${(@u)assistant}"; do [[ -n "${deny[$key]-}" ]] || ai_hosts+=("$key"); done
  wechat=$wx; wecom=$ww; messaging_hosts=()
  for key in "${(@u)messenger}"; do [[ -n "${deny[$key]-}" ]] || messaging_hosts+=("$key"); done
  default_hosts=("${(@u)excluded}")
  [[ "$selected" == wifi ]] || extra_cn=0
  site_refresh=$freq
  resource_refresh=$extra
}
