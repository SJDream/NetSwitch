# NetSwitch 项目交接

更新于 2026-12-15 · macOS 应用「网络分流开关」5.5 技术预览版 · Build 24

**接手起点**　请先看 [AGENTS.md](AGENTS.md) 和使用说明（[简体中文](README.md) | [繁體中文](README.zh-Hant.md) | [English](README.en.md)）。公开源码使用示例环境，实际部署状态要在目标 Mac 上核对。每次功能迭代同步更新三份使用说明和本文档。

## 5.5 DNS 异常回退 · Build 24

- **行为**　启用「按分流网络选择 DNS」后，[解析逻辑](backend/split-dns.zsh)逐个域名检查 A 记录。无回答或仅有 `198.18.0.0/15` 时，先尝试同一接口上第二台已配置、可达的 IPv4 DNS，再使用系统默认 DNS。私网结果及虚拟与非虚拟混合结果不会触发新重试。保留混合回答的全部地址用于判定是否发布临时解析器。未启用该选项时沿用旧策略。
- **选路**　[路由程序](backend/routes.zsh)在每个出口的缓存中记录解析服务器，主备列表变化会使旧缓存失效。系统回退的结果只进入该组候选，继续执行双地址库、Google 保护和默认网络排除，不会将系统 DNS 发布为该组的解析器。DNS 包和新建 HTTPS 连接的接口应分别验收。CDN 轮换与首次刷新期间可能暂走默认网络。
- **升级**　保留 Build 23 的路由和 DNS 模板以计算专用版及不同账户的旧版摘要。沿用 v3 至 v6 规则。从 Build 23 打开配置编辑后直接按 ⌘S，可以单独授权更新路由组件。校验旧版摘要、配置及定时任务后原子替换，保留两份配置恢复点。其他旧版仍按原升级方式处理。
- **验证与发布**　示例版通过 48 组离线检查、21 组 AppKit 检查及双架构构建、重建比对和签名验证。模拟覆盖虚拟与混合回答、私网、接口与解析器变更、默认网络优先、主 DNS 恢复、后台单独升级和恢复点保留。Build 24 对应 [v5.5.0-preview.2](https://github.com/SJDream/NetSwitch/releases/tag/v5.5.0-preview.2)，附件为 `NetSwitch-5.5-Build24-macOS-universal.zip`，采用临时签名，未经 Apple 公证。各设备部署与现场记录只保存在本机。后续需在有两台可达 DNS 的真实网络上验收备用解析器发布和切回。

## 5.5 分组出口与三网分流 · Build 23

- **设置入口**　[分组操作](src/GroupActions.h) 和[出口选择器](src/WiFiPicker.h) 支持给前三个系统分组及自定义分流组选择 Wi-Fi、以太网或 USB 蜂窝热点。Wi-Fi 范围批量修改仅影响 Wi-Fi 组。普通流量仍由概览的默认网络控制，额外大陆流量检测仍限定 Wi-Fi。任选两条时需核对默认网络、启用组及额外检测。共享盘策略独立。
- **配置及迁移**　[网络服务](src/NetworkServices.h) 读取当前在线、具有 IPv4 地址和网关的以太网服务，显示服务名与接口号。持久化键为 `net-<服务 UUID>`，重建服务需重新选择。存在服务绑定（含停用组）时，[界面](src/Groups.h) 与[后台](backend/rules-reader.zsh) 使用 v6，选项为 `standard`、`cn`、`dns` 或 `cn-dns`。没有服务绑定时继续写入 v3–v5。识别的旧版后台在首次授权保存已变更的分流规则时升级。[生成器](scripts/config-gen.py) 通过 5.4 快照重建旧版摘要，5.3 同样使用冻结的 DNS 模板。更改共用的 IP 校验、私网规划或其他脚本前需检查旧摘要。
- **运行行为**　[路由](backend/routes.zsh) 按服务隔离候选缓存，在统一提交前复查服务和配置。默认网络例外优先，同一目标由在线服务标识升序决定，Wi-Fi 最后。旧三列清单视为 Wi-Fi，新清单增加接口。刷新和手动关闭同时核对目标、网关、接口和静态路由标志。解析开启时按接口选择 DNS 并绑定源地址，所有出口的有效域名合并更新到临时解析规则。离线时撤回对应路由和临时解析，保留配置。切换后长连接可能要重建。
- **验证**　无本机配置的示例副本通过 `make test` 45 组离线检查、`make test-ui` 21 组 AppKit 检查、双架构构建、重建比对和严格签名验证。覆盖三网、三种双网、同网关换接口、断线恢复、域名冲突、不同接口共用 DNS、v6 保存及回退、旧版迁移和三语布局。路由增删及系统 DNS 写入使用模拟环境。
- **发布与待办**　Build 23 对应 [v5.5.0-preview.1](https://github.com/SJDream/NetSwitch/releases/tag/v5.5.0-preview.1)，附件为 `NetSwitch-5.5-macOS-universal.zip`。该版本合并 5.3 之后的共享盘选择修复和 5.4 的 IP 规则。发布包使用示例配置、临时签名，未经 Apple 公证。构建或下载应用不会替换运行中的系统后台。现场验收需授权保存测试分组，对照路由表和解析器验证实际出口，复查拔线、重连和关闭时的撤回。仍需 Intel 实机验证。

## 5.4 IPv4 地址与私网段 · Build 22

- **分组编辑**　在「查看与编辑配置 → 编辑配置」中可以混填域名、单个 IPv4、末尾连续整段星号和私网 CIDR。[IPv4Rules.h](src/IPv4Rules.h) 负责输入校验、规范化和包含关系。例子见[使用说明](README.md#按-ipv4-地址和私网段分流)。搜索完整地址会命中覆盖它的网段，展开域名保留 IP。预览提示默认网络优先的重叠部分，以及任意 Wi-Fi 下启用私网规则的风险。初始列表和默认 10 秒路由检查间隔不变。
- **保存与迁移**　[分组模型](src/Groups.h) 和[读取器](backend/rules-reader.zsh) 在 v3、v4、v5 内支持独立的 `ip` 行，如 `ip 192.168.0.0/16`。每个单地址或网段计一条，与展开后的域名共用 512 条、48,000 字节上限。IPv4 数值和前缀在两端校验，网段仅允许对齐的 RFC 1918 子网。旧版程序无法编辑含 IP 的规则。[生成器](scripts/config-gen.py) 保留 5.3 读取器、路由及清单快照，仅用来重建已知摘要。首次授权保存变更的规则可升级 5.1–5.3 的已知后台。
- **分流与撤回**　[IP 路由](backend/ip-routes.zsh) 按网络范围、分组状态和墨刀客户端状态逐轮匹配。IP 不进入 DNS 查询或候选缓存，公网单地址沿用大陆双库及 Google 保护。显式私网目标独立于公网库。较小的默认网络例外、默认域名的解析结果和共享盘绑定从私网段中扣除，保留直连网络。拆分超过 1,024 条时放弃本轮私网方案并撤回旧条目。[路由清单](backend/inventory.zsh) 归一化缩写前缀，刷新和手动停用都按目标、接口和原网关核对静态路由，独立共享盘清单保持不变。
- **已验证**　示例构建通过 `make test` 42 组离线检查、`make test-ui` 20 组 AppKit 检查、双架构构建、重建比对和严格签名校验。覆盖 5.3 升级与备份、混填及恢复、非法输入、三语控件宽度、网段搜索、例外拆分和超限、缓存、断网、换网、共享盘隔离和手动撤回。路由操作使用模拟表和临时文件。
- **部署与待办**　5.4 未单独发布，相关功能随 5.5 技术预览版交付。构建不会自动安装或切换系统后台。现场验收需在可信 Wi-Fi 下授权保存，对照实际路由表检查单地址、网段内外、默认例外及共享盘，切换 Wi-Fi 和关闭分流后复查撤回。还需在 Intel 实机验证。

## 5.5 收录的修复 · 共享盘网络选择

概览原先只在窗口对象中保存所选网络。关闭最后一个窗口会退出应用，下次启动会重新选择在线绑定或默认网络。[共享盘菜单](src/ShareActions.h) 现在把手动选择的网络标识写入当前用户的应用偏好 `NetSwitchSelectedShareNetwork`。重建菜单时优先按标识匹配，离线的已知网络也可恢复。所选网络暂时缺失时沿用原有回退逻辑，只有下一次手动选择才会更新偏好。

[面板回归测试](tests/check-panel.m) 从实际菜单选择离线 Wi-Fi，关闭窗口后启动独立进程验证恢复，并覆盖列表暂时缺项、空列表和网络重新出现。该用例在修复前复现重开后的选项丢失，修复后通过。示例构建通过 37 组离线检查及该回归用例，完整 AppKit 检查和应用重建校验也已通过。修复属于 5.3 预览版发布后的控制面板改动，后台组件沿用 Build 21。

## 5.3 按分流网络选择 DNS · Build 21

- **入口和兼容**　在「查看与编辑配置 → 网络与频率 → 编辑配置」勾选，默认关闭。三语界面支持变更预览、取消、恢复和预设导入。开启后使用 `v5 30 300 dns` 或 `v5 30 300 cn-dns`，数字取实际解析周期。关闭后沿用 v3/v4，旧规则无需预先转换。保留 5.2 的读取器和路由程序快照用于核对旧摘要，5.1 和 5.2 均可通过保存规则升级。
- **查询与发布**　[split-dns.zsh](backend/split-dns.zsh) 从 scoped DNS 选择首个路由接口与当前 Wi-Fi 一致的 IPv4 服务器。按网站和应用两个周期查询，沿用 hosts、SSID、默认网络和保护名单。查询仅跟踪请求名称及其 CNAME 链。缓存按网络、解析器、规则和刷新标记隔离。[routes.zsh](backend/routes.zsh) 在安装路由后再次核对网络，仅当全部 A 记录都由本工具经当前网关接管时才提交域名。
- **系统边界**　[dns-store.zsh](backend/dns-store.zsh) 以账户命名空间和所有权标记管理动态 State 域的 SupplementalMatchDomains，限制每批字节数和域名数，不写全局 DNS、搜索域、hosts 或持久化解析器。系统按后缀匹配，父域覆盖默认网络例外时跳过。手动停用、仅挂载、断网和规则失效时撤回。服务器故障在检查时回退，浏览器自选 DNS 或复用连接可能绕过策略。
- **验证**　示例构建通过 37 组离线检查和 17 组 AppKit 检查，双架构重建一致。覆盖 5.1/5.2 升级、v5 校验与恢复、DNS 选取、网卡不符、查询失败、缓存、混合地址、路由失败、父子域冲突、hosts、断网及第三方键保护。用系统工具在内存解析 512 个示例域名，数量和禁止追加搜索域标记正确。尚未在系统动态存储中实际写入规则。
- **交付范围**　[5.3 技术预览版](https://github.com/SJDream/NetSwitch/releases/tag/v5.3.0-preview.1) 对应附件 `NetSwitch-5.3-macOS-universal.zip`，适用于 macOS 12 及以上的 Apple 芯片和 Intel 机型。采用临时签名，未经 Apple 公证。构建不会替换已安装的服务。管理员授权保存后，需在真实双网环境核对系统解析器、浏览器新连接及换网撤回。

## 5.2 域名通配符 · Build 20

- **使用与范围**　在「查看与编辑配置 → 编辑配置」中输入 `*.weixin.qq.com`，预览新增或变化的匹配清单后确认。星号只占最左侧一段，可涵盖一层或多层子域名，不含后缀本身。三语界面支持搜索已保存的成员，并可用「展开为域名」将当前组转换为可编辑的明细草稿。现有规则保持原样。
- **实现**　[DomainPatterns.h](src/DomainPatterns.h) 从初始清单、微信和企业微信预设、按分组 ID 关联的原始快照和当前组输入中合并已知名称。自定义名称可另起一行补充。空匹配、同组通配符重叠、格式错误及受保护名称按策略拦截。DNS 无法枚举新子域名，未采集网络流量。恢复备份时使用该份快照的成员，分组重排不会串组。
- **存储与后台**　[Groups.h](src/Groups.h) 在 v3/v4 的普通 `host` 行之外支持 `host *.example.com api,docs.eu`。[规则读取器](backend/rules-reader.zsh) 只向解析流程传入通过复核的具体主机名。512 条上限按展开后数量计算，48,000 字节上限按保存文本计算。Wi-Fi 范围、应用触发、默认网络优先、hosts 覆盖和地址筛选沿用现有逻辑。已保存通配符的配置需使用 5.2 或更高版本管理。
- **兼容与分发**　[5.1 读取器](scripts/rules-reader-v51.zsh) 只用于重建旧路由脚本摘要，按账户及接口绑定后验证。首次保存变更的规则时可随管理员授权替换已知版本。只构建应用不会修改系统任务。[5.2 技术预览版](https://github.com/SJDream/NetSwitch/releases/tag/v5.2.0-preview.1) 使用附件 `NetSwitch-5.2-macOS-universal.zip`，支持 macOS 12 及以上的 Apple 芯片与 Intel 机型。采用临时签名，未经 Apple 公证。文件摘要以 GitHub 附件为准。
- **验证**　通用构建通过 35 组离线检查、16 组 AppKit 检查、双架构重建比对和严格签名检查。覆盖多层匹配、同名边界、精简和还原、预览、搜索、错误输入、默认优先、缓存撤回、旧版升级与未知版本拒绝。真实管理员保存、换网和实际 DNS 分流仍待现场验证。

## 5.1 共享盘静默挂载 · Build 19

- **原因与修复**　旧登录任务通过访达异步打开 SMB 地址，冷却期过后无法判断上次认证是否仍在等待，后台唤醒会累积请求。[ShareMount.h](src/ShareMount.h) 改用 NetFS，自动连接指定 `kNAUIOptionNoUI`，手动操作才允许系统登录界面。前台账户、锁屏、显示器和唤醒时间在探测前及自动挂载前各核对一次。应用按已保存的绑定再次校验网络和实际出口，完成后核对挂载表。
- **并发与失败**　[share-session.zsh](backend/share-session.zsh) 按当前用户、启动会话、服务器和忽略大小写的共享名加文件锁，覆盖手动、自动及弹出操作。[share-agent.zsh](backend/share-agent.zsh) 按绑定原子记录状态。首次匹配和唤醒后至少等 15 秒，下一次到期时再连接。自动请求上限 45 秒，手动 180 秒。认证错误、取消和弹出暂停本次接入的自动尝试，其他挂载失败至少相隔 600 秒，累计 3 次暂停。检测到网络断开时清除绑定状态。用户可在概览按 ⌘R 查看状态或手动重连。
- **升级**　5.0 用户在概览点「更新后台…」并授权。保留 [5.0 挂载脚本片段](scripts/mount-v50.zsh) 用于重建每个账户的旧摘要。仅升级版本时保留已停用的路由任务。新旧脚本按摘要校验，未知版本拒绝覆盖。已安装任务和发布应用各自有版本，单独更换应用后需完成后台升级。
- **验证范围**　通用版通过 32 组离线检查、15 组 AppKit 检查、双架构构建和重建比对。覆盖 45 次模拟后台唤醒、并发锁、认证暂停、取消、失败上限、换网、旧版升级及未知脚本拒绝。真实整夜睡眠、不同 SMB 服务器的钥匙串行为和 Intel 实机仍需现场验证。
- **分发**　[5.1 技术预览版](https://github.com/SJDream/NetSwitch/releases/tag/v5.1.0-preview.1) 的附件为 `NetSwitch-5.1-macOS-universal.zip`，支持 macOS 12 及以上，使用临时签名，未经 Apple 公证。发布摘要以 GitHub 附件为准。

## 5.0 通用版 · Build 18

- **首次使用**　[三语说明](README.md#本机配置)和 [5.0 技术预览版](https://github.com/SJDream/NetSwitch/releases/tag/v5.0.0-preview.1) 配套。公开构建兼容 Apple 芯片和 Intel，最低 macOS 12。启动时从系统取得当前登录账户、UID、主目录和 Wi-Fi 接口。首次设置可选一个已知网络或默认的「任意 Wi-Fi」，应用于前三个内置分组。取消后从概览「开始设置…」重试。安装后两个任务均停用，初始共享盘为空。配置页恢复初始值时前三组回到「任意 Wi-Fi」。
- **构建与隔离**　[scripts/portable.py](scripts/portable.py) 将现有后台组装成运行时模板。[AccountRuntime.h](src/AccountRuntime.h) 分别处理数值、接口、shell 和 XML 参数，并按实际内容计算脚本及任务摘要。每个 UID 拥有独立的任务标识、配置目录、路由记录和挂载程序。当前控制台账户可以添加路由，其他账户的任务只撤回本身记录的路由。hosts、网络优先级和路由表仍为系统共享。应用移动后重新打开，更新当前用户的 Wi-Fi 读取路径，后台仅以该用户身份执行读取。
- **安装与升级**　[首次设置](src/AccountSetup.h) 确认后请求管理员授权。[安装事务](backend/install-account.zsh) 核对前台 UID、任务冲突、脚本与 plist 及内容摘要，在系统侧建立按账户限制访问的配置目录，用户侧降权写入。已存在的目标不覆盖，失败时撤销本次文件和任务策略。旧版专用部署请继续保留原应用和配置。包含旧账户或服务标识映射的本机专用构建沿用原有后台，公开构建禁止带入本机映射。修改生成器时需验证已安装脚本的摘要兼容性。删除应用本身不会移除任务。
- **验证范围**　干净源码通过 30 组离线检查、15 组 AppKit 检查及重建比对。[账户测试](tests/check-account.m) 和[模拟安装](tests/test-account.py) 覆盖第二账户、接口变化、授权编译、取消、重复安装、损坏载荷、回滚、规则保存和挂载绑定。三张首次设置图来自模拟账户，已逐张核对画面、元数据和摘要。Apple 芯片上已用普通账户实际启动通用包，核对首次设置、取消、概览和再次进入。没有安装或重载真实后台。管理员授权落盘、重启、快速用户切换、真实路由和 SMB 连接以及 Intel 实机仍需独立环境验证。
- **分发**　附件 `NetSwitch-5.0-macOS-universal.zip` 只包含应用，使用临时签名，未经 Apple 公证。以 GitHub 发布页的文件摘要为准。不要把模拟安装成功视为已在目标机器部署。

以下 4.x 内容为历史实现及旧版专用构建记录。通用版以本节及三份 README 为准。

## 4.9 三语界面

- **入口和偏好**　概览左下角的语言菜单提供「跟随系统」「简体中文」「繁體中文」和「English」。默认按 macOS 偏好顺序选用支持的语言，无匹配时回退到简体中文。选择写入当前用户的 `NetSwitchDisplayLanguage`，在原窗口刷新界面和菜单。编辑时需先回到概览，操作进行中暂时禁用语言菜单。系统权限提示、访达名称和系统错误仍可能遵循 macOS 的语言设置。
- **实现**　[src/Localization.h](src/Localization.h) 以简体中文原文为键，按选择读取英文或繁体中文资源。[scripts/build.py](scripts/build.py) 打包三份应用名称及定位说明和两份界面词表。新增文案时同步维护两份词表和格式参数。内置分组和未改名的微信类预设只翻译显示名称，序列化仍用原值。自定义名称、SSID、共享盘和域名原样保留，挂载操作按状态判断。
- **布局**　概览为 532 × 489 点，配置页为 938 × 566 点，侧栏宽 272 点。调整了页脚、分组操作、共享盘表单、Hosts 和 Wi-Fi 选择器，给英文按钮和侧栏计数留出空间。
- **验证**　无本机配置的源码副本通过 `make test` 的 27 组检查、`make test-ui` 的 14 组模拟测试、构建、重建比对和严格签名校验。[词表测试](tests/test-localization.py) 检查两份词表、格式参数、图标和定位说明。[三语界面测试](tests/check-languages.h) 覆盖语言选择和保存、菜单、控件宽度、授权脚本编译及挂载操作。含微信类预设的同一草稿在三种语言下编码结果逐字节相同。
- **发布**　[4.9 三语技术预览版（Build 17）](https://github.com/SJDream/NetSwitch/releases/tag/v4.9.0-preview.1) 已发布，标签 `v4.9.0-preview.1` 指向 `074880e`。4.8 预览版仍保留。附件仅含 Apple 芯片版应用，最低 macOS 12，使用临时签名，未经 Apple 公证。启动时要求示例账户 `sampleuser` 和 UID 501。未安装或重载后台，实际部署仍需按目标环境构建并验证。
- **附件复核**　从标签对应的干净源码构建，27 组离线测试、14 组 AppKit 模拟测试和重建比对通过。首次在沙盒内编译授权脚本失败，同一副本在沙盒外完整通过。解压后核对了 11 个文件、可执行权限、三语资源、示例配置及元数据，严格签名校验通过。`NetSwitch-4.9-macOS-arm64.zip` 的 SHA-256 为 `ab11d9dc49fd1aec7ca1377cf4ab4892dd1a8000823ab2005f876e15c7dcccd6`，与 GitHub 附件摘要一致。

## 三语使用说明

GitHub 首页默认展示简体中文。三份 README 标题下均可切换文档语言，正文中的「切换界面语言」说明 4.9 概览左下角的语言菜单、系统回退顺序和按用户保存的偏好。每版配有对应语言的概览、共享盘、微信分组、Wi-Fi 选择器和网络设置截图。后续更新时同步核对控件名称、章节链接、默认值、构建命令和技术预览包的差异。

已逐张复核繁中和英文版的 10 张截图。Wi-Fi 选择器分别以「家裡」和「Home」作为模拟网络名重新截图，并同步替代文本。真实 SSID 不随界面语言变化。

首次发布三语文档时，从 Git 索引导出的示例副本通过离线测试、构建、重建比对和严格签名检查。繁体中文和英文词表各有 742 项。首次运行界面测试时 Hosts 初始状态断言失败，使用同一份源码单独重跑 `make test-ui` 后全部通过。

## 4.8 控制面板与初始规则

- **界面**　概览右下角和 ⌘W 菜单共用「关闭窗口」文案。两者仍调用 `dismiss:`，保留草稿提示和后台运行行为。
- **初始规则**　公开源码的 `backend/mainland-network` 只在「常用网站」预置 7 个墨刀域名。为兼容已有配置，`scripts/with-profile.py` 在临时副本中按 ERP、禅道、文档的顺序前置已配置的主机名，跳过未映射的项。初始规则只影响新配置和「恢复初始值」，构建不会迁移或覆盖已保存的分组。
- **验证**　无本机配置的源码副本通过 26 组后台测试、13 组 AppKit 模拟测试、构建、重建比对和严格签名校验。分别用 0、1、3 项示例映射核对了初始列表和顺序。公开版路由与挂载程序的 SHA-256 均与改动前一致，无需登记新后台版本。
- **发布范围**　此次变更时源码为 4.8（Build 16），未更新技术预览包，未部署后台。下次发布应用包时需从干净源码重建，复核内嵌规则和签名。

## 背景与已确定的行为

MacBook 通过 Type-C 连接 iPad USB 热点上网，同时用 Wi-Fi 接入公司内网。起初内网打印可用，跨网段的共享盘 `smb://192.168.50.20/workfiles` 却可能走热点。业务网站和应用的 CDN 地址也会变化。NetSwitch 让 macOS 负责默认出口，后台为命中的目标维护单独的 IPv4 主机路由，并按网络管理 SMB。

- **默认网络**在概览中从已连接服务单选。应用通过 SystemConfiguration 调整当前网络位置的服务顺序，保留其他服务的相对顺序。切换影响整台 Mac。默认出口与分组的 Wi-Fi 范围是两个独立设置。
- **分组**使用侧栏、搜索和草稿预览。新建分组默认「任意 Wi-Fi」，可改成「指定 Wi-Fi」并从系统已知网络选择 1 至 16 个名称，也可选择以太网或 USB 热点服务，自定义组还可选择「默认网络」。后台使用当前连接，切换 Wi-Fi 后重新匹配。旧「公司 Wi-Fi」固定网关和 MAC 地址判断已取消。导入旧范围时转换为 `Demo-Office` 和 `DEMO-LAB`。
- **未匹配流量**位于「查看与编辑配置 → 网络与频率」顶部。默认选「系统默认网络」。用户主动选择另一项并保存后，才会额外检查当前用户各应用的公网 IPv4 连接，符合大陆地址筛选的目标可优先走当前 Wi-Fi。启用的微信类分流预设在网络匹配时识别的客户端直连 IP 也算匹配。全局额外检测独立于分组开关和 SSID 范围，关闭预设不能排除该应用的所有连接。
- **优先级**为默认网络排除优先，Google 受保护，境外、归属不明和 IPv6 交由系统处理。公网分流要求两份大陆 IPv4 地址库同时命中。服务离线或 Wi-Fi 范围不匹配时撤回相应专用路由。同一 IP 上的域名和应用会共享路由，首个短连接可能早于检测，已有长连接可能需要重连。
- **共享盘**按网络独立绑定。自动分流、自动挂载、当前卷的挂载和弹出分别控制。关闭公网分流后仍可由后台维护已绑定的私网路径。手动弹出后，本次接入期间暂停自动重连。关闭最后一个窗口或按 ⌘Q 退出控制面板都保留后台运行，有未保存的分流或 Hosts 草稿时提示放弃。
- **Hosts**从概览底部「Hosts…」进入，支持编辑、校验、预览、备份和恢复草稿。确认保存后刷新系统 DNS 并请求后台重新检查。单独「强制刷新 DNS」使用磁盘上的文件。概览的刷新按钮只读状态。浏览器独立缓存、代理和长连接会影响用户看到的结果。

## README 截图与维护

- 三张概览图（[简体中文](docs/screenshots/overview.png)、[繁體中文](docs/screenshots/overview-zh-Hant.png)、[English](docs/screenshots/overview-en.png)）来自无本机配置的示例副本。运行 `make test-ui`，或在 `make ui-binaries` 后运行 `LANGUAGES_ONLY=1 .build/check-panel`，从 `.build/previews/` 取对应的 `panel-*-home.png`。
- 其余 12 张 PNG 取自干净副本中临时运行的 AppKit 预览。使用 `tests/check-config.m` 的模拟面板，逐一选择三种语言，打开共享盘设置、载入微信预设，在查看模式下截取微信分组和网络设置，再勾选两个示例 Wi-Fi 截取选择器。在线和挂载状态均为模拟值。已逐张复核 15 张图及元数据。4.8 的[微信分组](docs/screenshots/wechat.jpg)和[网络与频率](docs/screenshots/network.jpg)保留作历史对照。
- 更换图片时，逐张核对可见文字和元数据，尤其是账号、内网域名、SSID、共享盘和硬件标识。复核后在 [check-public.py](scripts/check-public.py) 更新对应路径和 SHA-256，暂存后运行 `make check-public`。不要直接复制本机配置下的整个预览目录。
- 首次公开时已核对原五张图的内容、元数据、文档相对链接和章节锚点。独立索引测试通过，修改原图、同图改名、用文本替换图片和新增其他二进制文件均触发复核。

## 首次公开时的准备与验证范围

- **已实现**　源码、启动任务、工具、测试和文档统一使用示例账户、路径、域名、网络及共享盘。删除公开文档中的现场记录，排除连接快照、归档和构建产物。旧脚本兼容校验使用的 SHA-256 保留。版本维持 4.8（Build 16）。
- **构建**　没有 `.local/profile.json` 时直接使用示例值。有该文件时，Makefile 通过 `scripts/with-profile.py` 临时渲染源码、测试、工具及启动任务，复用根目录资源和构建目录。只接受可信的字面量映射。直接运行生成脚本会绕过本机配置，请使用 Makefile。不同配置的产物不可混用。
- **配置**　恢复初始值使用四个系统组，前三组通过 `importedScope()` 绑定两个示例 SSID。新建组和补加微信预设走 `anyScope()`。未匹配流量默认走系统网络。路由检查、共享盘检查、网站解析及应用解析初始值依次为 10、20、30、300 秒。
- **已验证**　从 Git 索引导出的示例副本通过构建、重建校验、26 组后台测试和 13 组 AppKit 模拟测试。受限环境下 AppleScript 编译曾报 -2741，普通 macOS 会话复测通过。本机配置下通过 26 组后台测试，重建结果与原应用逐文件一致。暂存区扫描用干净样本和 9 个模拟风险样本验证过，包括内容仅留在索引的情况。
- **未部署**　首次公开时未替换现有应用，未安装或重载后台，未更改网络、共享盘或系统 hosts。全新 Mac 的安装、真实有线单网切换和分发签名仍需单独验证。已有应用包可能带 Finder 扩展属性，常规校验通过后仍须对实际交付包做严格签名检查。

## 从需求定位代码

| 需求 | 优先阅读 |
| --- | --- |
| 三语界面与资源 | [Localization.h](src/Localization.h)、[英文](resources/en.lproj/Localizable.strings)、[繁體中文](resources/zh-Hant.lproj/Localizable.strings)、[三语测试](tests/check-languages.h) |
| 窗口、菜单、命令行入口、默认出口 | [NetworkSwitch.m](src/NetworkSwitch.m)、[HomeActions.h](src/HomeActions.h)、[NetworkServices.h](src/NetworkServices.h) |
| 分组、策略、频率、草稿、恢复 | [RulesPanel.h](src/RulesPanel.h)、[Groups.h](src/Groups.h)、[RulesModel.h](src/RulesModel.h)、[GroupActions.h](src/GroupActions.h)、[Sidebar.h](src/Sidebar.h) |
| 分组出口、服务身份与迁移 | [NetworkServices.h](src/NetworkServices.h)、[KnownWiFi.h](src/KnownWiFi.h)、[WiFiScope.h](src/WiFiScope.h)、[WiFiPicker.h](src/WiFiPicker.h)、[known-wifi.zsh](backend/known-wifi.zsh)、[wifi-identity.zsh](backend/wifi-identity.zsh) |
| 分流执行、地址过滤、路由归属 | [rules-reader.zsh](backend/rules-reader.zsh)、[routes.zsh](backend/routes.zsh)、[mainland-network](backend/mainland-network)、[inventory.zsh](backend/inventory.zsh) |
| 应用预设与连接识别 | [messaging.json](resources/messaging.json)、[messaging.zsh](backend/messaging.zsh)。微信和企业微信按稳定分组 ID 关联，改名仍保持关联。墨刀与墨刀 AI 的进程判断在 `backend/mainland-network` |
| 共享盘 | [ShareActions.h](src/ShareActions.h)、[ShareModel.h](src/ShareModel.h)、[shares.zsh](backend/shares.zsh)、[share-routes.zsh](backend/share-routes.zsh)、[share-agent.zsh](backend/share-agent.zsh)、[share-probe.zsh](backend/share-probe.zsh) |
| Hosts 和 DNS | [HostsPanel.h](src/HostsPanel.h)、[HostsModel.h](src/HostsModel.h)、[hosts.zsh](backend/hosts.zsh)，另查 `apply_hosts` 和 `load_network_rules` |
| 持久化、任务重载、失败恢复 | [save-rules.zsh](backend/save-rules.zsh)、[save-shares.zsh](backend/save-shares.zsh)、[schedule.zsh](backend/schedule.zsh)、[switch-core.zsh](backend/switch-core.zsh) |
| 生成与打包 | [Makefile](Makefile)、[config-gen.py](scripts/config-gen.py)、[build.py](scripts/build.py)、[Info.plist](src/Info.plist) |

### 运行链路与维护要点

1. Objective-C / AppKit 以 `src/NetworkSwitch.m` 为编译入口，多个 `.h` 直接包含实现。`scripts/config-gen.py` 从 `backend/`、`resources/` 和 `launchd/` 组合 zsh 脚本，生成 `.build/generated/` 下的文件及嵌入应用的头文件。修改源文件后重新生成。
2. 系统 LaunchDaemon 读取当前网络服务、Wi-Fi 和规则，按分组收集 DNS 结果及应用连接，执行地址筛选，再对比路由记录与内核路由表。只撤回可核实归属的路由。共享盘使用独立记录。用户 LaunchAgent 核对网络、实际出口和 TCP 445 后通过访达发起挂载。
3. 示例 Wi-Fi 设备为 `en0`。已知名称来自 `networksetup`，当前名称由 CoreWLAN 读取，可能需要定位授权。SSID 区分大小写。后台以登录用户身份调用项目内应用的 `--wifi-key`，必要时由 LaunchServices 启动 `--read-ssid`。用户名 `sampleuser`、UID 501、应用绝对路径和接口布局均有本机依赖。移动项目后需同步检查 `backend/known-wifi.zsh`、启动任务与测试中的路径，并重建部署。
4. 旧 v1/v2 可导入。面板通过 `upgradeGroupRows` 将旧 `office` 范围转换为两个 SSID，后台 `read_rules` 不直接接受 `office` 字面量。v3 记录 `any` 或具体网络标识，不绑定网线和热点且只开启额外检测时写入 `v4 30 300 cn` 这类文件头，两个数字是可配置的解析周期。改格式时同步检查应用编解码、后台读取、预览、恢复和旧版本测试。当前生成器中的 `networkV4` 指最新路由脚本摘要，与规则文件版本分别维护。
5. Hosts 的本机映射优先于相关域名的外部查询。DNS 缓存版本包含 hosts 摘要、刷新标识、网络身份及生效规则。保存前比对原文件摘要，备份到 `/private/etc/hosts.netswitch.bak`，原子替换后执行 `dscacheutil -flushcache` 和 `killall -HUP mDNSResponder`。系统刷新和分流任务重查各有返回状态。

### 排查分流和挂载时容易混淆的行为

- **匹配与缓存**　网站和普通自定义分流组可选 30、60、120、300 秒，应用与默认网络可选 60、120、300、600 秒。路由检查决定何时检查到期。`routes.zsh` 复用未满 600 秒的 DNS 候选和排除记录，规则摘要或网络身份变化会使缓存失效。墨刀进程退出可能仍留下尚未到期的地址。微信类预设单独观察到的直连 IP 不写入 DNS 缓存。
- **公网筛选**　`mainland-network` 从 17mon 和 gaoyifan 获取大陆前缀，从 Google 获取 `goog` 与 `cloud` 前缀。缓存满 24 小时尝试更新，失败后至少间隔 30 分钟再试。任一前缀文件缺失或为空，或大陆缓存满 7 天时，不生成公网候选。普通策略排除 `goog` 中不属于 `cloud` 的范围，开启额外检测后排除整个 `goog`。两种策略均应用受保护域名与默认网络 IP 排除。按 IP 筛选无法保证识别全部 Google 服务或区分共用 IP 的应用。
- **共享盘任务**　保存绑定或使用「更新后台…」走 `save-shares.zsh`，只有至少一项自动挂载开启时才启动用户任务。挂载任务以各启用项间隔的最大公约数唤醒，最低 5 秒。每个绑定分别计时，静默连接和重试规则见 5.1 一节。仅手动的绑定也可触发私网路由维护。
- **升级路径**　已有有效绑定表，且路由摘要匹配 `networkV46`、`networkV47` 或挂载摘要匹配 `mountV46` 时，概览才显示「更新后台…」。保存分流规则仅在规则内容变化且路由脚本需要升级时替换路由程序，不会替换挂载程序。只调路由间隔不会升级脚本。全新 Mac 若缺少启动任务或后台程序，现有升级流程无法直接完成首次安装。

## 接手时先查现场

以下命令和路径使用示例标识。先核对本机配置，避免误判其他安装。现场配置与旧版记录只在本机保留，不应粘贴到公开工单。

在项目根目录用普通用户运行以下只读检查。其他机器可先从源码和测试了解行为，现场状态以部署这套任务的 Mac 为准。

```sh
git status --short --branch
make status
launchctl print system/local.netswitch.routes
launchctl print "gui/$(id -u)/local.netswitch.mount"
route -n get default
route -n get 192.168.50.20
./tools/连接内网共享盘.command --check
codesign --verify --deep 网络分流开关.app
codesign --verify --strict 网络分流开关.app
```

受限终端可能让 `make status` 在 AppleScript 编译阶段报 `-2741`，或让 `route` 报 `Operation not permitted`。可在正常 macOS 用户环境重试，结合 launchd 退出码和实际接口判断。

| 现场文件 | 用途 |
| --- | --- |
| `/private/var/db/local.netswitch.rules` | 用户当前分流规则。规则内容变动时更新 `.bak`。`.previous` 在保存配置时记录规则与两项检查间隔，包括仅改路由间隔的情况 |
| `/private/var/db/local.netswitch.shares` | 当前按网络绑定表，带独立 `.bak` |
| `/private/var/db/local.netswitch.share-only` | 停用公网分流后单独维护共享盘路径的模式标记 |
| `/private/var/run/local.netswitch.routes` | 已管理的公网主机路由。`.smb` 记录私网共享盘，`.cn-dns` 和 `.dns-generation` 参与缓存更新 |
| `/private/etc/hosts` 和 `/private/etc/hosts.netswitch.bak` | 系统映射与首次成功保存后产生的上一版，独立刷新 DNS 不创建备份 |
| `/private/var/db/local.netswitch.mainland-prefixes` 和 `/private/var/db/local.netswitch.google-prefixes` | 公网地址过滤依赖的两份缓存文件 |
| `/Library/LaunchDaemons/local.netswitch.routes.plist` | 系统路由任务及实际检查间隔 |
| `~/Library/LaunchAgents/local.netswitch.mount.plist` | 登录用户挂载任务及实际唤醒间隔 |

## 开发、发布与复核

开发环境为 macOS、Xcode Command Line Tools、系统 Python 3、zsh 和 AppKit，最低部署目标为 macOS 12。按改动范围选择命令。

| 命令 | 验证内容 |
| --- | --- |
| `make test` | 三语资源、语法、plist、配置迁移、路由、开关、共享盘及 Hosts 隔离测试 |
| `make test-ui` | 打开模拟窗口验证交互、语言切换、控件宽度和规则一致性，截图在 `.build/previews/` |
| `make build` | 生成、编译、临时签名。应用有变化时将旧包备份到 `archive/`，再替换根目录的 `网络分流开关.app` |
| `make verify` | 临时重建并逐文件对照根目录应用，检查签名 |

**改后台前先记录旧版摘要。** 请在目标 Mac 上核对实际文件。示例配置的摘要不能用来判断其他安装是否可升级。

```sh
shasum -a 256 /Library/PrivilegedHelperTools/local.netswitch-network "$HOME/Library/Application Support/NetSwitchSupport/netswitch-mount"
cmp .build/generated/config-network /Library/PrivilegedHelperTools/local.netswitch-network
cmp .build/generated/mount-network "$HOME/Library/Application Support/NetSwitchSupport/netswitch-mount"
```

- 构建应用与安装后台是两个步骤。若改动改变脚本摘要，在 `scripts/config-gen.py` 中登记前版摘要，并检查 `src/RulesModel.h` 的读取兼容、`src/ShareActions.h` 的升级提示，以及三处后台版本校验 `save-rules.zsh`、`save-shares.zsh`、`switch-core.zsh`。挂载程序变更时也要覆盖旧版挂载摘要。
- 涉及两份脚本时，通过概览「更新后台…」或共享盘绑定保存流程完成授权部署。仅替换路由程序时，确认所选路径确实触发脚本升级。重载前后核对用户规则、共享盘绑定、开关和实际间隔。应用包归档只涵盖应用，系统脚本和用户数据由各自的安装与备份流程管理。
- 部署后用上面的 `cmp`、`make status` 和 `launchctl print` 复核。验证域名时先用 `dscacheutil -q host -a name modao.cc` 获取当下的 IPv4，再用 `route -n get <IPv4>` 查实际接口。可用 `www.apple.com` 作为未配置目标样本，测试前先检查当前分组和共用 IP。

## 发布复核

先用 `git diff --cached --name-status` 审查文件名，运行 `make check-public` 扫描暂存区，再检查正文和提交身份。扫描不会输出命中值，也不能替代人工检查。切勿强制添加本机配置和旧包。可先运行 `tmp=$(mktemp -d)`，再用 `git checkout-index --all --prefix="$tmp/"` 将暂存内容导出到空临时目录，在该目录执行 `make test`、`make build`、`make verify` 和 `make ui-binaries`。这能发现对未跟踪文件的依赖。

每次功能迭代后，同步核对 README.md 的用户操作说明和本文档的版本、默认值、部署范围、验证结果及待办。涉及真实账户、SSID、内网路径与部署摘要的记录保存在本机。
