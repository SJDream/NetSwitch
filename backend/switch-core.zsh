emulate -R zsh
export PATH=/usr/bin:/bin:/usr/sbin:/sbin
export LC_ALL=C
umask 077

daemon=local.netswitch.routes
agent=local.netswitch.mount
system_job=system/$daemon
user_job=gui/501/$agent
system_plist=/Library/LaunchDaemons/$daemon.plist
user_plist=/Users/sampleuser/Library/LaunchAgents/$agent.plist
helper=/Library/PrivilegedHelperTools/local.netswitch-network
mount_helper='/Users/sampleuser/Library/Application Support/NetSwitchSupport/netswitch-mount'
record=/private/var/run/local.netswitch.routes
server=192.168.50.20
share_only=/private/var/db/local.netswitch.share-only
rules=/private/var/db/local.netswitch.rules
# SHARE_FUNCTIONS

loaded() {
  launchctl print "$1" >/dev/null 2>&1
}

policy() {
  local entries
  entries=$(launchctl print-disabled "${1%/*}" 2>/dev/null) || return 1
  print -r -- "$entries" | awk -v label="${1##*/}" '
    $1 == "\"" label "\"" && ($3 == "disabled" || $3 == "true" || $3 == "1") { off=1 }
    END { print off ? "disabled" : "enabled" }'
}

job_status() {
  local mode
  mode=$(policy "$1") || { print unknown; return; }
  if loaded "$1"; then
    [[ "$mode" == enabled ]] && print on || print mixed
  else
    [[ "$mode" == disabled ]] && print off || print mixed
  fi
}

mounted() {
  mount -t smbfs | awk 'index(tolower($0),"192.168.50.20/workfiles on ") {ok=1} END{exit !ok}'
}

host_routes() {
  local table
  table=$(netstat -rn -f inet) || return 1
  print -r -- "$table" | awk '
    $3~/H/ && $3~/S/ && $3!~/I/ && $4=="en0" {print $1}'
}

if [[ "$1" == status ]]; then
  routing=$(job_status "$system_job")
  [[ ! -f "$share_only" || "$routing" != on ]] || routing=off
  print "$routing $(job_status "$user_job")"
  mounted && print yes || print no
  host_routes | awk -v server="$server" '$1==server {ok=1} END {print ok ? "yes" : "no"}'
  { route -n get default 2>/dev/null || route -n get -inet6 default 2>/dev/null; } | awk '$1=="interface:" {print $2;exit}'
  exit 0
fi

fail() {
  print -u2 -r -- "$1"
  exit 1
}

stop_job() {
  local job=$1
  launchctl disable "$job" || return 1
  if loaded "$job"; then
    launchctl bootout "$job" || ! loaded "$job" || return 1
  fi
  [[ "$(job_status "$job")" == off ]]
}

start_job() {
  local job=$1 plist=$2
  launchctl enable "$job" || return 1
  if ! loaded "$job"; then
    launchctl bootstrap "${job%/*}" "$plist" || loaded "$job" || return 1
  fi
  [[ "$(job_status "$job")" == on ]]
}

restore_job() {
  local job=$1 plist=$2 prior=$3 had_job=$4
  if [[ "$had_job" == yes ]]; then
    start_job "$job" "$plist" || return 1
  elif loaded "$job"; then
    launchctl bootout "$job" || return 1
  fi
  if [[ "$prior" == disabled ]]; then
    launchctl disable "$job"
  else
    launchctl enable "$job"
  fi
}

# Use only the installed daemon's root-owned inventory and exact routes.
# IP_RULES
# INVENTORY
# DNS_STORE
withdraw_routes() {
  clear_split_dns || return 1
  local addr
  local -a connected
  local -A owned hops installed
  [[ -e "$record" ]] || return 0
  read_owned "$record" && live_inventory || return 1
  for addr in "${(@k)owned}"; do
    [[ "${installed[$addr]-}" == "$hops[$addr]" ]] || continue
    policy_route delete "$addr" "${hops[$addr]%% *}" -ifp "${hops[$addr]##* }" || true
  done
  live_inventory || return 1
  for addr in "${(@k)owned}"; do
    [[ "${installed[$addr]-}" != "$hops[$addr]" ]] || return 1
  done
  : > "$record.switch" && mv -f "$record.switch" "$record"
}

action=$1
[[ "$action" == (routes-on|routes-off) ]] || fail '操作无效。'
(( EUID == 0 )) || fail '需要管理员授权。'
[[ "$(stat -f %u /dev/console)" == 501 ]] || fail '请使用 sampleuser 账户登录后操作。'
[[ -f "$system_plist" && -f "$user_plist" && -f "$helper" && -f "$mount_helper" ]] ||
  fail '自动任务文件不完整，请先检查安装状态。'
zmodload zsh/system || fail '无法加载系统锁。'
: >> "$record.switch-lock" || fail '无法创建操作锁。'
zsystem flock -t 3 -f lockfd "$record.switch-lock" || fail '另一项切换正在进行，请稍后重试。'

sys_policy=$(policy "$system_job") || fail '无法读取系统任务。'
sys_loaded=no
usr_loaded=no
loaded "$system_job" && sys_loaded=yes
loaded "$user_job" && usr_loaded=yes
prior_share=no
[[ ! -f "$share_only" ]] || prior_share=yes
routes=$sys_loaded
[[ "$prior_share" == no ]] || routes=no
automount=$usr_loaded
# A manual network binding also needs a private route when public routing is off.
[[ ! -f /private/var/db/local.netswitch.shares ]] || automount=yes
case "$action" in
  routes-on) routes=yes ;;
  routes-off) routes=no ;;
esac
set_mode() {
  if [[ "$1" == yes ]]; then
    [[ ! -L "$share_only" ]] && : > "$share_only"
  elif [[ -f "$share_only" ]]; then
    /bin/unlink "$share_only"
  fi
}
digest() { /usr/bin/shasum -a 256 "$1" | awk '{print $1}'; }
# Older readers cannot distinguish public routing from the route used for SMB.
upgrade_reader() {
  local current
  [[ -f "$helper" && ! -L "$helper" && "$(stat -f %u "$helper")" == 0 ]] || return 1
  current=$(digest "$helper")
  [[ "$current" != @V4@ ]] || return 0
  [[ "$current" == (@V2@|@V3@|@V40@|@V42@|@V43@|@V44@|@V45@|@V46@|@V47@|@V51@|@V52@|@V55@|@V54@|@V53@) ]] || return 1
  work=$(mktemp -d /private/var/db/local.netswitch.mode.XXXXXXXX) || return 1
  cp -p "$helper" "$work/before" || return 1
  print -rn -- '@HELPER@' | /usr/bin/base64 -D > "$work/next" || return 1
  [[ "$(digest "$work/next")" == @V4@ ]] && /bin/zsh -fn "$work/next" && chmod 755 "$work/next" || return 1
  if [[ "$current" == @V2@ ]]; then
    [[ ! -e "$rules" && ! -L "$rules" && ! -e "$rules.bak" && ! -L "$rules.bak" ]] || return 1
    print -rn -- '@INITIAL@' | /usr/bin/base64 -D > "$work/initial" || return 1
    chmod 644 "$work/initial" && mv "$work/initial" "$rules" || return 1
    created=yes
  else
    [[ -f "$rules" && ! -L "$rules" && "$(stat -f %u "$rules")" == 0 ]] || return 1
  fi
  mv -f "$work/next" "$helper" || return 1
  upgraded=yes
}
changed_sys=no
upgraded=no
created=no
committed=no
work=''
finish() {
  local f
  if [[ "$committed" != yes ]]; then
    if [[ "$changed_sys" == yes ]]; then
      if [[ "$upgraded" == yes ]]; then
        mv -f "$work/before" "$helper" || { print -u2 "请检查后台恢复文件 $work/before"; return 1; }
      fi
      [[ "$created" == no ]] || /bin/unlink "$rules"
      set_mode "$prior_share" && restore_job "$system_job" "$system_plist" "$sys_policy" "$sys_loaded" ||
        print -u2 '请核对路由任务状态。'
    fi
  fi
  if [[ -n "$work" ]]; then
    for f in before next initial; do [[ ! -f "$work/$f" ]] || /bin/unlink "$work/$f"; done
    /bin/rmdir "$work"
  fi
}
trap finish EXIT
if [[ "$action" == routes-* || "$routes" == no ]]; then
  changed_sys=yes
  if [[ "$routes" == yes ]]; then
    set_mode no && start_job "$system_job" "$system_plist" || fail '启动分流失败。'
  else
    for attempt in {1..80}; do
      launchctl print "$system_job" 2>/dev/null | grep -Eq '^[[:space:]]*pid = [0-9]+' || break
      sleep 0.25
    done
    if launchctl print "$system_job" 2>/dev/null | grep -Eq '^[[:space:]]*pid = [0-9]+'; then
      fail '路由正在刷新，请稍后重试。'
    fi
    stop_job "$system_job" || fail '路由任务停用失败。'
    if [[ "$automount" == yes ]]; then
      upgrade_reader || fail '无法启用独立挂载模式，请核对后台版本和配置。'
      set_mode yes || fail '无法记录独立挂载模式。'
    else
      set_mode no || fail '无法清除独立挂载模式。'
    fi
    withdraw_routes || fail '专用路由清理未完成。'
    if [[ "$automount" == yes ]]; then
      start_job "$system_job" "$system_plist" || fail '无法单独维护共享盘路由。'
    fi
  fi
fi
committed=yes
print -r -- "$action"
