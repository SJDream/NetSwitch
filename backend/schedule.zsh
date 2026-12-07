# Arguments 5–8 contain the two previously displayed values and their replacements.
# The job paths, labels and commands never come from the editor.
typeset -a jobs plists owners original requested fingerprints defaults touched
typeset -A was_loaded
jobs=(system/local.netswitch.routes gui/501/local.netswitch.mount)
plists=(/Library/LaunchDaemons/local.netswitch.routes.plist /Users/sampleuser/Library/LaunchAgents/local.netswitch.mount.plist)
owners=(0 501)
defaults=(10 20)
fingerprints=(@ROUTES_HASH@ @MOUNT_HASH@)
original=("$5" "$6")
requested=("$7" "$8")
(( $# == 8 )) || fail "未提供检查间隔。"
for seconds in "${original[@]}" "${requested[@]}"; do
  [[ "$seconds" == <5-3600> && "$seconds" != 0* && ${#seconds} -le 4 ]] || fail "检查间隔应为 5 到 3600 之间的整数秒。"
done
switch_lock=/private/var/run/local.netswitch.routes.switch-lock
: >> "$switch_lock" || fail "无法取得开关锁。"
zsystem flock -t 3 -f switch_fd "$switch_lock" || fail "正在切换网络任务，请稍后再试。"

# Compare all keys except StartInterval against the installed project templates.
check_plist() {
  local i=$1 value=$2 normalized
  local p=${plists[$i]}
  [[ -f "$p" && ! -L "$p" && "$(stat -f %u "$p")" == "${owners[$i]}" ]] || return 1
  [[ "$(/usr/bin/plutil -extract StartInterval raw -expect integer -o - "$p")" == "$value" ]] || return 1
  normalized=$(/usr/bin/plutil -replace StartInterval -integer "${defaults[$i]}" -o - "$p" | /usr/bin/shasum -a 256 | awk '{print $1}') || return 1
  [[ "$normalized" == "${fingerprints[$i]}" ]]
}
write_interval() {
  local i=$1 value=$2
  if [[ "$i" == 1 ]]; then
    (umask 022; /usr/bin/plutil -replace StartInterval -integer "$value" "${plists[1]}") || return 1
  else
    # Keep file operations in the user's Library at the user's own privilege level.
    /usr/bin/sudo -n -u '#501' /usr/bin/plutil -replace StartInterval -integer "$value" "${plists[2]}" || return 1
  fi
  check_plist "$i" "$value"
}
job_loaded() { launchctl print "$1" >/dev/null 2>&1; }
job_period() {
  launchctl print "$1" 2>/dev/null | awk '$1=="run" && $2=="interval" && $3=="=" {print $4}'
}
wait_idle() {
  local info attempt
  for attempt in {1..60}; do
    info=$(launchctl print "$1" 2>/dev/null) || return 1
    [[ "$info" == *"run interval = $2 seconds"* ]] || return 1
    if ! print -r -- "$info" | grep -Eq '^[[:space:]]*pid = [0-9]+'; then return 0; fi
    sleep 0.25
  done
  return 1
}
reload_job() {
  local i=$1 value=$2 job
  job=${jobs[$i]}
  if [[ "${was_loaded[$i]}" == no ]]; then
    ! job_loaded "$job"
    return
  fi
  if job_loaded "$job"; then
    launchctl bootout "$job" || return 1
  fi
  launchctl bootstrap "${job%/*}" "${plists[$i]}" || return 1
  [[ "$(job_period "$job")" == "$value" ]]
}
for i in 1 2; do
  check_plist "$i" "${original[$i]}" || fail "任务文件已更改，请重新读取配置。"
  [[ "${original[$i]}" != "${requested[$i]}" ]] || continue
  launchctl print-disabled "${jobs[$i]%/*}" >/dev/null 2>&1 || fail "无法读取后台任务的启用状态。"
  was_loaded[$i]=no
  if job_loaded "${jobs[$i]}"; then
    was_loaded[$i]=yes
    [[ "$(job_period "${jobs[$i]}")" == "${original[$i]}" ]] || fail "运行间隔与任务文件不一致，请刷新并核对任务。"
  fi
done
committed=no
backup_replaced=no
rollback_settings() {
  local i problem=no
  if [[ "$committed" != yes ]]; then
    for i in "${(@Oa)touched}"; do
      if ! write_interval "$i" "${original[$i]}"; then
        problem=yes
      elif [[ "${was_loaded[$i]}" == yes && "$(job_period "${jobs[$i]}")" != "${original[$i]}" ]]; then
        reload_job "$i" "${original[$i]}" || problem=yes
      fi
    done
    if [[ "$backup_replaced" == yes ]]; then
      if [[ -f "$dir/previous" ]]; then
        mv -f "$dir/previous" "$file.previous" || problem=yes
      else
        /bin/unlink "$file.previous" || problem=yes
      fi
    fi
    [[ "$problem" == no ]] || print -u2 '自动恢复未完成，请检查两个任务的实际运行间隔。'
  fi
  local f
  for f in prior next network previous snapshot; do
    [[ ! -f "$dir/$f" ]] || /bin/unlink "$dir/$f"
  done
  /bin/rmdir "$dir" 2>/dev/null
}
apply_schedule() {
  local i
  for i in 1 2; do
    [[ "${original[$i]}" != "${requested[$i]}" ]] || continue
    if [[ "${was_loaded[$i]}" == yes ]]; then
      wait_idle "${jobs[$i]}" "${original[$i]}" || fail "任务仍在执行或状态已变化，请稍后重试。"
    elif job_loaded "${jobs[$i]}"; then
      fail "启用状态已改变，请重新读取配置。"
    fi
    check_plist "$i" "${original[$i]}" || fail "检查间隔已被其他操作修改，未覆盖。"
    touched+=("$i")
    write_interval "$i" "${requested[$i]}" || fail "写入检查间隔失败，正在恢复。"
    reload_job "$i" "${requested[$i]}" || fail "未能应用新间隔，正在恢复。"
  done
}
