# Assemble with the same job checks and locks as the existing rule installer.
(( EUID == 0 )) && [[ "$(stat -f %u /dev/console)" == 501 ]] || fail '请使用 sampleuser 账户并授权。'
setopt pipefail
zmodload zsh/system || fail '系统锁不可用。'
digest() { /usr/bin/shasum -a 256 "$1" | awk '{print $1}'; }
# CHECK_JOBS
[[ "$1" == absent || "$1" =~ '^[0-9a-f]{64}$' ]] || fail '原配置摘要无效。'
for i in 1 2; do check_plist "$i" "$original[$i]" || fail '任务或检查间隔已变化，请刷新。'; done
[[ "$5" == "$7" && ! -L "$profiles" && ! -L "$profiles.bak" && ! -d "$profiles.bak" &&
   ! -L "$share_only" && -f "$helper" && ! -L "$helper" && "$(stat -f %u "$helper")" == 0 &&
   -f "$rules" && ! -L "$rules" && "$(stat -f %u "$rules")" == 0 ]] || fail '请先检查后台文件。'
[[ "$(digest "$helper")" == (@V3@|@V40@|@V42@|@V43@|@V44@|@V45@|@V46@|@V47@|@V51@|@V52@|@V55@|@V54@|@V53@|@V4@) ]] || fail '请先通过分流配置升级路由程序。'
[[ -f "$mount_helper" && ! -L "$mount_helper" && "$(stat -f %u "$mount_helper")" == 501 &&
   "$(digest "$mount_helper")" == (@OLD_MOUNT@|7d1e606dedc33c4032cc05ee47c23d83c2715ade73d2c3dbbb02cf2e6e7cfedc|@MOUNT46@|@MOUNT50@|@NEW_MOUNT@) ]] || fail '挂载程序已变更，未覆盖。'
sys=$(job_status "$system_job")
usr=$(job_status "$user_job")
[[ "$sys" == (on|off) && "$usr" == "$4" && "$usr" == (on|off) ]] || fail '任务状态已变，请重新读取。'
if [[ "$1" == absent ]]; then
  [[ ! -e "$profiles" ]] || fail '已有新配置，请刷新。'
else
  read_profiles "$profiles" && [[ "$(digest "$profiles")" == "$1" ]] || fail '共享盘配置已变化，请刷新。'
fi
old_mode=no
[[ ! -e "$share_only" ]] || old_mode=yes
dir=$(mktemp -d /private/var/db/local.netswitch.bind.XXXXXXXX) || fail '无法创建暂存文件。'
# Only the signed-in uid writes to its own Application Support directory.
write_agent() {
  /usr/bin/sudo -n -u '#501' /bin/zsh -fc '
    set -e
    umask 077
    t=$(mktemp "$1.XXXXXXXX")
    cat > "$t" && chmod 700 "$t" && mv -f "$t" "$1"
  ' agent "$mount_helper" < "$1" && [[ "$(digest "$mount_helper")" == "$(digest "$1")" ]]
}
rollback() {
  local f bad=no
  if [[ "$changing" == yes && "$done_ok" != yes ]]; then
    stop_job "$user_job" || bad=yes
    stop_job "$system_job" || bad=yes
    cp -p "$dir/helper" "$helper" && write_agent "$dir/agent" || bad=yes
    if [[ "$1" == absent ]]; then
      [[ ! -e "$profiles" ]] || /bin/unlink "$profiles" || bad=yes
    else
      cp -p "$dir/profiles" "$profiles" || bad=yes
    fi
    if [[ "$old_mode" == yes ]]; then : > "$share_only" || bad=yes
    elif [[ -e "$share_only" ]]; then /bin/unlink "$share_only" || bad=yes; fi
    if [[ "$original[2]" != "$requested[2]" ]]; then write_interval 2 "$original[2]" || bad=yes; fi
    if [[ "$sys" == on ]]; then start_job "$system_job" "$system_plist" || bad=yes; fi
    if [[ "$usr" == on ]]; then start_job "$user_job" "$user_plist" || bad=yes; fi
  fi
  if [[ "$bad" == yes ]]; then print -u2 "请核对后台恢复文件 $dir"; return; fi
  for f in helper agent profiles next new-agent new-helper; do [[ ! -f "$dir/$f" ]] || /bin/unlink "$dir/$f"; done
  /bin/rmdir "$dir"
}
prior=$1
trap 'rollback "$prior"' EXIT
print -rn -- "$2" | /usr/bin/base64 -D > "$dir/next" || fail '配置解码失败。'
[[ "$(digest "$dir/next")" == "$3" ]] && read_profiles "$dir/next" && chmod 644 "$dir/next" || fail '共享盘配置无效。'
auto_needed=no
for row in "${entries[@]}"; do
  read -r key dev name auto period ip volume <<< "$row"
  [[ "$auto" == 0 ]] || auto_needed=yes
done
print -rn -- '@HELPER@' | /usr/bin/base64 -D > "$dir/new-helper" || fail '无法准备路由程序。'
print -rn -- '@AGENT@' | /usr/bin/base64 -D > "$dir/new-agent" || fail '无法准备挂载程序。'
[[ "$(digest "$dir/new-helper")" == @V4@ && "$(digest "$dir/new-agent")" == @NEW_MOUNT@ ]] &&
  /bin/zsh -fn "$dir/new-helper" && /bin/zsh -fn "$dir/new-agent" && chmod 755 "$dir/new-helper" || fail '程序校验失败。'
cp -p "$helper" "$dir/helper" && cp "$mount_helper" "$dir/agent" || fail '无法备份后台。'
[[ "$prior" == absent ]] || cp -p "$profiles" "$dir/profiles" || fail '无法备份共享盘设置。'
[[ "$usr" != on ]] || wait_idle "$user_job" "$6" || fail '挂载任务正忙，请稍后重试。'
[[ "$sys" != on ]] || wait_idle "$system_job" "$5" || fail '路由任务正忙，请稍后重试。'
changing=yes
stop_job "$user_job" && stop_job "$system_job" || fail '暂停后台失败。'
if [[ "$6" != "$8" ]]; then write_interval 2 "$8" || fail '更新挂载间隔失败。'; fi
# A version-only upgrade must keep a disabled routing job disabled.
if [[ "$sys" == off && "$prior" != "$3" ]]; then : > "$share_only" || fail '无法保留分流停用状态。'; fi
mv -f "$dir/new-helper" "$helper" && write_agent "$dir/new-agent" || fail '更新失败，正在恢复。'
[[ "$prior" == "$3" ]] || mv -f "$dir/next" "$profiles" || fail '更新失败，正在恢复。'
if [[ "$sys" == on || "$prior" != "$3" ]]; then
  start_job "$system_job" "$system_plist" || fail '无法恢复路由检查。'
fi
if [[ "$auto_needed" == yes ]]; then start_job "$user_job" "$user_plist" || fail '无法启用自动挂载。'; fi
[[ "$prior" == absent || "$prior" == "$3" ]] || cp -p "$dir/profiles" "$profiles.bak" || fail '无法保存上一版。'
done_ok=yes
print saved
