#!/bin/zsh -f
# Reuse the app's saved bindings and path check. Never install a temporary route.
root="${0:A:h:h}"
app="$root/网络分流开关.app/Contents/MacOS/NetworkSwitch"
[[ -x "$app" ]] || { print -u2 '未找到网络分流开关应用。'; exit 1; }
case "$1" in
  --check) action=check-legacy-share ;;
  '') action=open-legacy-share ;;
  *) print -u2 '仅支持 --check 或直接运行。'; exit 2 ;;
esac
profile="$root/.local/profile.json"
if [[ -f "$profile" ]]; then
  override=$(/usr/bin/plutil -extract "$action" raw -o - "$profile" 2>/dev/null) && action="$override"
fi
exec "$app" "--$action"
