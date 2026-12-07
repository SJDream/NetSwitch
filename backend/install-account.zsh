# First install only. All payloads come from the app, never from a writable
# staging directory. Existing jobs, configurations and backups are off limits.
emulate -R zsh
export PATH=/usr/bin:/bin:/usr/sbin:/sbin LC_ALL=C
umask 077
setopt pipefail
fail() { print -u2 -r -- "$1"; exit 1; }
uid=@UID@
home_dir=@HOME@
device=@WIFI@
prefix=local.netswitch.u$uid
db=/private/var/db/$prefix
helper=/Library/PrivilegedHelperTools/$prefix-network
daemon=/Library/LaunchDaemons/$prefix.routes.plist
support="$home_dir/Library/Application Support/NetSwitchSupport/u$uid"
agent="$support/netswitch-mount"
login_plist="$home_dir/Library/LaunchAgents/$prefix.mount.plist"
system_job=system/$prefix.routes
user_job=gui/$uid/$prefix.mount
console_ok() { (( EUID == 0 && uid > 0 )) && [[ "$(stat -f %u /dev/console)" == "$uid" ]]; }
console_ok || fail 'console'
account=$(id -nu "$uid") || fail 'account'
[[ "$account" =~ '^[a-zA-Z0-9_.-]+$' && "$home_dir" == /* && "$device" =~ '^(en[0-9]{1,4}|none)$' ]] || fail 'account'
as_user() { /usr/bin/sudo -n -H -u "#$uid" -- "$@"; }
digest() { /usr/bin/shasum -a 256 "$1" | awk '{print $1}'; }
decode() {
  print -rn -- "$1" | /usr/bin/base64 -D > "$2" && [[ "$(digest "$2")" == "$3" ]]
}
zmodload zsh/system || fail 'lock'
lock=/private/var/run/$prefix.setup-lock
: >> "$lock" && zsystem flock -t 3 -f lock_fd "$lock" || fail 'lock'
for f in "$helper" "$daemon" "$db" "$agent" "$login_plist"; do
  [[ ! -e "$f" && ! -L "$f" ]] || fail 'exists'
done
for job in "$system_job" "$user_job" system/local.netswitch.routes; do
  if launchctl print "$job" >/dev/null 2>&1; then fail 'conflict'; fi
done
# The old machine-wide daemon must not be activated alongside a new one.
[[ ! -e /Library/LaunchDaemons/local.netswitch.routes.plist ]] || fail 'legacy'
for dir in /Library/LaunchDaemons /Library/PrivilegedHelperTools; do
  [[ -e "$dir" ]] || mkdir -m 755 "$dir" || fail 'directory'
  [[ -d "$dir" && ! -L "$dir" && "$(stat -f %u "$dir")" == 0 ]] || fail 'directory'
done
work=$(mktemp -d /private/var/db/$prefix.setup.XXXXXXXX) || fail 'staging'
typeset -a created user_created disabled
committed=no
finish() {
  local f job
  if [[ "$committed" != yes ]]; then
    for f in "${user_created[@]}"; do as_user /bin/unlink "$f" || print -u2 rollback; done
    for f in "${(@Oa)created}"; do /bin/unlink "$f" || print -u2 rollback; done
    if [[ "$made_db" == yes ]]; then /bin/rmdir "$db" || print -u2 rollback; fi
    for job in "${disabled[@]}"; do launchctl enable "$job" || print -u2 rollback; done
  fi
  for f in helper agent system login rules shares device; do
    [[ ! -f "$work/$f" ]] || /bin/unlink "$work/$f"
  done
  /bin/rmdir "$work"
}
trap finish EXIT
decode '@HELPER_DATA@' "$work/helper" '@HELPER_SHA@' &&
  decode '@AGENT_DATA@' "$work/agent" '@AGENT_SHA@' &&
  decode '@ROUTES_PLIST_DATA@' "$work/system" '@ROUTES_PLIST_SHA@' &&
  decode '@MOUNT_PLIST_DATA@' "$work/login" '@MOUNT_PLIST_SHA@' &&
  decode '@SETUP_RULES_DATA@' "$work/rules" '@SETUP_RULES_SHA@' || fail 'payload'
/bin/zsh -fn "$work/helper" && /bin/zsh -fn "$work/agent" &&
  /usr/bin/plutil -lint "$work/system" "$work/login" >/dev/null || fail 'syntax'
print -r -- shares1 > "$work/shares" && print -r -- "$device" > "$work/device" || fail 'metadata'
chmod 755 "$work/helper" && chmod 644 "$work/"{system,rules,shares,device} || fail 'permissions'
# Root owns all saved rules. Only this account can traverse the directory.
mkdir -m 700 "$db" || fail 'database'
made_db=yes
chmod +a "user:$account allow search,readattr" "$db" || fail 'acl'
install_root() {
  /bin/ln "$1" "$2" || fail 'publish'
  created+=("$2")
}
install_user() {
  # The destination and all user-controlled path components are handled
  # without elevation. A hard link publishes a complete file without clobbering.
  as_user /bin/zsh -fc '
    umask 077
    mkdir -p "${1:h}" || exit 1
    tmp=$(mktemp "$1.XXXXXXXX") || exit 1
    trap '\''/bin/unlink "$tmp"'\'' EXIT
    cat > "$tmp" && chmod "$2" "$tmp" && /bin/ln "$tmp" "$1" || exit 1
  ' install "$2" "$3" < "$1" || fail 'user'
  user_created+=("$2")
  [[ "$(as_user /usr/bin/shasum -a 256 "$2" | awk '{print $1}')" == "$(digest "$1")" ]] || fail 'verify'
}
for job in "$system_job" "$user_job"; do
  policy=$(launchctl print-disabled "${job%/*}") || fail 'domain'
  if ! print -r -- "$policy" | awk -v name="\"${job##*/}\"" '$1==name && $3~/^(true|disabled|1)$/ {yes=1} END{exit !yes}'; then
    launchctl disable "$job" || fail 'disable'
    disabled+=("$job")
  fi
done
console_ok || fail 'console'
install_root "$work/rules" "$db/config.rules"
install_root "$work/shares" "$db/config.shares"
install_root "$work/device" "$db/config.device"
install_root "$work/helper" "$helper"
install_user "$work/agent" "$agent" 700
install_user "$work/login" "$login_plist" 600
install_root "$work/system" "$daemon"
console_ok && as_user /bin/test -r "$db/config.device" && as_user /bin/test -r "$db/config.rules" &&
  as_user /bin/test -r "$db/config.shares" || fail 'access'
committed=yes
print -r -- installed
