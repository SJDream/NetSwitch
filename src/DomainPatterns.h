// Expand only known names. A DNS query for "*.example.com" cannot enumerate hosts.
static BOOL matchesPattern(NSString *pattern, NSString *name) {
    return [pattern hasPrefix:@"*."] && ![name hasPrefix:@"*."] &&
           [name hasSuffix:[pattern substringFromIndex:1]];
}

static NSArray *concreteNames(NSDictionary *model, NSUInteger index) {
    NSString *key=model[@"groups"][index][@"id"];
    NSMutableArray *names=[NSMutableArray array];
    for(NSString *item in model[@"lists"][index]) {
        if([item hasPrefix:@"*."]) [names addObjectsFromArray:model[@"matches"][key][item] ?: @[]];
        else [names addObject:item];
    }
    return names;
}

static NSSet *catalogForGroup(NSDictionary *draft, NSString *key, NSArray *lines) {
    NSMutableSet *names=[NSMutableSet set];
    for(NSArray *list in unpackRules(initialRules)[@"lists"]) [names addObjectsFromArray:list];
    for(NSDictionary *preset in messagingPresets()) [names addObjectsFromArray:preset[@"hosts"]];
    // Match by stable ID so reordering, deleting or restoring a group never
    // imports private hosts from the group that previously occupied this row.
    NSDictionary *source=draft[@"source"] ?: draft;
    NSUInteger prior=[[source[@"groups"] valueForKey:@"id"] indexOfObject:key];
    if(prior!=NSNotFound) [names addObjectsFromArray:concreteNames(source,prior)];
    [names addObjectsFromArray:lines];
    return names;
}

// Keep the reviewed set with the pattern. Round trips and restores must work
// offline, including when a later release changes its built-in catalog.
static NSString *encodeGroupNames(NSDictionary *draft, NSUInteger index, BOOL legacy, BOOL validating,
                                  NSMutableSet *allow, NSUInteger *total, NSString **problem, NSMutableArray *expanded) {
    NSDictionary *g=draft[@"groups"][index];
    NSString *key=g[@"id"];
    BOOL routed=![g[@"network"] isEqual:@"default"];
    NSMutableOrderedSet *lines=[NSMutableOrderedSet orderedSet];
    NSMutableArray *patterns=[NSMutableArray array];
    NSUInteger n=0;
    for(NSString *line in draft[@"lists"][index]) {
        n++;
        NSString *clean=[line stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
        if(!clean.length)continue;
        NSString *host=canonicalName(clean);
        NSString *where=[NSString stringWithFormat:L(@"「%@」第 %lu 行"),displayGroupName(g),(unsigned long)n];
        if(!host || (legacy && ([host hasPrefix:@"*."] || ipRule(host)))){
            *problem=[where stringByAppendingString:L(@"请输入域名、HTTP(S) 网址、单个 IPv4 或私网段。域名可写 *.example.com，私网段可写 192.168.*.* 或 10.0.0.0/24。")];return nil;
        }
        if([lines containsObject:host]){*problem=[NSString stringWithFormat:L(@"%@重复填写了 %@。"),where,host];return nil;}
        if(routed && isProtected(host)){*problem=[NSString stringWithFormat:L(@"%@中的 %@ 受默认网络规则保护，不能分流。"),where,host];return nil;}
        if(legacy && !routed && [allow containsObject:host])return nil;
        if(legacy && routed)[allow addObject:host];
        [lines addObject:host];
        if([host hasPrefix:@"*."]) [patterns addObject:host];
        if(lines.count-patterns.count>512 || patterns.count>512){*problem=L(@"域名展开后，所有分组合计最多 512 条规则，含停用项。每个 IP 或网段计一条。");return nil;}
    }
    if(index==3)for(NSString *host in unpackRules(initialRules)[@"lists"][3]) {
        if(isProtected(host) && ![lines containsObject:host]){
            *problem=[NSString stringWithFormat:L(@"请在「默认网络」保留受保护的 %@。"),host];return nil;
        }
    }
    NSMutableString *raw=[NSMutableString string];
    NSMutableSet *covered=[NSMutableSet set];
    NSMutableDictionary *rows=[NSMutableDictionary dictionary];
    NSSet *catalog=patterns.count && !validating ? catalogForGroup(draft,key,lines.array) : nil;
    for(NSString *pattern in patterns) {
        NSArray *saved=draft[@"matches"][key][pattern];
        NSMutableArray *members=[NSMutableArray array];
        for(NSString *host in validating ? saved : catalog) {
            if(!matchesPattern(pattern,host))continue;
            // Protected names in the system default group must remain explicit.
            if(index==3 && isProtected(host))continue;
            if(routed && isProtected(host)){
                *problem=[NSString stringWithFormat:L(@"%@中的 %@ 受默认网络规则保护，不能分流。"),displayGroupName(g),host];return nil;
            }
            if(![canonicalName(host) isEqual:host])return nil;
            if([covered containsObject:host]){
                *problem=[NSString stringWithFormat:L(@"「%@」的通配符重复覆盖了 %@，请保留其中一条。"),displayGroupName(g),host];return nil;
            }
            [covered addObject:host];
            [members addObject:[host substringToIndex:host.length-pattern.length+1]];
        }
        if(!members.count){
            *problem=[NSString stringWithFormat:L(@"「%@」中的 %@ 没有匹配的子域名。请在同组另起一行添加完整域名，保存后会合并。"),displayGroupName(g),pattern];return nil;
        }
        [members sortUsingSelector:@selector(compare:)];
        rows[pattern]=[members componentsJoinedByString:@","];
    }
    *total+=covered.count;
    for(NSString *host in lines) {
        if(rows[host]) {
            [raw appendFormat:@"host %@ %@\n",host,rows[host]];
            if(expanded)[expanded addObjectsFromArray:patternMembers(host,rows[host])];
        } else if(![covered containsObject:host]) {
            [expanded addObject:host];
            NSString *ip=ipRule(host);
            [raw appendFormat:@"%@ %@\n",legacy?key:ip?@"ip":@"host",ip?:host];
            (*total)++;
        }
    }
    if(*total>512){*problem=L(@"域名展开后，所有分组合计最多 512 条规则，含停用项。每个 IP 或网段计一条。");return nil;}
    return raw;
}
