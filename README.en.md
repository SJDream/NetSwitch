# NetSwitch 4.9 for macOS

[简体中文](https://github.com/SJDream/NetSwitch#readme) | [繁體中文](README.zh-Hant.md) | **English**

NetSwitch supports Simplified Chinese, Traditional Chinese and English. Use a USB hotspot for internet access while your Mac stays connected to office Wi-Fi for selected websites and SMB shares. NetSwitch periodically resolves the domains in your rules and removes dedicated routes when you leave a matching network.

[Display language](#change-the-display-language) · [Control panel](#control-panel) · [SMB shares](#bind-an-smb-share-to-a-network) · [Wi-Fi by group](#choose-wi-fi-for-a-group) · [Network settings](#unmatched-traffic) · [Build and test](#build-and-test)

<p align="center">
  <img src="docs/screenshots/overview-en.png" width="532" alt="NetSwitch overview showing iPad USB as the default network, Demo-Office online and the workfiles share mounted">
</p>

In this example, the Mac connects to the internet through **iPad USB** and reaches the file server through **Demo-Office**. Choose **Default Network** to change the default connection. Open **Routing Settings** at the top right to choose which sites use Wi-Fi.

These screenshots show the English interface in NetSwitch 4.9 with sample networks, addresses and mount status.

> **Before you start**
>
> For all three interface languages, [build version 4.9 (Build 17) from source](#build-and-test). Frequent Sites starts with seven domains. The published 4.8 preview supports Simplified Chinese only and uses the earlier labels and sample list.
>
> The [4.8 technical preview (Build 16)](https://github.com/SJDream/NetSwitch/releases/tag/v4.8.0-preview.1) requires an Apple silicon Mac running macOS 12 or later. It checks for the sample account `sampleuser` (UID 501) and shows an alert before quitting on other accounts. Live routing also requires matching network interfaces and installed background jobs. See [Local configuration](#local-configuration) for deployment details. You can run the offline tests directly from source.

## Change the display language

In the bottom-left corner of the overview, open the menu next to the globe and choose **简体中文** (Simplified Chinese), **繁體中文** (Traditional Chinese) or **English**. The window and menus update immediately. NetSwitch remembers the choice for your macOS account.

- **System Default** is the initial setting. NetSwitch uses the first supported language in your macOS preferences and falls back to Simplified Chinese. Reopen the app after changing your system language.
- **Looking for the menu?** From Routing Settings or Hosts, click **Overview**. If the menu is unavailable, let the current operation finish and close any open dialog.
- Built-in groups and the original WeChat and WeCom preset names follow the display language. Custom names, Wi-Fi names, domains, routing rules and share bindings keep their saved values. Finder, permission prompts and system errors may use the macOS language.

## When to use NetSwitch

| Situation | What NetSwitch does |
| --- | --- |
| You need an office share while using a hotspot. | Checks the network assigned to the share and the actual outgoing interface, then maintains a host route to the file server. |
| Your ERP system, ZenTao instance, documentation site or design tool changes IP addresses. | Resolves the group's domains periodically and routes eligible destinations through the Wi-Fi network selected for that group. |
| You unplug the hotspot, leave the office or connect Ethernet. | Removes routes that no longer match the group's Wi-Fi selection. macOS picks an available connection for ordinary traffic. Internal services still require a working path to the private network. |
| You want to eject a share for the rest of this session. | Keeps your auto-mount preference and pauses automatic reconnection after you eject the volume from the panel. |
| You want to review a change first. | Shows the impact before applying a change. You can cancel, preview group edits or restore the previous saved configuration. |

## Local configuration

The repository uses `sampleuser` (UID 501), `en0`, `/Users/sampleuser/Projects/NetSwitch` and `local.netswitch` as examples. Legacy rules migrate to `Demo-Office` and `DEMO-LAB`. The sample share is `smb://192.168.50.20/workfiles`. In a clean build, **Frequent Sites** starts with `modao.cc` and six of its subdomains. Rebuilding preserves saved rules.

1. To try the tests and build the app, run `make test` and `make build`. The sample app checks the login name and UID at launch.
2. To adapt an existing installation, create `.local/profile.json` in the project root. Map sample strings to local values. Three optional keys add sites to the initial list, one hostname per key. The build skips any of `erp.example.com`, `issues.example.com` and `doc.example.com` that you omit. The example below adds one site. Also check the account, paths, interfaces, service identifiers, SSIDs, shares and hashes of installed scripts. Keep passwords and tokens out of this file.

   ```json
   {
     "erp.example.com": "erp.example.org"
   }
   ```

3. Build and test through `make`. With a profile present, the build replaces matching file names and contents in a temporary copy, using case-sensitive, longest-first matching. It removes the copy when finished. Use only trusted mappings because values become part of executable code. Both `.build/` and the app bundle in the project root can contain local information.
4. On a Mac with compatible background jobs installed, open the app and check the default network, each group's Wi-Fi selection and the share bindings. New Wi-Fi groups default to any Wi-Fi. New shares default to manual connection. Enable automatic mounting only on trusted networks. Installation and reloading of background jobs are separate from building and testing.

## Control panel

Double-click `网络分流开关.app` in the project root. The right side of each row shows its current state. NetSwitch explains the impact before you toggle a switch and refreshes the status afterward.

| Control | What it does |
| --- | --- |
| Automatic Routing | Manages dedicated routes for sites and apps. Turning it off removes the public routes managed by NetSwitch. Mounted volumes stay available, and the background job can still maintain private routes for bound shares, including manual-only shares. |
| Shares by Network | Choose a registered or detectable network. Click **Add** or **Settings** to enter an SMB address and check interval. The menu selects which network's settings you see. |
| Auto-mount | Sets the selected network's connection preference. A mounted volume stays mounted when you turn this off. |
| Share switch | Connects through Finder on the assigned network or asks Finder to eject the volume. A busy volume stays mounted. |
| Default Network | Choose one enabled service with a usable address and gateway. The refresh button or ⌘R updates the list, the current default route and all three switches. |
| Routing Settings | Press `⌘,` to manage groups, domains, unmatched traffic, route checks and DNS intervals. |
| Hosts… | View or edit the system hosts file, or flush the DNS cache independently. |
| Close Window | Closing the last window (⌘W) quits the panel, just like **Quit NetSwitch** (⌘Q). Background jobs continue, and service order and mounted volumes persist. The app asks before discarding unsaved routing or hosts edits. Use ⌘M to minimize the panel. |

### How the default network works

After you authorize a change, NetSwitch uses macOS SystemConfiguration to move the selected service to the top of the current network location. Other services retain their relative order. The choice applies to the entire Mac and persists across restarts. If the preferred service disconnects, macOS can use another available service.

Switching can briefly interrupt connections. VPNs, specific routes and differences in IP protocol support can change which interface carries traffic. The menu shows the detected default route. A service can appear in the list even if it cannot reach the internet.

For example, select **iPad USB**, then enable automatic routing and auto-mount. Eligible work sites and shares can use office Wi-Fi while other connections follow the system default. Select **Wi-Fi** to give that service first priority again.

### Bind an SMB share to a network

To connect a share only at the office, select the office Wi-Fi network and click **Settings**. This example enables automatic mounting on `Demo-Office` with a 20-second check interval. New bindings start in manual mode.

<p align="center">
  <img src="docs/screenshots/share-en.png" width="464" alt="Demo-Office share settings showing the SMB address, a 20-second check interval and automatic mounting enabled">
</p>

1. Under **Shares by Network**, choose a network. You can select a known Wi-Fi network offline. Ethernet and USB services must be online the first time you register them. You can edit saved networks offline and connect manually once they are online.
2. Click **Add** or **Settings**. Enter the address and check interval. Known Wi-Fi networks use their read-only system names. Give other networks unique labels. Use a private IPv4 address and a single share name, such as `smb://192.168.50.20/workfiles`. The name can contain up to 80 characters. Start with an ASCII letter, digit or underscore. Subsequent characters can also include periods and hyphens. Finder manages credentials.
3. Optionally enable **Mount automatically when this network connects**. Click **Review** and authorize the save. Saving reloads the routing job. The login mount job starts when at least one binding uses auto-mount. You can register up to 32 networks with one share each. To remove a binding, clear **Use share on this network** and save. Eject the volume before changing its address or removing the binding.
4. Shares have their own network bindings, independent of the **Any Wi-Fi** setting for websites. When upgrading with both `Demo-Office` and `DEMO-LAB` saved in macOS, you can migrate once. Each inherits the sample workfiles address, auto-mount preference and interval. Existing custom bindings take precedence. Other networks start without a share. The first confirmed save writes a separate binding table and updates the routing and login mount scripts. Group resets and restores preserve the table.

Wi-Fi bindings match the system SSID exactly, including case. Names can repeat across locations, so choose trusted networks and verify the server's identity. For Ethernet and USB, NetSwitch checks the interface, gateway and gateway hardware signature supplied by macOS. Registration requires that signature. A new gateway, USB port or network configuration may require registering the service again.

The background job maintains the private host route while the network matches, even with website routing off. If two networks simultaneously match the same server IP, it avoids creating conflicting routes. Before connecting automatically, it checks the outgoing interface and TCP port 445. Ejecting from the panel pauses auto-reconnect for the current network session. Turn the share switch back on to reconnect immediately. When the network disconnects, NetSwitch withdraws its route and leaves the Finder volume mounted. Multiple bindings for one SMB address refer to the same macOS volume.

## Choose Wi-Fi for a group

Select **WeChat** in the sidebar to see its preset domains. The **Any Wi-Fi** button at the top right shows that the group can apply on any wireless network. Click it to narrow the selection.

<p align="center">
  <img src="docs/screenshots/wechat-en.png" width="938" alt="WeChat group enabled with 105 domains and an Any Wi-Fi button at the top right">
</p>

To use the rules only at home and at work, choose **Selected Wi-Fi** and check both networks. Leave the bottom checkbox clear to apply this selection to WeChat alone.

<p align="center">
  <img src="docs/screenshots/wifi-en.png" width="494" alt="WeChat Wi-Fi picker with 家里 (Home) and Demo-Office selected and the option to update other groups unchecked">
</p>

### Save your selection

1. Open **Routing Settings**, choose a group such as Frequent Sites, Modao or WeChat, and click the Wi-Fi button at the top right. It shows **Any Wi-Fi** or the number of selected networks, such as **Wi-Fi (2)**.
2. **Any Wi-Fi** uses the current wireless network, including public networks. New groups and newly added WeChat presets start here. With **Selected Wi-Fi**, search known networks by keyword and select one or more entries. Selections persist across searches and appear first when you reopen the picker. Cancel to discard the selection.
3. By default, only this group changes. **Apply this selection to all Wi-Fi groups** replaces the Wi-Fi selection for all Wi-Fi groups, including disabled ones. Each group's on/off state and all default-network groups are preserved.
4. Click **Update Draft**, then **Review**. Confirm and authorize the save in macOS. The first save using the new selection format upgrades the routing component and backs up the old configuration and network selection. Installing the updated app alone leaves active routes in place.

Choose 1–16 networks per group. The rule uses the gateway of whichever selected Wi-Fi network the Mac is already connected to. You control which network the Mac joins. An unknown or unselected SSID fails to match a restricted group. Both modes fall back to the system default when Wi-Fi lacks a usable IPv4 gateway. Another enabled group may match the same IP. Default-network priority, Google exclusions and mainland China IPv4 filtering still apply. Configure SMB shares separately. Choose networks you trust because their gateways may resolve the group's domains.

NetSwitch reads saved network names using `networksetup -listpreferredwirelessnetworks en0`. Wi-Fi passwords stay private. Click **Identify Wi-Fi** to request macOS Location Services access. NetSwitch uses this permission only to read the current SSID through CoreWLAN. Until macOS can identify it, name-based bindings wait and Any Wi-Fi remains available. Wi-Fi matching uses the SSID independently of gateway IP and hardware addresses.

The background job runs the signed app's read-only `--wifi-key` command as the logged-in user and receives a fixed-length hash of the name. If the command lacks permission, Launch Services starts the app once without a window to read the name. The app caches hashes of the configuration identifier and name for up to 90 seconds. A change of identifier invalidates the cache immediately.

Keep the app in its project location. If you move it, update `backend/known-wifi.zsh`, rebuild and redeploy the background components. Saved rules store selected network names locally in reversible Base64. When you forget a network in macOS, review and remove any obsolete rules.

## Unmatched traffic

Open **Routing Settings** and click **Network & DNS** at the bottom left. The screenshot shows view mode with unmatched traffic following the system default. To change the policy or [adjust check intervals](#adjust-check-intervals), click **Edit Rules** at the bottom right, preview the changes and authorize the save.

<p align="center">
  <img src="docs/screenshots/network-en.png" width="938" alt="Network settings showing the system default for unmatched traffic, a 10-second route check and DNS intervals of 30 seconds and 5 minutes">
</p>

- **System default** is the initial setting and applies to older configurations and resets. NetSwitch handles enabled groups and bound shares. Direct client IPs identified by the WeChat and WeCom presets also count as matches. macOS handles everything else according to system routes, VPNs and other software.
- **Prefer Wi-Fi for other mainland IPv4 traffic** checks the current user's app connection endpoints at each route check. A destination must appear in both mainland China address lists and pass the Google and default-network exclusions. This option applies on any Wi-Fi regardless of group selections. Detection stops when you disable automatic routing or disconnect Wi-Fi. It examines endpoints only.
- Routing applies to the destination IP, so other services sharing that address can also be affected. The job sees connections as they open or after they connect. A short first connection can finish before detection. Long-lived connections may need to reconnect. IPv6, overseas addresses and addresses of uncertain origin follow system routing.

With extra detection enabled, a public IPv4 connection can still qualify after you disable its app group or leave the group's selected network. To stop the extra checks, select **System default** and save. Default-network groups exclude named domains and their resolved IPs. Other connections from the same app are evaluated separately.

## Hosts and DNS

Click **Hosts…** at the bottom of the overview or **Hosts & DNS** in the app menu to open `/etc/hosts`. The editor accepts regular UTF-8 files up to 1 MB. Enter an IPv4 or IPv6 address followed by one or more hostnames on each line. Comments are supported. Keep both `127.0.0.1 localhost` and `::1 localhost`. Press ⌘S to preview, confirm and authorize the write as an administrator.

- Before saving, NetSwitch checks for external changes. It preserves permissions, prepares a new file in the same directory and replaces the original atomically. The first successful save creates `/private/etc/hosts.netswitch.bak`. **Load Backup** puts that copy in the editor. Save again to apply it.
- A successful save runs `dscacheutil -flushcache` and `killall -HUP mDNSResponder`, then requests another check from the loaded routing job. **Flush DNS** uses the saved file and keeps your draft and connection open. On this page, ⌘R reloads the file and prompts before discarding a draft. If you see **Saved, but DNS flush failed**, retry the flush separately.
- The routing service introduced in 4.8 uses local hosts entries first and skips external DNS for names already mapped there. Private and IPv6 mappings stay outside public Wi-Fi host routing. A running job may pick up changes on the next cycle. Browsers with separate DNS, proxies, app caches and persistent connections may need a refresh or reconnect.

## Manage groups

**New Group** and **Edit Group** share an icon picker with 204 icons. Browse by category or search in Chinese or English, for example with `Server`, `Palette`, `Wi-Fi` or `VPN`. Press Return to pick the first result. Your choice persists when switching categories or clearing the search. Click **New Group** or **Update Draft**, then preview and save.

The original 12 system icons retain their identifiers. The other 192 icons cover networking, collaboration, development and AI, storage, media and design, security, business and everyday use. They ship offline with the app. Edit configurations using these icons in version 4.2 or later. [Lucide icons](https://lucide.dev/icons/) · [lucide-static 0.468.0](https://www.npmjs.com/package/lucide-static/v/0.468.0) · [License and attribution](resources/Lucide/LICENSE.txt)

1. Open **Routing Settings** and click **New Group** at the bottom of the sidebar. Enter a name, pick an icon and routing policy, and choose whether to enable the group. Press Return to add it to the draft or Esc to cancel.
2. Enter one fully qualified domain per line on the right, or paste HTTP(S) URLs. Saving extracts hostnames, discards paths and ports, ignores case and skips blank lines. Press ⌘F to search groups and domains.
3. Click **Review** or press ⌘S. Review, confirm and authorize the save. Group creation, text edits and switch changes stay in the draft until you save. Active background jobs read the configuration on the next check. Persistent connections may need to reconnect.
4. Rename custom groups, change icons or policies, or delete groups. In edit mode, clear the search field and drag groups to reorder them, or right-click to move them up or down. Order affects display only. Confirm removal from the draft or cancel editing before saving. To undo a saved change, load **Load Backup**, review the draft and save it.

| Group | Routing behavior |
| --- | --- |
| Frequent Sites and custom Wi-Fi groups | Route matching mainland China IPv4 addresses when the selected Wi-Fi is available. Ordinary custom groups match by domain. WeChat and WeCom presets also check client connections. |
| Modao and Modao AI | Resolve enabled domains while the corresponding client is running. Cached results may persist for roughly ten minutes after the last lookup, even after the client quits. |
| Default Network and custom groups using that policy | The default network takes priority when a domain or resolved IP matches both policies. The preview lists domains duplicated across policies. |

You can toggle the four built-in groups and edit their domains. Their names, policies and positions are fixed. Disabling a group preserves its domains. Google protections always apply. Overseas, unclassified and IPv6 addresses use the system default. Other websites and apps can share a destination IP, and other enabled groups can still match it.

Create up to 64 custom groups with unique names of up to 32 UTF-16 code units each. All groups, including disabled groups, share a limit of 512 domain entries and 48,000 configuration bytes. Empty groups are allowed. Before preview, NetSwitch flags duplicates within a group, protected domains in Wi-Fi groups, invalid domains and literal IP addresses.

### WeChat and WeCom

Open **Routing Settings** in view mode. When both presets are missing, click **Add WeChat & WeCom**. If one is missing, the button offers that preset alone. The button disappears once both are saved. Rename and save any custom group with a conflicting name first. Preview, confirm and authorize the save as a macOS administrator. You can toggle, rename, reorder, delete and re-add each preset independently. Client detection depends on the preset's identity, so use the preset button to create a group with process matching.

- The presets contain 105 WeChat entries and 57 WeCom entries covering 154 distinct hostnames. NetSwitch queries system DNS and the selected Wi-Fi gateway in batches at the app and default-network interval. Domain rules can apply even when the client is closed. [Preset list](resources/messaging.json)
- With automatic routing enabled, the group active and Wi-Fi in scope, each route check examines the current user's main and helper processes under the client installation paths. The job reads remote IPv4 endpoints only. Direct IPs are temporary. NetSwitch withdraws their routes when a later check finds neither a connection nor a DNS match. Deleting a domain still allows the client connection to match by IP. Disable the group or choose the default-network policy to stop that preset's process checks. Global extra detection, if enabled, continues across apps.
- Both mainland China address lists, Google protections and default-network exclusions apply. Overseas addresses, addresses of uncertain origin, IPv6, LAN addresses and virtual proxy addresses are excluded from new host routes. New connections are the most predictable. A first short connection, a persistent session or a destination inside a proxy tunnel may keep its original route. Other apps using the same IP can also be affected.
- Use **Load Backup** to load the configuration from before the update. The upgraded background component can read restored legacy rules. Use the 4.8 or later control panel after upgrading it.

### Restore routing settings

Click **Edit Rules** and choose one of the following actions. Both replace the current draft. Preview and confirm the save to apply it. Share bindings, mount intervals, system network service order and hosts entries are managed separately.

- **Load Backup** loads the groups, Wi-Fi selections, unmatched traffic policy, route interval and DNS intervals from before the last save. NetSwitch keeps one previous version. A legacy rules-only backup uses the current check interval.
- **Reset Defaults** loads four enabled built-in groups from the app. Frequent Sites includes any domains added at build time. In the sample build, Frequent Sites, Modao and Modao AI use `Demo-Office` and `DEMO-LAB`. The fourth group uses the default network. The reset removes WeChat, WeCom and other custom groups from the draft. Unmatched traffic returns to the system default, route checks to 10 seconds and DNS intervals to 30 and 300 seconds. New groups still default to Any Wi-Fi.

### Configuration compatibility

The default policy uses format v3. Enabling extra detection writes v4 with `cn` on the first line. Wi-Fi groups record `any` or selected network identifiers and encoded names. When reading v1, v2 or v3 backups, NetSwitch maps the implicit office selection and legacy `office` marker to `Demo-Office` and `DEMO-LAB`. It preserves other selected networks and existing Any Wi-Fi choices. Restored configurations continue to use name-based matching. Changing only the check interval preserves the rules file.

When upgrading from 4.6 or 4.7, the overview offers **Update Services** if it detects a valid share table and compatible older scripts. Authorize the update to verify the installed versions and replace the routing and mount scripts while retaining groups, share bindings and backups.

## Adjust check intervals

For route checks and the two DNS intervals, open **Routing Settings → Network & DNS → Edit Rules**. Click **Review** or press ⌘S. For a share, select its network in the overview, open **Settings** and click **Review** after editing. Confirm and authorize either save. For manual entries, use whole seconds from 5 to 3600, with digits only and no leading zeros.

| Setting | Initial value | Effect |
| --- | --- | --- |
| Route check interval | 10 seconds | Checks Wi-Fi matches, updates or removes dedicated routes and resolves domains when due. Longer intervals can delay fallback after Wi-Fi disconnects. |
| Share check interval | 20 seconds | Applies when auto-mount is on. After asking Finder to connect, the job waits at least 10 minutes before another automatic attempt. |
| Site & Wi-Fi DNS | 30 seconds | Choose 30, 60, 120 or 300 seconds for Frequent Sites and ordinary custom Wi-Fi groups. |
| App & default DNS | 300 seconds | Choose 60, 120, 300 or 600 seconds for Modao, Modao AI, the messaging presets and default-network rules. |

The mount job wakes at the greatest common divisor of the enabled intervals, with a minimum of 5 seconds. At each wake it checks which networks are due. An interval that falls between wake times waits for the next run. The two launchd jobs each use their own `StartInterval`. Sleep or an earlier run still in progress can delay execution. DNS lookups become eligible on their own schedule, but the job checks them only during a route check. With 60-second route checks, a 30-second website DNS interval typically means a lookup at the next 60-second check.

When you change only the route interval, NetSwitch verifies the old value and reloads a job only if it is loaded and its interval changed. With `RunAtLoad`, a reload triggers an immediate check. Disabled jobs use the new interval the next time you enable them. Interval-only changes preserve domain configuration, mounted shares and switch states. If loading fails, NetSwitch attempts to restore the previous value and load state. You can also use **Load Backup** to preview and save the previous groups and route interval.

## Build and test

Run these commands as a regular user in the project root. You need macOS, Xcode Command Line Tools, system Python 3 and the macOS network icons. The Python scripts use the standard library. The build targets the current Mac's architecture, sets macOS 12 as the minimum version and signs the app locally with an ad hoc signature.

| Command | Purpose |
| --- | --- |
| `make` | Generate embedded data, compile, sign and verify the app in the project root. Keep an identical build in place and back up the previous app before replacing a changed build. |
| `make verify` | Rebuild in a temporary directory and compare files against the existing app. Toolchain or system icon updates can affect results. |
| `make test` | Check language resources, scripts and property lists. Simulate independent switches, share bindings, fallback routes, configuration migration and failure recovery in temporary directories. |
| `make test-ui` | Open test windows with simulated data to verify language switching, control widths, saved rules, all three switches, network selection, groups, search, drafts and confirmations. System settings stay isolated from the tests. |
| `make status` | Read the public routing status, login mount job, workfiles mount, Wi-Fi host route to `192.168.50.20` and default interface. The second item covers the entire login job. The third and fourth check the sample workfiles target. See the overview for other bindings. |
| `make diagnostics` | Compile the optional native network diagnostic tool. Running network checks is a separate step. |

After the first build, run `make verify`. Before distributing a bundle, run `codesign --verify --deep --strict 网络分流开关.app` on the exact copy you plan to ship and inspect it for embedded local configuration.

You can close the project and Terminal while using the app. If the panel was open during a rebuild, click **Close Window** and reopen the new version.

## Project layout

| Location | Contents |
| --- | --- |
| `AGENTS.md`, `HANDOFF.md` | [Contribution guidelines](AGENTS.md) and [developer handoff and deployment checks](HANDOFF.md), in Chinese |
| `resources/` | Language resources, messaging presets, Lucide icon data and license |
| `src/` | Objective-C and AppKit control panel, sidebar, rules model and app metadata |
| `backend/` | Address filtering, DNS resolution, mount scripts, switches and configuration I/O |
| `launchd/` | Sample jobs for route checks every 10 seconds and mount checks every 20 seconds |
| `scripts/` | Rule generators, signing and packaging scripts invoked by the Makefile |
| `tests/` | Offline simulations and UI tests |
| `tools/` | Manual share connection script and optional network diagnostics |
| `docs/` | [Sample domains and routing rules](docs/墨刀与墨刀AI-WiFi分流清单.md). Use the app to check the active configuration before editing. |
| `.build/` | Generated headers, scripts, test binaries, previews and diagnostics. Ignored by Git. |
| `archive/` | Pre-migration sources, apps, historical builds, test archives and later build backups. Ignored by Git. |

Run `./tools/连接内网共享盘.command --check` for a read-only check of the sample workfiles binding and outgoing interface. Test login and file access separately. Double-click the script to have the app verify the binding and route, then open the share in Finder when they match. The script relies on existing routes. The optional `tools/connection_check.py` visits configured URLs and gathers local connection statistics when you run it manually.

## Background components and maintenance

These paths use the sample configuration. For an existing installation, match the account, service identifiers and file paths to the build. The app stores live network settings outside its bundle.

| Example path | Purpose |
| --- | --- |
| `/Library/LaunchDaemons/local.netswitch.routes.plist` | System routing job |
| `/Library/PrivilegedHelperTools/local.netswitch-network` | Routing program generated by `scripts/config-gen.py` and invoked by the system job |
| `~/Library/LaunchAgents/local.netswitch.mount.plist` | Current user's auto-mount job |
| `~/Library/Application Support/NetSwitchSupport/netswitch-mount` | Mount program for the login session |
| `/private/var/db/local.netswitch.rules` and its `.bak` | Standalone rules and previous saved rules. Share-only mode can also initialize this file. |
| `/private/var/db/local.netswitch.rules.previous` | Previous groups, check interval, domains and DNS intervals used for restoration |
| `/private/var/db/local.netswitch.shares` and its `.bak` | Per-network share settings created on the first confirmed save, with the previous version retained on subsequent saves |
| `/private/var/run/local.netswitch.routes.smb` | Destinations, gateways and interfaces for share routes added by NetSwitch, used to verify and remove routes after a network change |
| `/private/var/db/local.netswitch.share-only` | Marker for maintaining private share routes with public routing off |
| `/private/etc/hosts` and `/private/etc/hosts.netswitch.bak` | System hostname mappings and the single backup created by NetSwitch. A DNS flush alone skips backup creation. |
| `/private/var/db/local.netswitch.*-prefixes` | Mainland China and Google address caches. If any cache is missing, empty or at least seven days old, public routing pauses while private share routing continues. |
| `/private/var/run/local.netswitch.routes*` | Runtime route records, caches and locks |

Use the app's settings for routine changes. When saving rules, the app verifies the installed routing script, backs up the old rules and upgrades the routing component as needed. Mount program upgrades follow the share configuration workflow. The generator reads the project's domain lists for the initial configuration. The installer checks known versions by SHA-256. The launchd templates support validation, while installed property lists determine actual intervals.

Edit source files directly and regenerate build outputs. When changing generators or backend code, maintain compatibility with deployed hashes and update migration logic. The installed background jobs require their own update after recompilation.

## Before publishing

Publish only reviewed Git files. Keep the working directory, `.git/`, `.local/`, `.build/`, `archive/`, local app bundles and diagnostic snapshots private. They may contain machine-specific settings, network records or earlier builds. Run `make check-public` and review `git diff --cached`, `git var GIT_AUTHOR_IDENT` and `git var GIT_COMMITTER_IDENT` before committing. Automated checks cover common patterns. Review logs, screenshots and metadata manually for personal details, internal domains and network information.

For maintenance and release procedures, see the [project guidelines](AGENTS.md) and [developer handoff](HANDOFF.md).
