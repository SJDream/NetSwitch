# Called without elevation. Only accept verified network keys and private SMB destinations.
if [[ "$1" == list ]]; then
  shift
  for dev in "$@"; do
    identity=$(share_identity "$dev") && print -r -- "$dev $identity"
  done
  exit 0
fi
# The standalone workfiles shortcut has no separate network policy.
if [[ "$1" == (check-legacy-share|open-legacy-share) ]]; then
  read_profiles "$profiles" || { print '无法读取共享盘绑定。'; exit 1; }
  for row in "${entries[@]}"; do
    read -r id interface name auto period server share <<< "$row"
    [[ "$server/$share" == 192.168.50.20/workfiles ]] || continue
    identity=$(share_identity "$interface" "$id") || continue
    [[ "${identity%% *}" == "$id" ]] && share_path "$server" "$interface" "${identity##* }" || continue
    if [[ "$1" == check-legacy-share ]]; then print -r -- "已核对 workfiles 网络绑定和出口 $interface。"; exit 0; fi
    location=$(volume_path "$server" "$share")
    if [[ "$location" == /Volumes/workfiles ]]; then /usr/bin/open "$location"; exit $?; fi
    set -- connect "$id" "$interface" "$server" "$share"
    break
  done
  [[ "$1" == connect ]] || { print '未匹配 workfiles 绑定或出口尚未就绪，请在网络分流开关中检查。'; exit 1; }
fi
action=$1 key=$2 dev=$3 ip=$4 volume=$5
private_ip "$ip" && [[ "$volume" =~ '^[a-zA-Z0-9_][a-zA-Z0-9_.-]{0,79}$' ]] || exit 1
location=$(volume_path "$ip" "$volume")
if [[ "$action" == status ]]; then
  [[ -z "$location" ]] && print no || print yes
  exit 0
fi
if [[ "$action" == eject ]]; then
  [[ "$location" == "/Volumes/$volume" ]] || { print '请在访达核对挂载位置。'; exit 1; }
  cache=$(getconf DARWIN_USER_TEMP_DIR) && boot=$(sysctl -n kern.bootsessionuuid) || exit 1
  [[ -d "$cache" && -n "$boot" && "$key" =~ '^[a-f0-9]{64}$' ]] || exit 1
  marker="${cache}local.netswitch.$boot.$key.$ip.$volume"
  print '0 mounted' > "$marker" || exit 1
  if ! diskutil unmount "$location" >/dev/null 2>&1; then
    /bin/unlink "$marker"
    print '共享盘正在使用，未强制弹出。请先保存并关闭文件。'; exit 1
  fi
  exit 0
fi
[[ "$action" == connect && -z "$location" ]] || exit 1
read_profiles "$profiles" || exit 1
found=no
for row in "${entries[@]}"; do
  read -r id interface name auto period server share <<< "$row"
  [[ "$id" == "$key" && "$interface" == "$dev" && "$server" == "$ip" && "$share" == "$volume" ]] && found=yes
done
[[ "$found" == yes ]] || { print '绑定已变化，请刷新。'; exit 1; }
identity=$(share_identity "$dev" "$key")
[[ "${identity%% *}" == "$key" ]] || { print '未连接指定网络，已停止连接。'; exit 1; }
share_path "$ip" "$dev" "${identity##* }" || { print '指定网络的共享盘路由尚未就绪，请稍后刷新。'; exit 1; }
/usr/bin/open "smb://$ip/$volume"
