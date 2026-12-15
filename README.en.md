# NetSwitch 5.5 for macOS (technical preview)

[简体中文](https://github.com/SJDream/NetSwitch#readme) | [繁體中文](README.zh-Hant.md) | **English**

NetSwitch routes groups of websites and IPv4 destinations over Wi-Fi, USB-C Ethernet and an iPad USB hotspot. Use all three networks or any pair. NetSwitch periodically resolves the domains in your rules and withdraws dedicated routes when a network disconnects. The interface supports English, Simplified Chinese and Traditional Chinese.

[First run](#local-configuration) · [Display language](#change-the-display-language) · [Control panel](#control-panel) · [SMB shares](#bind-an-smb-share-to-a-network) · [Networks by group](#choose-a-network-for-each-group) · [Network settings](#unmatched-traffic) · [Build and test](#build-and-test)

<p align="center">
  <img src="docs/screenshots/overview-en.png" width="532" alt="NetSwitch overview showing iPad USB as the default network, Demo-Office online and the workfiles share mounted">
</p>

In this example, the Mac connects to the internet through **iPad USB** and reaches the file server through **Demo-Office**. Choose **Default Network** to change the default connection. Open **Routing Settings** at the top right to set the network for each group.

The setup window below is from 5.0. The other screenshots show the same controls in 4.9. All use sample accounts, networks and mount states.

**5.5 (Build 24)** adds [DNS fallback](#use-dns-from-each-groups-network). To upgrade from Build 23, open **Routing Settings → Edit Rules** in the new app. Press ⌘S without editing, choose **Update Services…** and authorize the update. This preserves your settings, check intervals and existing backups.

**5.5 (Build 23)** lets you [choose Wi-Fi, Ethernet or USB tethering for each group](#choose-a-network-for-each-group). Use all three connections or any pair. This preview also includes [IPv4 address and private subnet rules](#route-ipv4-addresses-and-private-subnets) and remembers the last network selected for SMB shares.

> **[Download NetSwitch 5.5 preview (Build 24)](https://github.com/SJDream/NetSwitch/releases/tag/v5.5.0-preview.2)** for macOS 12 or later on Apple silicon or Intel. Under **Assets**, choose `NetSwitch-5.5-Build24-macOS-universal.zip`.
>
> **Use your existing Mac account.** No special username, UID or source build is required. Installing the background jobs requires administrator approval. The app is ad hoc signed and has not been notarized by Apple, so macOS may block it. Verify the SHA-256 on the release page or [build from source](#build-and-test).

## Change the display language

In the bottom-left corner of the overview, open the menu next to the globe and choose **简体中文** (Simplified Chinese), **繁體中文** (Traditional Chinese) or **English**. The window and menus update immediately. NetSwitch remembers the choice for your macOS account.

- **System Default** is the initial setting. NetSwitch uses the first supported language in your macOS preferences and falls back to Simplified Chinese. Reopen the app after changing your system language.
- **Looking for the menu?** From Routing Settings or Hosts, click **Overview**. If the menu is unavailable, let the current operation finish and close any open dialog.
- Built-in groups and the original WeChat and WeCom preset names follow the display language. Custom names, Wi-Fi names, domains, routing rules and share bindings keep their saved values. Finder, permission prompts and system errors may use the macOS language.

## When to use NetSwitch

| Situation | What NetSwitch does |
| --- | --- |
| You need an office share while using a hotspot. | Checks the network assigned to the share and the actual outgoing interface, then maintains a host route to the file server. |
| Your ERP system, ZenTao instance, documentation site or design tool changes IP addresses. | Resolves the group's domains periodically and routes eligible destinations through the network selected for that group. |
| You unplug the hotspot, leave the office or connect Ethernet. | Removes routes that no longer match the group's network. macOS picks an available connection for ordinary traffic. Internal services still require a working path to the private network. |
| You want to eject a share for the rest of this session. | Keeps your auto-mount preference and pauses automatic reconnection after you eject the volume from the panel. |
| You want to review a change first. | Shows the impact before applying a change. You can cancel, preview group edits or restore the previous saved configuration. |

## Local configuration

1. Unzip the app and move it to a stable location such as Applications. Open it. Setup shows the current account, UID and detected Wi-Fi interfaces. A single interface is selected automatically.
2. Choose a known network under **Initial Wi-Fi scope** or keep **Any Wi-Fi**. This sets the first three built-in Wi-Fi groups. You can edit them individually later. Without Wi-Fi, you can still change the default network and configure wired shares.
3. Click **Authorize & Install…** and approve the macOS administrator prompt. If you cancel, click **Set Up…** at the top right of Overview to retry. Installation leaves your default network unchanged and does not connect any shares.

<p align="center">
  <img src="docs/screenshots/setup-en.png" width="434" alt="First-run setup showing the Demo account, detected Wi-Fi interface and initial group scope">
</p>

**After setup** both automatic routing and auto-mount are off. No shares are configured. Frequent Sites starts with `modao.cc` and six subdomains. Check the domains and Wi-Fi assignments in **Routing Settings** before enabling **Automatic Routing**. For SMB, select a network and click **Add…**.

**Upgrading from 5.1 through 5.4** — Open 5.5 to keep your existing lists. Authorize the routing helper update when you first save changed rules. To use each network’s DNS, select **Use DNS from each group’s network** under **Network & DNS** and save.

**Upgrading from 5.0** — Move 5.5 to its permanent location and open it. Click **Update Services** in the overview and authorize the update for each account with installed services. Refresh to confirm that the update prompt disappears.

**Multiple accounts and upgrades** — Each account installs its own jobs and keeps separate rules, shares and language preferences. Only the active console account adds routes. The previous account withdraws its routes on subsequent checks. Network order, routes and hosts still affect the whole Mac. Setup refuses to overwrite existing files or take over the old system job. For a customized deployment, keep using the matching build until you plan a migration. Avoid running two routing services at once.

## Control panel

The right side of each row shows the current state. NetSwitch explains the impact before you toggle a switch and refreshes the status afterward.

| Control | What it does |
| --- | --- |
| Automatic Routing | Manages dedicated routes for sites and apps. Turning it off removes the public and private routes created for groups and extra detection. Mounted volumes stay available, and the background job can still maintain private routes for bound shares, including manual-only shares. |
| Shares by Network | Choose a registered or detectable network. Click **Add** or **Settings** to enter an SMB address and check interval. The menu selects which network's settings you see. |
| Auto-mount | Sets the selected network's connection preference. A mounted volume stays mounted when you turn this off. |
| Share switch | Connects through Finder on the assigned network or asks Finder to eject the volume. A busy volume stays mounted. |
| Default Network | Choose one enabled service with a usable address and gateway. The refresh button or ⌘R updates the list, the current default route and all three switches. |
| Routing Settings | Press `⌘,` to manage groups, domains, IP rules, unmatched traffic, route checks and DNS intervals. |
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

1. Under **Shares by Network**, choose a network. The development build remembers the last network you selected for your macOS account, including a known Wi-Fi network that is offline. If it drops out of the list, Overview displays another available network and restores your choice when it reappears. You can select a known Wi-Fi network offline. Ethernet and USB services must be online the first time you register them. You can edit saved networks offline and connect manually once they are online.
2. Click **Add** or **Settings**. Enter the address and check interval. Known Wi-Fi networks use their read-only system names. Give other networks unique labels. Use a private IPv4 address and a single share name, such as `smb://192.168.50.20/workfiles`. The name can contain up to 80 characters. Start with an ASCII letter, digit or underscore. Subsequent characters can also include periods and hyphens. Finder manages credentials.
3. Optionally enable **Mount automatically when this network connects**. Click **Review** and authorize the save. Saving reloads the routing job. The login mount job starts when at least one binding uses auto-mount. You can register up to 32 networks with one share each. To remove a binding, clear **Use share on this network** and save. Eject the volume before changing its address or removing the binding.
4. A share connects only on the network you assign. Choosing **Any Wi-Fi** for websites leaves share bindings unchanged.

Wi-Fi bindings match the system SSID exactly, including case. Names can repeat across locations, so choose trusted networks and verify the server's identity. For Ethernet and USB, NetSwitch checks the interface, gateway and gateway hardware signature supplied by macOS. Registration requires that signature. A new gateway, USB port or network configuration may require registering the service again.

**Auto-mount and sign-in** — NetSwitch skips connections while the screen is locked or the display is asleep. It waits at least 15 seconds after wake and after first detecting a matching network, then connects silently on the next scheduled check. macOS can use an existing session or available Keychain credentials. Manual and automatic connections share a lock so only one request per share can run at a time.

Press ⌘R to refresh the overview. If you see **Sign in required** or **Paused**, turn on the share switch to connect manually. Only manual connections can prompt for credentials. Cancelling sign-in pauses auto-mount for this network session. Automatic requests time out after 45 seconds and manual ones after 3 minutes. Once the service observes a network disconnect, reconnecting resets the attempt count.

The background job maintains the private host route while the network matches, even with website routing off. If two networks simultaneously match the same server IP, it avoids creating conflicting routes. Before connecting automatically, it checks the outgoing interface and TCP port 445. Ejecting from the panel pauses auto-reconnect for the current network session. Turn the share switch back on to reconnect immediately. When the network disconnects, NetSwitch withdraws its route and leaves the Finder volume mounted. Multiple bindings for one SMB address refer to the same macOS volume.

## Choose a network for each group

1. Connect Ethernet or turn on Personal Hotspot and connect your iPad with a USB data cable. Choose **Default Network** in the overview for ordinary traffic. Editing groups leaves the system service order unchanged.
2. Open **Routing Settings**, select **Frequent Sites** or another routed group, then click **Route via…**. Choose Wi-Fi, USB Ethernet or iPad USB and click **Update Draft**. The menu lists macOS service names and interfaces. To move only some sites, create a group, choose its network and move those domains out of the original group.
3. Press ⌘S, review and authorize the save, then enable **Automatic Routing**. Existing Wi-Fi selections and SMB bindings are preserved.

| Connections | Example default | Group settings |
| --- | --- | --- |
| All three | iPad USB | Business sites on Ethernet, a second group on Wi-Fi |
| Wi-Fi and Ethernet | Wi-Fi | Business sites on Ethernet |
| Wi-Fi and hotspot | iPad USB | Business sites on Wi-Fi |
| Ethernet and hotspot | iPad USB | Business sites on Ethernet |

To use two out of three connected networks, assign the default and all active groups to those two. To exclude Wi-Fi, also set **Unmatched traffic** to **System default**. The third adapter stays enabled and macOS may use it on disconnect. A single connection uses one path.

- Ethernet and tethering options require an active service with an IPv4 address and router. NetSwitch saves the service ID and distinguishes interfaces even when they share a gateway. Disconnecting withdraws that group’s routes on the next check. Reconnecting restores them. Select the service again if you replace the adapter or recreate the service. Check the network before using the same adapter at another location.
- Each destination IP can have one dedicated route. Default-network exceptions win, followed by online Ethernet or tethering services in ascending service ID order, then Wi-Fi. Review flags repeated targets. Different names can resolve to the same IP, so keep sites sharing an address in the same group.
- Compare the interface from `route -n get <destination IPv4>` with the one in the menu. Existing address filters still apply.

## Choose Wi-Fi for a group

The screenshots below show the previous Wi-Fi menu. In 5.5 click **Route via…** and select Wi-Fi to adjust its scope.

<p align="center">
  <img src="docs/screenshots/wechat-en.png" width="938" alt="WeChat group enabled with 105 domains and an Any Wi-Fi button at the top right">
</p>

To use the rules only at home and at work, choose **Selected Wi-Fi** and check both networks. Leave the bottom checkbox clear to apply this selection to WeChat alone.

<p align="center">
  <img src="docs/screenshots/wifi-en.png" width="494" alt="WeChat Wi-Fi picker with Home and Demo-Office selected and the option to update other groups unchecked">
</p>

### Save your selection

1. Open **Routing Settings**, choose a group such as Frequent Sites, Modao or WeChat, click **Route via…** and choose Wi-Fi.
2. **Any Wi-Fi** uses the current wireless network, including public networks. New groups and newly added WeChat presets start here. With **Selected Wi-Fi**, search known networks by keyword and select one or more entries. Selections persist across searches and appear first when you reopen the picker. Cancel to discard the selection.
3. By default, only this group changes. **Apply this selection to all Wi-Fi groups** replaces the Wi-Fi selection for all Wi-Fi groups, including disabled ones. Each group's on/off state and all default-network groups are preserved.
4. Click **Update Draft**, then **Review**. Confirm and authorize the save in macOS. The first save using the new selection format upgrades the routing component and backs up the old configuration and network selection. Installing the updated app alone leaves active routes in place.

Choose 1–16 networks per group. The rule uses the gateway of whichever selected Wi-Fi network the Mac is already connected to. You control which network the Mac joins. An unknown or unselected SSID fails to match a restricted group. Both modes fall back to the system default when Wi-Fi lacks a usable IPv4 gateway. Another enabled group may match the same IP. Default-network priority, Google exclusions and mainland China IPv4 filtering still apply. Configure SMB shares separately. Choose networks you trust because their gateways may resolve the group's domains.

NetSwitch reads saved network names using `networksetup -listpreferredwirelessnetworks <interface>`. Wi-Fi passwords stay private. Click **Identify Wi-Fi** to request macOS Location Services access. NetSwitch uses this permission only to read the current SSID through CoreWLAN. Until macOS can identify it, name-based bindings wait and Any Wi-Fi remains available. Wi-Fi matching uses the SSID independently of gateway IP and hardware addresses.

The background job runs the signed app's read-only `--wifi-key` command as the logged-in user and receives a fixed-length hash of the name. If the command lacks permission, Launch Services starts the app once without a window to read the name. The app caches hashes of the configuration identifier and name for up to 90 seconds. A change of identifier invalidates the cache immediately.

If you move the app, reopen it from its new location to update the local reader path. Rules store selected network names in reversible Base64. Review your rules after forgetting a network in macOS.

## Unmatched traffic

Open **Routing Settings** and click **Network & DNS** at the bottom left. The screenshot shows view mode with unmatched traffic following the system default. To change the policy or [adjust check intervals](#adjust-check-intervals), click **Edit Rules** at the bottom right, preview the changes and authorize the save.

<p align="center">
  <img src="docs/screenshots/network-en.png" width="938" alt="Network settings showing the system default for unmatched traffic, a 10-second route check and DNS intervals of 30 seconds and 5 minutes">
</p>

- **System default** is the initial setting and applies to older configurations and resets. NetSwitch handles enabled groups and bound shares. Direct client IPs identified by the WeChat and WeCom presets also count as matches. macOS handles everything else according to system routes, VPNs and other software.
- **Prefer Wi-Fi for other mainland IPv4 traffic** checks the current user's app connection endpoints at each route check. A destination must appear in both mainland China address lists and pass the Google and default-network exclusions. This option applies on any Wi-Fi regardless of group selections. Detection stops when you disable automatic routing or disconnect Wi-Fi. It examines endpoints only.
- Routing applies to the destination IP, so other services sharing that address can also be affected. The job sees connections as they open or after they connect. A short first connection can finish before detection. Long-lived connections may need to reconnect. IPv6, overseas addresses and addresses of uncertain origin follow system routing.

With extra detection enabled, a public IPv4 connection can still qualify after you disable its app group or leave the group's selected network. To stop the extra checks, select **System default** and save. Default-network groups exclude named domains, their resolved IPs and explicit IP rules. Other connections from the same app are evaluated separately.

## Use DNS from each group’s network

This option was introduced in 5.3 (Build 21) and is off by default. The older screenshots above omit it. Apps using the macOS resolver can get CDN addresses from the DNS server of each group’s network. Actual speed depends on the network and service.

1. Open **Routing Settings → Network & DNS → Edit Rules** and select **Use DNS from each group’s network**. Limit groups to trusted networks before enabling it.
2. Press ⌘S, review and authorize the save. This also updates a recognized older routing helper. With automatic routing on, the helper checks names at the existing intervals. Wi-Fi domain rules with this option need 5.3 or later. Ethernet and USB hotspot bindings require 5.5 or later.
3. Check the resolver with `scutil --dns`, the address with `dscacheutil -q host -a name app.example.com` and the interface with `route -n get <IPv4>`. Substitute your hostname and address. Clear the checkbox and save to revert.

- With the option enabled, the helper tries the first reachable IPv4 DNS server on the group's interface. Starting with Build 24, if a lookup yields no A records or only virtual addresses in `198.18.0.0/15`, it tries a second reachable DNS server already configured on that interface. Private and mixed replies do not trigger this retry. No extra setting is required.
- If neither server provides an answer beyond virtual addresses, the helper queries the system default DNS. This may send the name over your default network. Public IPv4 addresses must pass both mainland address lists, Google protections and default-network exclusions before the group can route them. DNS and HTTPS may use different interfaces. The helper adds no public resolver, pins no CDN address and leaves global DNS, hosts and IPv6 routes unchanged.
- The helper registers a temporary macOS resolver only for an on-interface server whose A records all pass the filters and have NetSwitch routes on that interface. System fallback supplies route candidates only. The next scheduled lookup retries the primary server. Default-network groups and hosts entries retain priority.
- macOS also applies a resolver to descendants of the registered name. A child explicitly assigned to the default network prevents registration of its parent. Wildcard discovery and route creation still use only known names. Prefer precise hostnames.
- The helper withdraws affected rules at the relevant check when the server is unavailable, a lookup fails, the network disconnects or a rule stops matching. Turning automatic routing off clears its temporary resolvers. Fallback happens on checks, not on each request. Browser Secure DNS, proxies, caches, open connections and rotating CDN answers can affect results.

## Hosts and DNS

Click **Hosts…** at the bottom of the overview or **Hosts & DNS** in the app menu to open `/etc/hosts`. The editor accepts regular UTF-8 files up to 1 MB. Enter an IPv4 or IPv6 address followed by one or more hostnames on each line. Comments are supported. Keep both `127.0.0.1 localhost` and `::1 localhost`. Press ⌘S to preview, confirm and authorize the write as an administrator.

- Before saving, NetSwitch checks for external changes. It preserves permissions, prepares a new file in the same directory and replaces the original atomically. The first successful save creates `/private/etc/hosts.netswitch.bak`. **Load Backup** puts that copy in the editor. Save again to apply it.
- A successful save runs `dscacheutil -flushcache` and `killall -HUP mDNSResponder`, then requests another check from the loaded routing job. **Flush DNS** uses the saved file and keeps your draft and connection open. On this page, ⌘R reloads the file and prompts before discarding a draft. If you see **Saved, but DNS flush failed**, retry the flush separately.
- The routing service introduced in 4.8 uses local hosts entries first and skips external DNS for names already mapped there. Private and IPv6 mappings stay outside public Wi-Fi host routing. A running job may pick up changes on the next cycle. Browsers with separate DNS, proxies, app caches and persistent connections may need a refresh or reconnect.

## Manage groups

**New Group** and **Edit Group** share an icon picker with 204 icons. Browse by category or search in Chinese or English, for example with `Server`, `Palette`, `Wi-Fi` or `VPN`. Press Return to pick the first result. Your choice persists when switching categories or clearing the search. Click **New Group** or **Update Draft**, then preview and save.

The original 12 system icons retain their identifiers. The other 192 icons cover networking, collaboration, development and AI, storage, media and design, security, business and everyday use. They ship offline with the app. Edit configurations using these icons in version 4.2 or later. [Lucide icons](https://lucide.dev/icons/) · [lucide-static 0.468.0](https://www.npmjs.com/package/lucide-static/v/0.468.0) · [License and attribution](resources/Lucide/LICENSE.txt)

1. Open **Routing Settings** and click **New Group** at the bottom of the sidebar. Enter a name, pick an icon and routing policy, and choose whether to enable the group. Press Return to add it to the draft or Esc to cancel.
2. Enter one hostname, wildcard, HTTP(S) URL, IPv4 address or private subnet per line. Saving keeps only the host part of URLs, ignores case and skips blank lines. Press ⌘F to search groups, domains and IPs.
3. Click **Review** or press ⌘S. Review, confirm and authorize the save. Group creation, text edits and switch changes stay in the draft until you save. Active background jobs read the configuration on the next check. Persistent connections may need to reconnect.
4. Rename custom groups, change icons or policies, or delete groups. In edit mode, clear the search field and drag groups to reorder them, or right-click to move them up or down. Order affects display only. Confirm removal from the draft or cancel editing before saving. To undo a saved change, load **Load Backup**, review the draft and save it.

| Group | Routing behavior |
| --- | --- |
| Frequent Sites and custom routed groups | Route specified private addresses and eligible mainland China public IPv4 addresses when the selected network is available. WeChat and WeCom presets also check client connections. |
| Modao and Modao AI | Resolve domains and apply explicit IP rules only while the corresponding client is running. Cached results may persist for roughly ten minutes after the last lookup, even after the client quits. |
| Default Network and custom groups using that policy | The default network takes priority. The preview lists duplicate domains and overlapping IP rules. At runtime the service also excludes IPv4 addresses resolved for these domains. |

You can toggle the four built-in groups and edit their domains and IP rules. Their names and positions are fixed. Choose a network for each of the first three. The fourth stays on the system default. Disabling a group preserves its rules. Google protections always apply. Overseas or unclassified public addresses and IPv6 addresses use the system default. Other websites and apps can share a destination IP, and other enabled groups can still match it.

Create up to 64 custom groups with unique names of up to 32 UTF-16 code units each. All groups, including disabled groups, share a limit of 512 rules and 48,000 configuration bytes. Each expanded hostname, IP address or subnet counts once. Empty groups are allowed. Before preview, NetSwitch flags duplicates within a group, protected domains in routed groups, invalid domains and malformed IP rules.

### Route IPv4 addresses and private subnets

In 5.4 (Build 22), open **Routing Settings → Edit Rules** and choose or create a group. For example, create a LAN group, choose **Selected Wi-Fi**, select trusted networks and enter `192.168.*.*` on the right. Press ⌘S, review and authorize the save. With **Automatic Routing** on, the next route check applies the rule. Checks run every 10 seconds by default. Initial settings contain no IP rules. New groups default to **Any Wi-Fi**, which includes public networks.

| One entry per line | What it matches |
| --- | --- |
| `192.168.50.21` or `http://192.168.50.21:8080/` | One IPv4 address on all ports. Individual public IPv4 addresses are also accepted. |
| `192.168.*.*` or `10.20.30.*` | Use consecutive trailing wildcards for whole octets. These examples match `192.168.0.0/16` and `10.20.30.0/24` respectively. |
| `172.16.0.0/12` or `10.20.30.128/25` | CIDR notation requires the network address. After saving, /8, /16 and /24 appear as wildcards and /32 appears as a single IP. |

- Subnets must fall entirely inside `10.0.0.0/8`, `172.16.0.0/12` or `192.168.0.0/16`. Public subnets, IPv6, loopback, link-local and multicast addresses are unsupported. Individual public IPs still need to pass both mainland China address lists and Google exclusions. IP rules skip DNS and work with extra detection off.
- Mix domains and addresses in one group. Press ⌘F and search for a full IP to find a matching subnet. **Expand Domains** affects only domain wildcards. For an exception, add the IP to an enabled **Default Network** group.
- NetSwitch uses subnet routes and splits them around exceptions. It preserves directly connected networks and excludes bound SMB servers. If splitting would require more than 1,024 private routes, the service skips private group routing for that check. The selected gateway must be able to reach the destination. VPNs and more specific routes may affect the outgoing interface. Check it with `route -n get 192.168.50.21`. Deleting a rule, disabling its group or disconnecting from the selected network withdraws routes that no longer match.

### Combine subdomains with a wildcard

Version 5.2 (Build 20) adds wildcard rules under **Routing Settings → Edit Rules**. On older installations, saving a domain change upgrades the routing script with administrator approval. Existing lists stay as they are until you edit them.

1. Add `*.weixin.qq.com` on its own line in a group. This combines known subdomains such as `mp.weixin.qq.com` and `long.open.weixin.qq.com`. List `weixin.qq.com` separately to include it. Use one leading `*.` followed by at least two domain labels.
2. Press ⌘S to review the count and the full list. Matches come from built-in sites, app and messaging presets, and names previously saved or currently entered in this group. Even presets you have not added can supply matches. Keep the exact `mp.weixin.qq.com` rule if that is the only site you want.
3. Confirm the save. Use ⌘F to find a saved member and jump to its wildcard. To remove individual names, click **Expand Domains** while editing, edit the list and save the exact names.

DNS cannot enumerate all subdomains. The service periodically resolves the reviewed names only. To include a new hostname, enter it alongside the wildcard in the same group and save. Empty matches and overlapping wildcards within a group trigger a validation message. Default-network priority, Google protection, Wi-Fi scope and IP filtering still apply.

### WeChat and WeCom

Open **Routing Settings** in view mode. When both presets are missing, click **Add WeChat & WeCom**. If one is missing, the button offers that preset alone. The button disappears once both are saved. Rename and save any custom group with a conflicting name first. Preview, confirm and authorize the save as a macOS administrator. You can toggle, rename, reorder, delete and re-add each preset independently. Client detection depends on the preset's identity, so use the preset button to create a group with process matching.

- The presets contain 105 WeChat entries and 57 WeCom entries covering 154 distinct hostnames. By default, NetSwitch queries system DNS and the selected gateway in batches at the app and default-network interval. Enabling per-network DNS applies the policy above. Domain rules can apply even when the client is closed. [Preset list](resources/messaging.json)
- With automatic routing enabled, the group active and the selected network available, each route check examines the current user's main and helper processes under the client installation paths. The job reads remote IPv4 endpoints only. Direct IPs are temporary. NetSwitch withdraws their routes when a later check finds neither a connection nor a DNS match. Deleting a domain still allows the client connection to match by IP. Disable the group or choose the default-network policy to stop that preset's process checks. Global extra detection, if enabled, continues across apps.
- Both mainland China address lists, Google protections and default-network exclusions apply. Overseas addresses, addresses of uncertain origin, IPv6, LAN addresses and virtual proxy addresses are excluded from new host routes. New connections are the most predictable. A first short connection, a persistent session or a destination inside a proxy tunnel may keep its original route. Other apps using the same IP can also be affected.

### Restore routing settings

Click **Edit Rules** and choose one of the following actions. Both replace the current draft. Preview and confirm the save to apply it. Share bindings, mount intervals, system network service order and hosts entries are managed separately.

- **Load Backup** loads the groups, network bindings, Wi-Fi selections, unmatched traffic policy, route interval and DNS intervals from before the last save. NetSwitch keeps one previous version. A legacy rules-only backup uses the current check interval.
- **Reset Defaults** loads four enabled built-in groups. The first three use Any Wi-Fi and the fourth uses the default network. The draft loses custom groups, restores the system default for unmatched traffic and resets intervals to 10 seconds for routes and 30 and 300 seconds for DNS.

### Configuration compatibility

Settings with any Ethernet or USB hotspot binding use v6 and require 5.5 or later. Without a binding, the existing formats apply. The default policy uses v3. Extra detection alone uses v4 (`cn`). Per-network DNS uses v5 (`dns` or `cn-dns`). Versions v3 through v6 support dedicated `ip` rows. IP rules without Ethernet or hotspot bindings require 5.4 or later. Wi-Fi groups record `any` or selected network identifiers and encoded names. When reading v1, v2 or v3 backups, NetSwitch maps the implicit office selection and legacy `office` marker to `Demo-Office` and `DEMO-LAB`. It preserves other selected networks and existing Any Wi-Fi choices. Restored configurations continue to use name-based matching. Changing only the check interval preserves the rules file.

Existing custom builds can still use a local `.local/profile.json` at build time. The public app does not read this file or import earlier deployments automatically.

## Adjust check intervals

For route checks and the two DNS intervals, open **Routing Settings → Network & DNS → Edit Rules**. Click **Review** or press ⌘S. For a share, select its network in the overview, open **Settings** and click **Review** after editing. Confirm and authorize either save. For manual entries, use whole seconds from 5 to 3600, with digits only and no leading zeros.

| Setting | Initial value | Effect |
| --- | --- | --- |
| Route check interval | 10 seconds | Checks network matches, updates or removes dedicated routes and resolves domains when due. Longer intervals can delay fallback after a network disconnects. |
| Share check interval | 20 seconds | Applies when auto-mount is on. Auto-mount pauses when sign-in is required. Other mount failures retry at least 10 minutes apart and pause after three consecutive failures. |
| Site & group DNS | 30 seconds | Choose 30, 60, 120 or 300 seconds for Frequent Sites and ordinary custom routed groups. |
| App & default DNS | 300 seconds | Choose 60, 120, 300 or 600 seconds for Modao, Modao AI, the messaging presets and default-network rules. |

The mount job wakes at the greatest common divisor of the enabled intervals, with a minimum of 5 seconds. At each wake it checks which networks are due. An interval that falls between wake times waits for the next run. The two launchd jobs each use their own `StartInterval`. Sleep or an earlier run still in progress can delay execution. DNS lookups become eligible on their own schedule, but the job checks them only during a route check. With 60-second route checks, a 30-second website DNS interval typically means a lookup at the next 60-second check.

When you change only the route interval, NetSwitch verifies the old value and reloads a job only if it is loaded and its interval changed. With `RunAtLoad`, a reload triggers an immediate check. Disabled jobs use the new interval the next time you enable them. Interval-only changes preserve domain configuration, mounted shares and switch states. If loading fails, NetSwitch attempts to restore the previous value and load state. You can also use **Load Backup** to preview and save the previous groups and route interval.

## Build and test

Run these commands as a regular user in the project root. You need macOS, Xcode Command Line Tools, system Python 3 and the macOS network icons. The Python scripts use the standard library. The build targets both arm64 and x86_64, sets macOS 12 as the minimum version and signs the app locally with an ad hoc signature.

| Command | Purpose |
| --- | --- |
| `make` | Generate embedded data, compile, sign and verify the app in the project root. Keep an identical build in place and back up the previous app before replacing a changed build. |
| `make verify` | Rebuild in a temporary directory and compare files against the existing app. Toolchain or system icon updates can affect results. |
| `make test` | Check language resources, scripts and property lists. Simulate independent switches, share bindings, fallback routes, configuration migration and failure recovery in temporary directories. |
| `make test-ui` | Open test windows with simulated data to verify language switching, control widths, saved rules, all three switches, network selection, groups, search, drafts and confirmations. System settings stay isolated from the tests. |
| `make status` | Shows `setup-required` before installation. After setup it prints the routing and mount job states, two legacy `no` placeholders and the default interface. Check Overview for individual shares. |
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

Connect shares from Overview. The legacy shortcut in `tools/` is for matching custom builds only.

## Background components and maintenance

Replace `<UID>` with the numeric ID of the logged-in account. The root-owned configuration directory grants access to that account. Deleting the app leaves installed jobs in place.

| Example path | Purpose |
| --- | --- |
| `/Library/LaunchDaemons/local.netswitch.u<UID>.routes.plist` | System routing job |
| `/Library/PrivilegedHelperTools/local.netswitch.u<UID>-network` | Routing program generated by `scripts/config-gen.py` and invoked by the system job |
| `~/Library/LaunchAgents/local.netswitch.u<UID>.mount.plist` | Current user's auto-mount job |
| `~/Library/Application Support/NetSwitchSupport/u<UID>/netswitch-mount` | Mount program for the login session |
| `/private/var/db/local.netswitch.u<UID>/config.device` | Wi-Fi interface chosen during setup. |
| `/private/var/db/local.netswitch.u<UID>/config.rules` and its `.bak` | Standalone rules and previous saved rules. Share-only mode can also initialize this file. |
| `/private/var/db/local.netswitch.u<UID>/config.rules.previous` | Previous groups, check interval, domains and DNS intervals used for restoration |
| `/private/var/db/local.netswitch.u<UID>/config.shares`, `.bak` | Empty at install. The previous version is backed up when you save changes. |
| `/private/var/run/local.netswitch.u<UID>.routes.smb` | Destinations, gateways and interfaces for share routes added by NetSwitch, used to verify and remove routes after a network change |
| `/private/var/db/local.netswitch.u<UID>/config.share-only` | Marker for maintaining private share routes with public routing off |
| `/private/etc/hosts` and `/private/etc/hosts.netswitch.bak` | System hostname mappings and the single backup created by NetSwitch. A DNS flush alone skips backup creation. |
| `/private/var/db/local.netswitch.u<UID>/config.*-prefixes` | Mainland China and Google address caches. If any cache is missing, empty or at least seven days old, public routing pauses while private share routing continues. |
| `/private/var/run/local.netswitch.u<UID>.routes*` | Runtime route records, caches and locks |

Use the app's settings for routine changes. When saving rules, the app verifies the installed routing script, backs up the old rules and upgrades the routing component as needed. Mount program upgrades follow the share configuration workflow. The generator reads the project's domain lists for the initial configuration. The installer checks known versions by SHA-256. The launchd templates support validation, while installed property lists determine actual intervals.

Edit source files directly and regenerate build outputs. When changing generators or backend code, maintain compatibility with deployed hashes and update migration logic. The installed background jobs require their own update after recompilation.

## Before publishing

Publish only reviewed Git files. Keep the working directory, `.git/`, `.local/`, `.build/`, `archive/`, local app bundles and diagnostic snapshots private. They may contain machine-specific settings, network records or earlier builds. Run `make check-public` and review `git diff --cached`, `git var GIT_AUTHOR_IDENT` and `git var GIT_COMMITTER_IDENT` before committing. Automated checks cover common patterns. Review logs, screenshots and metadata manually for personal details, internal domains and network information.

For maintenance and release procedures, see the [project guidelines](AGENTS.md) and [developer handoff](HANDOFF.md).
