// New Wi-Fi groups always start with an explicit wildcard.
static NSDictionary *anyScope(void) { return @{@"any":@"任意 Wi-Fi"}; }
static NSDictionary *wifiScope(NSDictionary *group) {
    return group[@"wifiScope"] ?: anyScope();
}
static NSArray *orderedWifiKeys(NSDictionary *scope) {
    return [scope.allKeys sortedArrayUsingSelector:@selector(compare:)];
}
static NSString *wifiLabels(NSDictionary *scope) {
    if (scope[@"any"]) return L(@"任意 Wi-Fi");
    return [[scope objectsForKeys:orderedWifiKeys(scope) notFoundMarker:@""] componentsJoinedByString:L(@"、")];
}
static BOOL wifiLabelOK(NSString *name) {
    return name.length>0 && name.length<=32 &&
        [name rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location==NSNotFound &&
        [name isEqual:[name stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet]];
}
static BOOL wifiKeyOK(NSString *key) {
    return key.length==64 && [key rangeOfString:@"^[0-9a-f]{64}$" options:NSRegularExpressionSearch].location!=NSNotFound;
}
static NSString *encodeScope(NSDictionary *scope) {
    if([scope isEqual:anyScope()])return @"any";
    if(!scope.count || scope.count>16)return nil;
    NSMutableArray *parts=[NSMutableArray array];
    for(NSString *key in orderedWifiKeys(scope)) {
        NSString *name=scope[key];
        if(!wifiKeyOK(key) || (!wifiLabelOK(name) && ![ssidKey(name) isEqual:key]))return nil;
        NSString *data=[[name dataUsingEncoding:NSUTF8StringEncoding] base64EncodedStringWithOptions:0];
        [parts addObject:[NSString stringWithFormat:@"%@:%@",key,data]];
    }
    return [parts componentsJoinedByString:@","];
}
static NSDictionary *decodeScope(NSString *raw) {
    if([raw isEqual:@"any"])return anyScope();
    NSMutableDictionary *scope=[NSMutableDictionary dictionary];
    for(NSString *token in [raw componentsSeparatedByString:@","]) {
        NSArray *fields=[token componentsSeparatedByString:@":"];
        if(fields.count!=2 || !wifiKeyOK(fields[0]) || [fields[1] length]>128)return nil;
        NSData *data=[[NSData alloc] initWithBase64EncodedString:fields[1] options:0];
        NSString *name=data?[[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding]:nil;
        if(!wifiLabelOK(name) && ![ssidKey(name) isEqual:fields[0]])return nil;
        scope[fields[0]]=name;
    }
    return [encodeScope(scope) isEqual:raw] ? [scope copy] : nil;
}
static NSDictionary *groupWithScope(NSDictionary *group, NSDictionary *scope) {
    NSMutableDictionary *result=[group mutableCopy];
    if(![group[@"network"] isEqual:@"wifi"])
        [result removeObjectForKey:@"wifiScope"];
    else result[@"wifiScope"]=[scope copy];
    return [result copy];
}

// Import only. Never broaden an old restricted group to all wireless networks.
static NSDictionary *importedScope(void) {
    NSMutableDictionary *names=[NSMutableDictionary dictionary];
    for(NSString *name in legacySSIDs())names[ssidKey(name)]=name;
    return [names copy];
}
static NSString *upgradeGroupRows(NSString *raw) {
    if(![raw hasPrefix:@"v2 "] && ![raw hasPrefix:@"v3 "])return raw;
    BOOL v2=[raw hasPrefix:@"v2 "];
    NSMutableArray *rows=[[raw componentsSeparatedByString:@"\n"] mutableCopy];
    if(v2)rows[0]=[@"v3" stringByAppendingString:[rows[0] substringFromIndex:2]];
    for(NSUInteger i=1;i<rows.count;i++){
        NSArray *f=[rows[i] componentsSeparatedByString:@" "];
        if(f.count<6 || ![f[0] isEqual:@"group"])continue;
        if(v2 && f.count!=6)return nil;
        if(![f[2] isEqual:@"wifi"])continue;
        NSMutableDictionary *scope=[importedScope() mutableCopy];
        if(f.count==7){
            if([f[6] hasPrefix:@"office,"]){
                NSDictionary *other=decodeScope([f[6] substringFromIndex:7]);
                if(!other || other[@"any"])return nil;
                [scope addEntriesFromDictionary:other];
            } else if(![f[6] isEqual:@"office"])continue;
        } else if(f.count!=6)return nil;
        NSString *token=encodeScope(scope);
        if(!token)return nil;
        rows[i]=[NSString stringWithFormat:@"%@ %@",[[f subarrayWithRange:NSMakeRange(0,6)] componentsJoinedByString:@" "],token];
    }
    return [rows componentsJoinedByString:@"\n"];
}
