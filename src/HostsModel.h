#import "HostsData.h"
static NSString *const hostsPath=@"/private/etc/hosts";
static NSString *readHosts(BOOL backup) {
#ifdef NETSWITCH_TEST_FIXTURE
    return backup?@"127.0.0.1 localhost\n::1 localhost\n":@"# Hosts\n127.0.0.1 localhost\n::1 localhost\n255.255.255.255 broadcasthost\n";
#else
    NSString *path=backup?[hostsPath stringByAppendingString:@".netswitch.bak"]:hostsPath;
    NSDictionary *attrs=[NSFileManager.defaultManager attributesOfItemAtPath:path error:nil];
    if(![attrs[NSFileType] isEqual:NSFileTypeRegular] || [attrs fileSize]>1048576)return nil;
    NSData *bytes=[NSData dataWithContentsOfFile:path];
    NSString *text=bytes?[[NSString alloc] initWithData:bytes encoding:NSUTF8StringEncoding]:nil;
    return [[text dataUsingEncoding:NSUTF8StringEncoding] isEqual:bytes]?text:nil;
#endif
}
static NSString *hostsIssue(NSString *text) {
    if(!text.length || [text lengthOfBytesUsingEncoding:NSUTF8StringEncoding]>1048576)return L(@"内容不能为空或超过 1 MB。");
    BOOL v4=NO,v6=NO;
    NSInteger line=0;
    NSCharacterSet *space=[NSCharacterSet characterSetWithCharactersInString:@" \t"];
    NSRegularExpression *label=[NSRegularExpression regularExpressionWithPattern:@"^[a-zA-Z0-9_](?:[a-zA-Z0-9_-]{0,61}[a-zA-Z0-9_])?$" options:0 error:nil];
    for(NSString *row in [text componentsSeparatedByString:@"\n"]){
        line++;
        NSString *err=[NSString stringWithFormat:L(@"第 %ld 行需要 IPv4 或 IPv6 地址，后接一个或多个主机名。"),(long)line];
        NSString *clean=[row hasSuffix:@"\r"]?[row substringToIndex:row.length-1]:row;
        if([[clean stringByReplacingOccurrencesOfString:@"\t" withString:@" "] rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location!=NSNotFound)return err;
        NSString *content=[clean componentsSeparatedByString:@"#"].firstObject;
        NSMutableArray<NSString *> *fields=[NSMutableArray array];
        for(NSString *part in [content componentsSeparatedByCharactersInSet:space])if(part.length)[fields addObject:part];
        if(!fields.count)continue;
        struct in_addr a4;
        struct in6_addr a6;
        BOOL ip4=inet_pton(AF_INET,fields[0].UTF8String,&a4)==1;
        BOOL ip6=inet_pton(AF_INET6,fields[0].UTF8String,&a6)==1;
        if(fields.count<2 || (!ip4 && !ip6))return err;
        for(NSUInteger i=1;i<fields.count;i++){
            NSString *name=fields[i].lowercaseString;
            if([name hasSuffix:@"."])name=[name substringToIndex:name.length-1];
            if(name.length>253)return err;
            for(NSString *part in [name componentsSeparatedByString:@"."])
                if(![label firstMatchInString:part options:0 range:NSMakeRange(0,part.length)])return err;
            if([name isEqual:@"localhost"]){
                if(ip4 && ntohl(a4.s_addr)==INADDR_LOOPBACK)v4=YES;
                else if(ip6 && IN6_IS_ADDR_LOOPBACK(&a6))v6=YES;
                else return L(@"localhost 只能指向 127.0.0.1 或 ::1。");
            }
        }
    }
    return v4 && v6?nil:L(@"请保留 127.0.0.1 localhost 和 ::1 localhost 两条本机记录。");
}
static NSString *hostsDiff(NSString *before,NSString *after) {
    NSArray *a=[before componentsSeparatedByString:@"\n"],*b=[after componentsSeparatedByString:@"\n"];
    NSUInteger start=0,endA=a.count,endB=b.count;
    while(start<endA && start<endB && [a[start] isEqual:b[start]])start++;
    while(endA>start && endB>start && [a[endA-1] isEqual:b[endB-1]]){endA--;endB--;}
    NSMutableString *s=[NSMutableString stringWithFormat:L(@"从第 %lu 行起，原文 %lu 行 → 新内容 %lu 行\n"),(unsigned long)start+1,(unsigned long)(endA-start),(unsigned long)(endB-start)];
    for(NSUInteger i=start;i<endA;i++)[s appendFormat:@"−  %@\n",a[i]];
    for(NSUInteger i=start;i<endB;i++)[s appendFormat:@"+  %@\n",b[i]];
    return s;
}
static NSString *hostsAuthorization(NSString *before,NSString *after,NSString *draftPath) {
    NSString *args=@"flush";
    if(after){
        if(!before || !draftPath.length || hostsIssue(after))return nil;
        args=[NSString stringWithFormat:@"save %@ %@ %@",sha(before),sha(after),shellQuote(draftPath)];
    }
    NSString *command=[NSString stringWithFormat:@"/bin/zsh -fc %@ NetSwitchHosts %@",shellQuote(hostsCode),args];
    return [NSString stringWithFormat:@"with timeout of 120 seconds\ndo shell script \"%@\" with prompt \"%@\" with administrator privileges\nend timeout",appleQuote(command),after?L(@"备份并更新系统 hosts，刷新 DNS 缓存。"):L(@"刷新系统 DNS 缓存，并请求重新检查分流。")];
}
