#import "GroupIcons.h"
#import "WiFiScope.h"

static NSArray *messagingPresets(void) {
    static NSArray *items;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        items=[NSJSONSerialization JSONObjectWithData:[messagingJSON dataUsingEncoding:NSUTF8StringEncoding] options:0 error:nil];
    });
    return items;
}
static NSString *messagingName(NSString *key) {
    for(NSDictionary *p in messagingPresets()) if([p[@"id"] isEqual:key])return L(p[@"name"]);
    return nil;
}
// Keep the protocol's built-in names and user-defined names unchanged on disk.
static NSString *displayGroupName(NSDictionary *group) {
    NSString *name=group[@"name"];
    if ([groupKeys() containsObject:group[@"id"]]) return L(name);
    for (NSDictionary *preset in messagingPresets())
        if ([group[@"id"] isEqual:preset[@"id"]] && [name isEqual:preset[@"name"]]) return L(name);
    return name;
}
static NSString *groupNetworkName(NSDictionary *group) {
    if(isServiceNetwork(group[@"network"]))return outletName(group[@"network"]);
    return [group[@"network"] isEqual:@"wifi"] ? wifiLabels(wifiScope(group)) : L(@"默认网络");
}
static NSArray *systemGroups(void) {
    NSArray *icons = @[@"globe", @"square.on.square", @"sparkles", @"arrow.triangle.branch"];
    NSMutableArray *groups=[NSMutableArray array];
    for(NSUInteger i=0;i<groupKeys().count;i++)
        [groups addObject:@{@"id":groupKeys()[i],@"name":groupNames()[i],@"icon":icons[i],
                            @"network":i==3?@"default":@"wifi",@"enabled":@YES}];
    return groups;
}
static NSString *nameIssue(NSString *name, NSArray *groups, NSString *identifier) {
    if(!name.length || name.length>32 || [name rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location!=NSNotFound ||
       ![name isEqual:[name stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet]])
        return L(@"请输入 1 到 32 个字符的分组名称，不能包含换行或控制字符。");
    if([@[@"网络与频率",@"系统分组",@"自定义分组"] containsObject:name])return L(@"这个名称已用于侧栏，请换一个名称。");
    for(NSDictionary *g in groups) if(![g[@"id"] isEqual:identifier] && [g[@"name"] caseInsensitiveCompare:name]==NSOrderedSame)
        return L(@"已有同名分组，请换一个名称。");
    return nil;
}
// Check translated labels only on input. A language switch must never invalidate saved rules.
static NSString *displayNameIssue(NSDictionary *candidate, NSArray *groups) {
    NSString *name=displayGroupName(candidate);
    if ([@[L(@"网络与频率"), L(@"系统分组"), L(@"自定义分组")] containsObject:name])
        return L(@"这个名称已用于侧栏，请换一个名称。");
    for (NSDictionary *g in groups)
        if (![g[@"id"] isEqual:candidate[@"id"]] && [displayGroupName(g) caseInsensitiveCompare:name]==NSOrderedSame)
            return L(@"已有同名分组，请换一个名称。");
    return nil;
}
static NSArray *fallbackOptions(void) {
    return @[L(@"系统默认网络"),L(@"额外检测到的大陆 IPv4 优先走 Wi-Fi")];
}
static NSArray *patternMembers(NSString *pattern, NSString *prefixes) {
    NSString *suffix=[pattern substringFromIndex:1];
    NSMutableArray *members=[NSMutableArray array];
    for(NSString *label in [prefixes componentsSeparatedByString:@","]) {
        if(!label.length || members.count>=512)return nil;
        [members addObject:[label stringByAppendingString:suffix]];
    }
    return members;
}
static NSDictionary *unpackRules(NSString *raw) {
    raw=upgradeGroupRows(raw);
    NSArray *rows=[raw componentsSeparatedByString:@"\n"];
    NSArray *header=[rows.firstObject componentsSeparatedByString:@" "];
    BOOL multi=header.count==4 && [header[0] isEqual:@"v6"] && [@[@"standard",@"cn",@"dns",@"cn-dns"] containsObject:header[3]];
    BOOL extra=header.count==4 && [header[0] isEqual:@"v4"] && [header[3] isEqual:@"cn"];
    BOOL dns=header.count==4 && [header[0] isEqual:@"v5"] && [@[@"dns",@"cn-dns"] containsObject:header[3]];
    if(multi){ extra=[header[3] hasPrefix:@"cn"]; dns=[header[3] hasSuffix:@"dns"]; }
    else if(dns)extra=[header[3] isEqual:@"cn-dns"];
    if(!multi && !dns && !extra && (header.count!=3 || ![@[@"v1",@"v2",@"v3"] containsObject:header[0]]))return nil;
    BOOL legacy=[header[0] isEqual:@"v1"];
    NSMutableArray *groups=legacy?[systemGroups() mutableCopy]:[NSMutableArray array];
    if(legacy)for(NSUInteger i=0;i<3;i++)groups[i]=groupWithScope(groups[i],importedScope());
    NSMutableDictionary *matches=[NSMutableDictionary dictionary];
    NSMutableArray *lists=[NSMutableArray array];
    for(NSUInteger i=0;i<groups.count;i++)[lists addObject:[NSMutableArray array]];
    for(NSUInteger i=1;i<rows.count;i++){
        if(![rows[i] length])continue;
        NSArray *fields=[rows[i] componentsSeparatedByString:@" "];
        if(legacy) {
            NSUInteger index=[groupKeys() indexOfObject:fields[0]];
            if(fields.count!=2 || index==NSNotFound)return nil;
            [lists[index] addObject:fields[1]];
        } else if((fields.count==6 || (fields.count==7 && (multi || dns || extra || [header[0] isEqual:@"v3"]))) && [fields[0] isEqual:@"group"]) {
            if(!multi && isServiceNetwork(fields[2]))return nil;
            if(groups.count>=68 || [fields[5] length]>192)return nil;
            NSData *bytes=[[NSData alloc] initWithBase64EncodedString:fields[5] options:0];
            NSString *name=bytes?[[NSString alloc] initWithData:bytes encoding:NSUTF8StringEncoding]:nil;
            if(!name || ![@[@"0",@"1"] containsObject:fields[3]])return nil;
            [groups addObject:@{@"id":fields[1],@"network":fields[2],@"enabled":@([fields[3] boolValue]),@"icon":fields[4],@"name":name}];
            if(fields.count==7) {
                NSDictionary *scope=decodeScope(fields[6]);
                if(!scope || ![fields[2] isEqual:@"wifi"])return nil;
                groups[groups.count-1]=groupWithScope(groups.lastObject,scope);
            }
            [lists addObject:[NSMutableArray array]];
        } else if(lists.count && fields.count==3 && [fields[0] isEqual:@"host"] && [fields[1] hasPrefix:@"*."]) {
            NSString *key=groups.lastObject[@"id"];
            NSArray *members=patternMembers(fields[1],fields[2]);
            if(!members)return nil;
            if(!matches[key])matches[key]=[NSMutableDictionary dictionary];
            matches[key][fields[1]]=members;
            [lists.lastObject addObject:fields[1]];
        } else if(lists.count && fields.count==2 && [fields[0] isEqual:@"host"]) {
            [lists.lastObject addObject:fields[1]];
        } else if(lists.count && fields.count==2 && [fields[0] isEqual:@"ip"] && [ipRule(fields[1]) isEqual:fields[1]]) {
            [lists.lastObject addObject:displayIP(fields[1])];
        } else return nil;
    }
    NSArray *freq=@[@([header[1] integerValue]),@([header[2] integerValue])];
    for(int i=0;i<2;i++)if(![periods(i) containsObject:freq[i]])return nil;
    if(groups.count<4)return nil;
    return @{@"groups":groups,@"lists":lists,@"matches":matches,@"periods":freq,@"wifiDNS":@(dns),@"extraCN":@(extra)};
}
#import "DomainPatterns.h"
static NSString *serializeRules(NSDictionary *draft, BOOL legacy, BOOL validating, NSString **problem, NSInteger *badGroup) {
    NSArray *groups=draft[@"groups"], *lists=draft[@"lists"], *freq=draft[@"periods"], *builtins=systemGroups();
    *problem=L(@"分组信息不完整或超出限制，请检查分组。");
    if(groups.count<4 || groups.count>68 || lists.count!=groups.count || freq.count!=2)return nil;
    NSMutableDictionary *known=[NSMutableDictionary dictionary];
    BOOL extra=[draft[@"extraCN"] boolValue];
    BOOL dns=[draft[@"wifiDNS"] boolValue];
    BOOL multi=NO;
    for(NSDictionary *group in groups)if(isServiceNetwork(group[@"network"]))multi=YES;
    if(legacy && (multi || extra || dns))return nil;
    NSMutableString *raw=[NSMutableString stringWithFormat:@"%@ %@ %@%@\n",legacy?@"v1":multi?@"v6":dns?@"v5":extra?@"v4":@"v3",freq[0],freq[1],dns?(extra?@" cn-dns":@" dns"):extra?@" cn":multi?@" standard":@""];
    NSMutableSet *ids=[NSMutableSet set], *allow=[NSMutableSet set];
    NSUInteger total=0;
    for(NSUInteger i=0;i<groups.count;i++) {
        *badGroup=i;
        NSDictionary *g=groups[i];
        NSString *key=g[@"id"], *name=g[@"name"];
        BOOL wifi=[g[@"network"] isEqual:@"wifi"];
        if([ids containsObject:key] || ![groupIcons() containsObject:g[@"icon"]] ||
           (!wifi && !isServiceNetwork(g[@"network"]) && ![g[@"network"] isEqual:@"default"]))return nil;
        [ids addObject:key];
        if(i<4) {
            if((i==3)!=[g[@"network"] isEqual:@"default"])return nil;
            for(NSString *field in @[@"id",@"name",@"icon"])
                if(![g[field] isEqual:builtins[i][field]])return nil;
        } else if(key.length!=32 || [key rangeOfString:@"^[0-9a-f]{32}$" options:NSRegularExpressionSearch].location==NSNotFound)return nil;
        NSString *issue=nameIssue(name,groups,key);
        if(issue){*problem=issue;return nil;}
        NSString *suffix=@"";
        if(!legacy && (wifi || g[@"wifiScope"])) {
            NSDictionary *scope=wifiScope(g);
            NSString *token=encodeScope(scope);
            if(!wifi || !token)return nil;
            for(NSString *k in scope) {
                if((known[k] && ![known[k] isEqual:scope[k]]) || (!known[k] && [known.allValues containsObject:scope[k]])) {
                    *problem=L(@"Wi-Fi 名称冲突，请为不同的网络设置不同名称。");return nil;
                }
                known[k]=scope[k];
            }
            suffix=[@" " stringByAppendingString:token];
        }
        if(!legacy) [raw appendFormat:@"group %@ %@ %@ %@ %@%@\n",key,g[@"network"],g[@"enabled"],g[@"icon"],
                     [[name dataUsingEncoding:NSUTF8StringEncoding] base64EncodedStringWithOptions:0],suffix];
        NSString *names=encodeGroupNames(draft,i,legacy,validating,allow,&total,problem,nil);
        if(!names)return nil;
        [raw appendString:names];
        if(raw.length>48000){*problem=L(@"配置总长度超过 48 KB，请精简分组或规则。");return nil;}
    }
    *problem=nil;
    return raw;
}
static NSString *encodeRules(NSDictionary *draft, BOOL legacy, NSString **problem, NSInteger *badGroup) {
    return serializeRules(draft,legacy,NO,problem,badGroup);
}
static NSDictionary *checkedRules(NSString *raw) {
    if(raw.length>48000)return nil;
    NSDictionary *model=unpackRules(raw);
    NSString *err=nil; NSInteger i=0;
    return model && [serializeRules(model,[raw hasPrefix:@"v1 "],YES,&err,&i) isEqual:upgradeGroupRows(raw)]?model:nil;
}
static NSString *changes(NSDictionary *old, NSDictionary *next) {
    NSMutableArray *lines=[NSMutableArray array];
    if([old[@"wifiDNS"] boolValue]!=[next[@"wifiDNS"] boolValue])
        [lines addObject:[next[@"wifiDNS"] boolValue]?L(@"启用按分流网络选择 DNS"):L(@"恢复使用系统默认 DNS")];
    if([old[@"extraCN"] boolValue]!=[next[@"extraCN"] boolValue])
        [lines addObject:[NSString stringWithFormat:L(@"未匹配流量   %@ → %@"),fallbackOptions()[[old[@"extraCN"] boolValue]],fallbackOptions()[[next[@"extraCN"] boolValue]]]];
    NSArray *prior=[old[@"groups"] valueForKey:@"id"], *keys=[next[@"groups"] valueForKey:@"id"];
    NSMutableSet *routed=[NSMutableSet set], *other=[NSMutableSet set], *shared=[NSMutableSet set];
    NSMutableDictionary *outlets=[NSMutableDictionary dictionary];
    BOOL anyPrivate=NO;
    NSMutableArray *remaining=[NSMutableArray array], *current=[NSMutableArray array];
    for(NSUInteger i=0;i<prior.count;i++) {
        if([keys containsObject:prior[i]])[remaining addObject:prior[i]];
        else [lines addObject:[NSString stringWithFormat:L(@"删除分组「%@」及 %lu 条规则"),displayGroupName(old[@"groups"][i]),(unsigned long)[old[@"lists"][i] count]]];
    }
    for(NSUInteger i=0;i<keys.count;i++){
        NSUInteger j=[prior indexOfObject:keys[i]];
        NSDictionary *g=next[@"groups"][i], *before=j==NSNotFound?nil:old[@"groups"][j];
        NSString *name=displayGroupName(g), *status=[g[@"enabled"] boolValue]?L(@"启用"):L(@"停用");
        NSArray *a=before?old[@"lists"][j]:@[], *b=next[@"lists"][i];
        if(!before)[lines addObject:[NSString stringWithFormat:L(@"新建「%@」 · %@ · %@"),name,groupNetworkName(g),status]];
        else {
            [current addObject:keys[i]];
            if(![before[@"name"] isEqual:g[@"name"]])[lines addObject:[NSString stringWithFormat:L(@"重命名「%@」 → 「%@」"),displayGroupName(before),name]];
            if(![before[@"icon"] isEqual:g[@"icon"]])[lines addObject:[NSString stringWithFormat:L(@"「%@」更换图标"),name]];
            if(![before[@"enabled"] isEqual:g[@"enabled"]])[lines addObject:[NSString stringWithFormat:L(@"%@「%@」%@"),status,name,i==3?L(@"（Google 保护始终有效）"):@""]];
            if(![before[@"network"] isEqual:g[@"network"]] || ![wifiScope(before) isEqual:wifiScope(g)])[lines addObject:[NSString stringWithFormat:L(@"「%@」%@ → %@"),name,groupNetworkName(before),groupNetworkName(g)]];
        }
        for(NSString *host in a)if(![b containsObject:host])[lines addObject:[NSString stringWithFormat:@"−  %@   %@",name,host]];
        for(NSString *host in b)if(![a containsObject:host])[lines addObject:[NSString stringWithFormat:@"+  %@   %@",name,host]];
        if(![a isEqual:b] && [[NSSet setWithArray:a] isEqual:[NSSet setWithArray:b]])[lines addObject:[name stringByAppendingString:L(@"规则排序已调整")]];
        for(NSString *pattern in b) {
            NSArray *members=next[@"matches"][keys[i]][pattern];
            if(members && ![members isEqual:old[@"matches"][keys[i]][pattern]]) {
                [lines addObject:[NSString stringWithFormat:L(@"「%@」%@ 匹配 %lu 个子域名"),name,pattern,(unsigned long)members.count]];
                for(NSString *host in members) [lines addObject:[@"    " stringByAppendingString:host]];
            }
        }
        if([g[@"enabled"] boolValue]) {
            BOOL viaWiFi=[g[@"network"] isEqual:@"wifi"];
            for(NSString *item in concreteNames(next,i)) {
                if([g[@"network"] isEqual:@"default"]){ [other addObject:item]; continue; }
                [routed addObject:item];
                if(outlets[item] && ![outlets[item] isEqual:g[@"network"]])[shared addObject:item];
                outlets[item]=g[@"network"];
            }
            if(viaWiFi && wifiScope(g)[@"any"] && hasPrivateTarget(b))anyPrivate=YES;
        }
    }
    if(![remaining isEqual:current])[lines addObject:L(@"自定义分组顺序已调整，不改变网络优先级")];
    for(int i=0;i<2;i++)if(![old[@"periods"][i] isEqual:next[@"periods"][i]])
        [lines addObject:[NSString stringWithFormat:@"%@   %@ → %@",i?L(@"应用与默认网络"):L(@"网站与自定义组"),periodName(old[@"periods"][i]),periodName(next[@"periods"][i])]];
    NSMutableSet *conflicts=[routed mutableCopy];
    [conflicts intersectSet:other];
    NSMutableArray *exceptions=[NSMutableArray array];
    for(NSString *item in other) {
        NSString *ip=ipRule(item);
        if(ip)[exceptions addObject:ip];
    }
    for(NSString *item in routed) {
        NSString *ip=ipRule(item);
        if(!ip)continue;
        for(NSString *exception in exceptions) {
            if(ipContains(ip,exception))[conflicts addObject:displayIP(exception)];
            else if(ipContains(exception,ip))[conflicts addObject:item];
        }
    }
    [shared minusSet:other];
    if(shared.count)[lines insertObject:[NSString stringWithFormat:L(@"多个出口包含相同目标。每个 IP 只能走一个出口，建议移除重复项。\n%@"),[[shared.allObjects sortedArrayUsingSelector:@selector(compare:)] componentsJoinedByString:L(@"、")]] atIndex:0];
    if(anyPrivate)[lines insertObject:L(@"私网规则适用于任意 Wi-Fi，包括公共网络。建议只选择可信的 Wi-Fi。") atIndex:0];
    if(conflicts.count)[lines insertObject:[NSString stringWithFormat:L(@"两种策略重复，优先走默认网络\n%@"),[[conflicts.allObjects sortedArrayUsingSelector:@selector(compare:)] componentsJoinedByString:L(@"、")]] atIndex:0];
    return [lines componentsJoinedByString:@"\n"];
}
