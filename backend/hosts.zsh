emulate -R zsh
export PATH=/usr/bin:/bin:/usr/sbin:/sbin LC_ALL=C
umask 077
setopt pipefail
fail() { print -u2 -r -- "$1"; exit 1; }
(( EUID == 0 )) && [[ "$(stat -f %u /dev/console)" == 501 ]] || fail '请使用 sampleuser 登录并授权。'
file=/private/etc/hosts
backup="$file.netswitch.bak"
base=/private/var/run/local.netswitch.routes
digest() { /usr/bin/shasum -a 256 "$1" | awk '{print $1}'; }
valid_file() { [[ -f "$1" && ! -L "$1" && "$(stat -f %u "$1")" == 0 && "$(stat -f %l "$1")" == 1 ]]; }
work=''
token=''
cleanup() {
  if [[ -n "$work" ]]; then
    local item
    for item in next prior; do [[ ! -f "$work/$item" ]] || /bin/unlink "$work/$item"; done
    /bin/rmdir "$work"
  fi
  [[ -z "$token" || ! -e "$token" ]] || /bin/unlink "$token"
}
trap cleanup EXIT
zmodload zsh/system || fail '无法加载文件锁。'
: >> "$base.hosts-lock" && zsystem flock -t 3 -f fd "$base.hosts-lock" || fail '另一项 hosts 操作正在进行。'
if [[ "$1" == save ]]; then
  [[ $# == 4 && "$2" =~ '^[0-9a-f]{64}$' && "$3" =~ '^[0-9a-f]{64}$' && "$4" == /* ]] || fail '保存参数无效。'
  valid_file "$file" && [[ "$(digest "$file")" == "$2" ]] || fail 'hosts 已被其他程序修改。请重新读取后再保存。'
  [[ ! -L "$backup" ]] && { [[ ! -e "$backup" ]] || valid_file "$backup"; } || fail '备份路径异常。'
  work=$(mktemp -d /private/etc/.netswitch-hosts.XXXXXXXX) || fail '无法创建暂存目录。'
  cp -p "$file" "$work/prior" && cp -p "$file" "$work/next" || fail '无法保留原文件权限和内容。'
  # Read the staged draft only as the console user. Never execute hosts text.
  /usr/bin/sudo -n -u '#501' /usr/bin/head -c 1048577 "$4" > "$work/next" || fail '无法读取草稿。'
  [[ -s "$work/next" && "$(stat -f %z "$work/next")" -le 1048576 && "$(digest "$work/next")" == "$3" ]] || fail '草稿校验失败。'
  valid_file "$file" && [[ "$(digest "$work/prior")" == "$2" && "$(digest "$file")" == "$2" ]] || fail 'hosts 已变化，未写入。'
  /bin/mv -f "$work/prior" "$backup" && /bin/mv -f "$work/next" "$file" || fail '写入失败，原文件未替换。'
  [[ "$(digest "$file")" == "$3" ]] || fail '写入后核对失败，请检查 hosts 和上一版备份。'
elif [[ "$1" != flush || $# != 1 ]]; then
  fail '操作无效。'
fi
dns=ok
/usr/bin/dscacheutil -flushcache >/dev/null 2>&1 || dns=failed
/usr/bin/killall -HUP mDNSResponder >/dev/null 2>&1 || dns=failed
routes=idle
job=system/local.netswitch.routes
if /bin/launchctl print "$job" >/dev/null 2>&1; then
  routes=pending
  token=$(mktemp "$base.dns.XXXXXXXX") && print -r -- "${token:t}" > "$token" &&
    [[ ! -d "$base.dns-generation" && ! -L "$base.dns-generation" ]] &&
    /bin/mv -f "$token" "$base.dns-generation" &&
    /bin/launchctl kickstart "$job" >/dev/null 2>&1 && routes=requested
fi
print -r -- "$dns $routes"
