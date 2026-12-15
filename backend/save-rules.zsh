emulate -R zsh
export PATH=/usr/bin:/bin:/usr/sbin:/sbin LC_ALL=C
umask 077
setopt pipefail
fail() { print -u2 -r -- "$1"; exit 1; }
(( EUID == 0 )) || fail "需要管理员授权。"
[[ "$(stat -f %u /dev/console)" == 501 ]] || fail "请使用 sampleuser 账户操作。"
helper=/Library/PrivilegedHelperTools/local.netswitch-network
file=/private/var/db/local.netswitch.rules
old=@V2@
legacy=@V3@
grouped=@V40@
prior_reader=@V42@
messaging_reader=@V43@
new=@V4@
digest() { /usr/bin/shasum -a 256 "$1" | awk '{print $1}'; }
# READER
zmodload zsh/system || fail "无法加载系统锁。"
: >> "$file.lock" || fail "无法创建配置锁。"
zsystem flock -t 3 -f lockfd "$file.lock" || fail "另一个窗口正在保存，请稍后重试。"
[[ -f "$helper" && ! -L "$helper" && "$(stat -f %u "$helper")" == 0 ]] || fail "路由任务文件不符合预期。"
current=$(digest "$helper") || fail "无法核对路由任务。"
[[ "$current" == "$1" && ( "$current" == "$old" || "$current" == "$legacy" || "$current" == "$grouped" || "$current" == "$prior_reader" || "$current" == "$messaging_reader" || "$current" == @V44@ || "$current" == @V45@ || "$current" == @V46@ || "$current" == @V47@ || "$current" == @V51@ || "$current" == @V52@ || "$current" == @V55@ || "$current" == @V54@ || "$current" == @V53@ || "$current" == "$new" ) ]] || fail "后台版本已变化，请重新打开配置。"
# SCHEDULE
dir=$(mktemp -d /private/var/db/local.netswitch.tmp.XXXXXXXX) || fail "无法创建临时目录。"
trap rollback_settings EXIT
if [[ "$current" == "$old" ]]; then
  [[ ! -e "$file" && ! -L "$file" && ! -e "$file.bak" && ! -L "$file.bak" ]] || fail "已有其他版本的配置，未覆盖。"
  print -rn -- '@INITIAL@' | /usr/bin/base64 -D > "$dir/prior" || fail "无法准备初始配置。"
else
  [[ -f "$file" && ! -L "$file" && "$(stat -f %u "$file")" == 0 ]] || fail "配置文件异常。"
  /bin/cat "$file" > "$dir/prior" || fail "无法备份配置。"
fi
upgrade_only=no
if [[ "$current" == @V55@ && "$2" == "$4" && "$5" == "$7" && "$6" == "$8" ]]; then
  upgrade_only=yes
fi
if [[ "$current" != "$new" && ( "$2" != "$4" || "$upgrade_only" == yes ) ]]; then
  print -rn -- '@HELPER@' | /usr/bin/base64 -D > "$dir/network" || fail "无法准备配置读取组件。"
  [[ "$(digest "$dir/network")" == "$new" ]] && /bin/zsh -fn "$dir/network" && chmod 755 "$dir/network" || fail "组件检查未通过。"
fi
[[ "$(digest "$dir/prior")" == "$2" ]] || fail "配置已被其他窗口修改，请重新打开查看。"
print -rn -- "$3" | /usr/bin/base64 -D > "$dir/next" || fail "无法读取新配置。"
[[ "$(digest "$dir/next")" == "$4" ]] && read_rules "$dir/next" || fail "配置校验失败，原设置已保留。"
chmod 644 "$dir/prior" "$dir/next" || fail "无法设置配置权限。"
if [[ "$upgrade_only" == yes ]]; then
  # Install the verified patch without overwriting either restore point.
  [[ "$(digest "$helper")" == "$current" && "$(digest "$file")" == "$2" ]] || fail "后台版本已变化，请重新打开配置。"
  mv -f "$dir/network" "$helper" || fail "配置读取组件未更新，原任务仍在使用。"
  committed=yes
  print -r -- saved
  exit 0
fi
[[ ! -d "$file.bak" && ! -L "$file.bak" ]] || fail "备份路径异常。"
[[ ! -d "$file.previous" && ! -L "$file.previous" ]] || fail "配置快照路径异常。"
if [[ -e "$file.previous" ]]; then
  cp -p "$file.previous" "$dir/previous" || fail "无法保留原配置快照。"
fi
{ print -r -- "checks $5 $6" && /bin/cat "$dir/prior"; } > "$dir/snapshot" || fail "无法备份检查间隔。"
chmod 644 "$dir/snapshot" || fail "无法设置备份权限。"
apply_schedule
mv -f "$dir/snapshot" "$file.previous" || fail "无法保存配置快照。"
backup_replaced=yes
if [[ "$2" == "$4" ]]; then
  committed=yes
  print -r -- saved
  exit 0
fi
mv -f "$dir/prior" "$file.bak" || fail "未能备份，原配置已保留。"
if ! mv -f "$dir/next" "$file"; then
  [[ "$current" != "$old" ]] || /bin/unlink "$file.bak"
  fail "保存失败，原配置仍在使用。"
fi
if [[ "$current" != "$new" ]] && ! mv -f "$dir/network" "$helper"; then
  if [[ "$current" == "$old" ]]; then
    /bin/unlink "$file"
    /bin/unlink "$file.bak"
  else
    mv -f "$file.bak" "$file" || fail "请从上一版备份恢复规则。"
  fi
  fail "配置读取组件未更新，原任务仍在使用。"
fi
committed=yes
print -r -- saved
