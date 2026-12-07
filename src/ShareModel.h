#import "ShareData.h"
#import <arpa/inet.h>
static NSString *mountTool;
static NSString *mountRevision(void) {
    return sha(readText(mountTool?:[@"~/Library/Application Support/NetSwitchSupport/netswitch-mount" stringByExpandingTildeInPath]));
}
static NSString *shareFile=@"/private/var/db/local.netswitch.shares";
static NSString *shareRun(NSArray *args,NSString **problem) {
    NSTask *task=[NSTask new];
    task.executableURL=[NSURL fileURLWithPath:@"/bin/zsh"];
    task.arguments=[@[@"-fc",shareProbe,@"shares"] arrayByAddingObjectsFromArray:args];
    NSPipe *pipe=[NSPipe pipe];
    task.standardOutput=pipe; task.standardError=NSFileHandle.fileHandleWithNullDevice;
    if(![task launchAndReturnError:nil])return nil;
    NSData *data=[pipe.fileHandleForReading readDataToEndOfFile];
    [task waitUntilExit];
    NSString *out=[[[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding] stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    if(task.terminationStatus){if(problem)*problem=out.length?helperMessage(out):L(@"请核对网络和共享盘状态。");return nil;}
    return out;
}
static NSArray *shareArgs(NSString *action,NSDictionary *p) {
    return @[action,p[@"key"],p[@"dev"],p[@"ip"],p[@"volume"]];
}
static BOOL validSMB(NSString *ip,NSString *volume) {
    struct in_addr addr;
    if(!ip.length || inet_pton(AF_INET,ip.UTF8String,&addr)!=1 ||
       ![ip isEqual:@(inet_ntoa(addr))] || !volume.length ||
       [volume rangeOfString:@"^[a-zA-Z0-9_][a-zA-Z0-9_.-]{0,79}\\z" options:NSRegularExpressionSearch].location==NSNotFound)return NO;
    uint32_t n=ntohl(addr.s_addr);
    return (n>>24)==10 || (n>>20)==0xac1 || (n>>16)==0xc0a8;
}
static NSString *smbAddress(NSDictionary *p) {
    return [NSString stringWithFormat:@"smb://%@/%@",p[@"ip"],p[@"volume"]];
}
static NSString *encodeShares(NSDictionary *bindings) {
    if(!bindings || bindings.count>32)return nil;
    NSMutableString *s=[@"shares1\n" mutableCopy];
    for(NSString *key in orderedWifiKeys(bindings)){
        NSDictionary *p=bindings[key];
        NSString *dev=p[@"dev"], *name=p[@"name"];
        if(![key isEqual:p[@"key"]] || !wifiKeyOK(key) ||
           [dev rangeOfString:@"^en[0-9]{1,4}\\z" options:NSRegularExpressionSearch].location==NSNotFound ||
           (!wifiLabelOK(name) && ![ssidKey(name) isEqual:key]) || !validSMB(p[@"ip"],p[@"volume"]) ||
           ![@[@0,@1] containsObject:p[@"auto"]] || !checkSeconds([p[@"period"] stringValue]))return nil;
        [s appendFormat:@"%@ %@ %@ %@ %@ %@ %@\n",key,dev,[[name dataUsingEncoding:NSUTF8StringEncoding] base64EncodedStringWithOptions:0],p[@"auto"],p[@"period"],p[@"ip"],p[@"volume"]];
    }
    return s;
}
static NSDictionary *decodeShares(NSString *s) {
    NSMutableDictionary *result=[NSMutableDictionary dictionary];
    for(NSString *line in [s componentsSeparatedByString:@"\n"]) {
        if(!line.length || [line isEqual:@"shares1"])continue;
        NSArray *a=[line componentsSeparatedByString:@" "];
        if(a.count!=7)return nil;
        NSData *data=[[NSData alloc] initWithBase64EncodedString:a[2] options:0];
        NSString *name=data?[[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding]:nil;
        if(!name)return nil;
        result[a[0]]=@{@"key":a[0],@"dev":a[1],@"name":name,@"auto":@([a[3] integerValue]),@"period":@([a[4] integerValue]),@"ip":a[5],@"volume":a[6]};
    }
    return [encodeShares(result) isEqual:s]?result:nil;
}
// A first-time import requires both known names. Existing files always win.
static NSDictionary *initialLegacyBindings(NSDictionary *known, BOOL automatic, NSNumber *seconds) {
    NSMutableDictionary *bindings=[NSMutableDictionary dictionary];
    for(NSString *ssid in legacySSIDs()){
        NSString *key=ssidKey(ssid);
        if(![known[key] isEqual:ssid])return @{};
        bindings[key]=@{@"key":key,@"dev":@"en0",@"name":ssid,@"ip":@"192.168.50.20",
                        @"volume":@"workfiles",@"auto":@(automatic),@"period":seconds};
    }
    return [bindings copy];
}
// Launchd supplies a common wakeup. The agent checks each binding's own deadline.
static NSNumber *shareTick(NSDictionary *bindings,NSNumber *fallback) {
    NSInteger tick=0;
    for(NSDictionary *p in bindings.allValues)if([p[@"auto"] boolValue]){
        NSInteger n=[p[@"period"] integerValue];
        while(n){NSInteger r=tick%n;tick=n;n=r;}
    }
    return tick?@(MAX(5,tick)):fallback;
}
static NSString *shareSaveScript(NSString *prior,NSString *next,NSString *status,NSArray *checks) {
    NSDictionary *profiles=decodeShares(next);
    if(!profiles || ![@[@"on",@"off"] containsObject:status] || checks.count!=2 ||
       !checkSeconds([checks[0] stringValue]) || !checkSeconds([checks[1] stringValue]))return nil;
    NSString *data=[[next dataUsingEncoding:NSUTF8StringEncoding] base64EncodedStringWithOptions:0];
    NSString *cmd=[NSString stringWithFormat:@"/bin/zsh -fc %@ Profiles %@ %@ %@ %@ %@ %@ %@ %@",shellQuote(saveSharesCode),sha(prior)?:@"absent",shellQuote(data),sha(next),status,checks[0],checks[1],checks[0],shareTick(profiles,checks[1])];
    NSMutableArray *chunks=[NSMutableArray array];
    for(NSUInteger i=0;i<cmd.length;i+=8000)
        [chunks addObject:[NSString stringWithFormat:@"\"%@\"",appleQuote([cmd substringWithRange:NSMakeRange(i,MIN((NSUInteger)8000,cmd.length-i))])]];
    return [NSString stringWithFormat:@"with timeout of 120 seconds\ndo shell script (%@) with prompt \"%@\" with administrator privileges\nend timeout",[chunks componentsJoinedByString:@" & "],[prior isEqual:next]?L(@"更新分流和挂载后台，保留网络设置。"):L(@"保存指定网络的共享盘配置，并按绑定更新后台任务。")];
}
