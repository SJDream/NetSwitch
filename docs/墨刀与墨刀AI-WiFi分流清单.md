# 分组选定的 Wi-Fi 与默认网络分流清单

2026 年 12 月 7 日 · macOS · 墨刀与墨刀 AI

## 选择网络的顺序

1. macOS 默认网络用于日常上网。每组按选择的 Wi-Fi 范围分流，未连接 Wi-Fi 时回退到默认网络。
2. workfiles 共享盘按保存的网络绑定独立连接，出口取自当前匹配的网络。
3. 「常用网站」和下表中已选定的业务域名，只有当目标 IPv4 同时被两份大陆地址库收录时，才使用分组选定的 Wi-Fi。若域名轮换到境外节点，该节点按默认网络连接。
4. Google、其他境外服务、域名归属不明、地址库判断不一致及已识别的域名共用地址冲突均优先走默认网络。IPv6 由系统默认路由处理。

任务每 10 秒检查网络状态，每 30 秒刷新核心业务域名，每 5 分钟更新第三方域名解析。近期解析结果最多保留 10 分钟。IP 地址库每天尝试刷新，大陆数据超过 7 天未更新时，公网回到默认网络。

系统按目标 IP 分流。新出现的域名默认由系统处理。若它与已分流的大陆业务域名共用同一 IP，系统路由可能同时影响两个域名。已识别的冲突按默认网络处理。

## 常用网站

公开源码默认包含以下 7 个域名。它们不依赖墨刀客户端进程，仍需匹配分组的 Wi-Fi 范围和大陆 IPv4 筛选条件。

- `cdn-release.modao.cc`
- `cdn-sucai.modao.cc`
- `cdn-yunyin.modao.cc`
- `cdn.modao.cc`
- `images.modao.cc`
- `modao.cc`
- `ps.modao.cc`

其他业务域名可通过[本机配置](../README.md#本机配置)加入初始列表，或在「查看与编辑配置」中编辑当前分组。

## 墨刀客户端涉及的域名

勾号表示示例清单中对应的客户端。实际分组以应用配置为准。

### 分组选定的 Wi-Fi 候选，须通过大陆 IP 校验（32 个）

| 域名 | 墨刀 | 墨刀 AI |
|---|:---:|:---:|
| abtest-tx-beijing-01.saas.sensorsdata.cn | ✓ | — |
| admin.qidian.qq.com | ✓ | — |
| allstatics.wondershare.cn | ✓ | — |
| analytics.wondershare.cc | ✓ | — |
| bqq.gtimg.com | ✓ | — |
| cdn-release.modao.cc | ✓ | ✓ |
| cdn-sdk.boardmix.cn | ✓ | — |
| cdn-sucai.modao.cc | — | ✓ |
| cdn-yunyin.modao.cc | ✓ | ✓ |
| cdn.modao.cc | ✓ | ✓ |
| cdn.uino.cn | ✓ | — |
| dc-static.wondershare.com | ✓ | — |
| fereport.qidian.qq.com | ✓ | — |
| gateway.qidian.qq.com | ✓ | — |
| images.modao.cc | ✓ | — |
| images.wondershare.com | ✓ | — |
| modao.cc | ✓ | ✓ |
| mp.weixin.qq.com | ✓ | ✓ |
| msg.wondershare.cc | ✓ | — |
| neveragain.allstatics.com | ✓ | — |
| prod-web.wondershare.cc | ✓ | — |
| ps.modao.cc | ✓ | — |
| qiyukf.com | ✓ | — |
| qiyukf.nosdn.127.net | — | ✓ |
| sc.bosyun.cn | ✓ | ✓ |
| sdk.boardmix.cn | ✓ | — |
| sdk.pptgo.cn | ✓ | — |
| t.gdt.qq.com | ✓ | — |
| webpage.qidian.qq.com | ✓ | — |
| wp.qiye.qq.com | ✓ | — |
| www.wondershare.com | ✓ | — |
| ysf.nosdn.127.net | ✓ | ✓ |

### Google 服务，默认网络（23 个）

| 域名 | 墨刀 | 墨刀 AI |
|---|:---:|:---:|
| ad.doubleclick.net | ✓ | ✓ |
| analytics.google.com | ✓ | ✓ |
| cm.g.doubleclick.net | ✓ | ✓ |
| fonts.googleapis.com | ✓ | — |
| fonts.gstatic.com | ✓ | — |
| google.com | ✓ | — |
| googleads.g.doubleclick.net | ✓ | ✓ |
| region1.analytics.google.com | ✓ | — |
| region1.google-analytics.com | ✓ | — |
| stats.g.doubleclick.net | ✓ | ✓ |
| td.doubleclick.net | ✓ | — |
| www.google-analytics.com | ✓ | ✓ |
| www.google.co.jp | ✓ | ✓ |
| www.google.co.uk | ✓ | — |
| www.google.com | ✓ | ✓ |
| www.google.com.bd | ✓ | — |
| www.google.com.br | ✓ | — |
| www.google.com.hk | ✓ | — |
| www.google.com.sg | ✓ | ✓ |
| www.google.fi | ✓ | — |
| www.google.nl | ✓ | — |
| www.googleadservices.com | ✓ | — |
| www.googletagmanager.com | ✓ | ✓ |

### 境外或归属待确认的服务，默认网络（18 个）

| 域名 | 墨刀 | 墨刀 AI |
|---|:---:|:---:|
| 3m.mediav.com | ✓ | ✓ |
| api.iconify.design | ✓ | ✓ |
| api.simplesvg.com | ✓ | — |
| bat.bing.com | ✓ | — |
| bat.bing.net | ✓ | — |
| c.bing.com | ✓ | — |
| c.clarity.ms | ✓ | — |
| cdn.jsdelivr.net | ✓ | — |
| cdn.tailwindcss.com | ✓ | — |
| ckmap.mediav.com | ✓ | ✓ |
| cms.tanx.com | ✓ | ✓ |
| code.iconify.design | ✓ | — |
| fonts.loli.net | ✓ | — |
| gstatic.loli.net | ✓ | — |
| report.clarity.ms | ✓ | — |
| rumt-zh.com | ✓ | — |
| scripts.clarity.ms | ✓ | — |
| www.clarity.ms | ✓ | — |

## 数据来源

- 大陆地址取 [IPIP.NET 中国大陆 IP 列表](https://github.com/17mon/china_ip_list) 和 [中国运营商 BGP 地址库](https://github.com/gaoyifan/china-operator-ip) 的交集。
- 域名分组参考 [MetaCubeX 域名分类](https://github.com/MetaCubeX/meta-rules-dat)。
- Google 服务采用 [Google 公布的默认域名地址规则](https://docs.cloud.google.com/vpc/docs/configure-private-google-access#ip-addr-defaults)。
