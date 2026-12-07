# Shared read-only probe for the UI and daemon. Never infer a network from
# the gateway IP alone. No SSID, password, or raw ProfileID is persisted.
wifi_identity() {
  local gw profile key
  ipconfig getifaddr en0 >/dev/null 2>&1 || return 1
  gw=$(ipconfig getoption en0 router 2>/dev/null) || return 1
  [[ "$gw" == <1-223>.<0-255>.<0-255>.<0-255> && "$gw" != 127.* && ${#gw} -le 15 ]] || return 1
  profile=$(print -r -- 'show State:/Network/Interface/en0/AirPort' | scutil |
    awk '$1=="ProfileID" && $2==":" {print tolower($3); exit}')
  if [[ ! "$profile" =~ '^[a-f0-9]{64}$' ]]; then
    # No persisted profile (e.g. a guest network) can only match "any".
    [[ "$1" == routing ]] || return 1
    print -r -- "unidentified $gw"
    return 0
  fi
  # macOS can hide the ARP table from a GUI app. Bind the AirPort
  # profile to the observed router IP, never to an IP in isolation.
  key=$(print -r -- "$profile $gw" | /usr/bin/shasum -a 256 | awk '{print $1}')
  [[ "$key" =~ '^[a-f0-9]{64}$' ]] || return 1
  print -r -- "$key $gw"
}
